/**
 * @file connection_manager.cpp
 * @brief Implementation of connection management for individual client connections
 */

#include "connection_manager.hpp"
#include "network/protocol/protocol.hpp"
#include <iostream>
#include <algorithm>

namespace agar {

/**
 * @brief Internal connection class for managing individual TCP connections
 */
class ConnectionManager::Connection : public std::enable_shared_from_this<Connection> {
public:
    Connection(boost::asio::ip::tcp::socket socket,
               ClientId client_id,
               const RateLimitConfig& rate_limit_config,
               std::function<void(ClientId, const std::vector<uint8_t>&)> message_handler,
               std::function<void(ClientId)> disconnect_handler)
        : socket_(std::move(socket))
        , client_id_(client_id)
        , rate_limit_config_(rate_limit_config)
        , message_handler_(message_handler)
        , disconnect_handler_(disconnect_handler)
        , state_(ConnectionState::CONNECTING)
        , read_buffer_(READ_BUFFER_SIZE)
        , last_rate_limit_reset_(std::chrono::steady_clock::now())
        , messages_this_second_(0)
        , bytes_this_second_(0)
        , burst_tokens_(rate_limit_config.burstAllowance)
        , writing_(false)
        , disconnecting_(false)
    {
        stats_.connect_time = std::chrono::steady_clock::now();
    }
    
    ~Connection() {
        if (socket_.is_open()) {
            boost::system::error_code ec;
            socket_.close(ec);
        }
    }
    
    void start() {
        state_ = ConnectionState::CONNECTED;
        start_read();
    }
    
    void send_message(const std::vector<uint8_t>& message) {
        if (!is_connected() || message.empty() || message.size() > MAX_MESSAGE_SIZE) {
            return;
        }

        bool should_start_write = false;
        {
            std::lock_guard<std::mutex> lock(queue_mutex_);

            // Check queue size limit
            if (outgoing_queue_.size() >= MAX_QUEUE_SIZE) {
                // Drop oldest message to make room
                outgoing_queue_.pop();
            }

            outgoing_queue_.emplace(message);

            // Update statistics
            {
                std::lock_guard<std::mutex> stats_lock(stats_mutex_);
                stats_.messages_sent++;
                stats_.bytes_sent += message.size();
                stats_.queued_messages = static_cast<uint32_t>(outgoing_queue_.size());
            }

            // Check if we need to start writing (release lock first to avoid deadlock)
            if (!writing_.exchange(true)) {
                should_start_write = true;
            }
        } // lock released here

        // Start writing outside the lock
        if (should_start_write) {
            start_write();
        }
    }
    
    bool is_connected() const {
        return socket_.is_open() && 
               (state_ == ConnectionState::CONNECTED || state_ == ConnectionState::AUTHENTICATED);
    }
    
    void disconnect(const std::string& reason = "") {
        if (disconnecting_.exchange(true)) {
            return; // Already disconnecting
        }
        
        state_ = ConnectionState::DISCONNECTING;
        
        if (!reason.empty()) {
            std::cout << "Disconnecting client " << client_id_ << ": " << reason << std::endl;
        }
        
        boost::system::error_code ec;
        socket_.shutdown(boost::asio::ip::tcp::socket::shutdown_both, ec);
        socket_.close(ec);
        
        state_ = ConnectionState::DISCONNECTED;
        
        if (disconnect_handler_) {
            disconnect_handler_(client_id_);
        }
    }
    
    ConnectionState get_state() const {
        return state_;
    }
    
    std::string get_remote_address() const {
        try {
            if (socket_.is_open()) {
                auto endpoint = socket_.remote_endpoint();
                return endpoint.address().to_string() + ":" + std::to_string(endpoint.port());
            }
        } catch (const std::exception&) {
            // Socket might be closed
        }
        return "unknown";
    }
    
    ConnectionManager::ConnectionStats get_stats() const {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        return stats_;
    }

private:
    void start_read() {
        if (!is_connected()) {
            return;
        }
        
        auto self = shared_from_this();
        socket_.async_read_some(
            boost::asio::buffer(read_buffer_),
            [this, self](const boost::system::error_code& error, size_t bytes_transferred) {
                handle_read(error, bytes_transferred);
            }
        );
    }
    
    void handle_read(const boost::system::error_code& error, size_t bytes_transferred) {
        std::cout << "[DEBUG CM] handle_read: bytes=" << bytes_transferred << std::endl;

        if (error) {
            std::cout << "[DEBUG CM] handle_read error: " << error.message() << std::endl;
            handle_error(error);
            return;
        }

        if (bytes_transferred == 0) {
            disconnect("Connection closed by peer");
            return;
        }
        
        // Check rate limiting
        if (!check_rate_limit()) {
            disconnect("Rate limit exceeded");
            return;
        }
        
        // Update statistics
        {
            std::lock_guard<std::mutex> lock(stats_mutex_);
            stats_.messages_received++;
            stats_.bytes_received += bytes_transferred;
        }
        
        // Append to incoming buffer
        incoming_buffer_.insert(incoming_buffer_.end(), 
                              read_buffer_.begin(), 
                              read_buffer_.begin() + bytes_transferred);
        
        // Process complete messages
        process_incoming_data();
        
        // Continue reading
        start_read();
    }
    
    void process_incoming_data() {
        std::cout << "[DEBUG CM] process_incoming_data: buffer size=" << incoming_buffer_.size() << std::endl;

        while (incoming_buffer_.size() >= sizeof(ProtocolHeader)) {
            // Parse message header (ProtocolHeader - 3 bytes: type + length)
            ProtocolHeader header;
            std::memcpy(&header, incoming_buffer_.data(), sizeof(ProtocolHeader));

            // Convert from network byte order
            uint16_t rawLength = header.length;
            header.length = networkToHost16(header.length);

            std::cout << "[DEBUG CM] Header: type=" << static_cast<int>(header.type)
                      << " rawLen=0x" << std::hex << rawLength
                      << " len=" << std::dec << header.length << std::endl;

            // Validate header
            if (!validateMessageHeader(header)) {
                disconnect("Invalid message header");
                return;
            }
            
            // Check if we have the complete message
            if (incoming_buffer_.size() < header.length) {
                break; // Wait for more data
            }
            
            // Extract complete message
            std::vector<uint8_t> message(incoming_buffer_.begin(), 
                                       incoming_buffer_.begin() + header.length);
            
            // Remove processed message from buffer
            incoming_buffer_.erase(incoming_buffer_.begin(), 
                                 incoming_buffer_.begin() + header.length);
            
            // Handle the message
            if (message_handler_) {
                message_handler_(client_id_, message);
            }
        }
    }
    
    void start_write() {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        
        if (outgoing_queue_.empty()) {
            writing_ = false;
            return;
        }
        
        // Get next message to send
        current_outgoing_ = std::move(outgoing_queue_.front().data);
        outgoing_queue_.pop();
        
        auto self = shared_from_this();
        boost::asio::async_write(
            socket_,
            boost::asio::buffer(current_outgoing_),
            [this, self](const boost::system::error_code& error, size_t bytes_transferred) {
                handle_write(error, bytes_transferred);
            }
        );
    }
    
    void handle_write(const boost::system::error_code& error, size_t bytes_transferred) {
        if (error) {
            handle_error(error);
            return;
        }
        
        // Continue with next message if available
        start_write();
    }
    
    void handle_error(const boost::system::error_code& error) {
        if (error == boost::asio::error::eof || 
            error == boost::asio::error::connection_reset ||
            error == boost::asio::error::connection_aborted) {
            // Normal disconnection
            disconnect("Connection closed");
        } else {
            // Unexpected error
            std::cerr << "Connection error for client " << client_id_ 
                      << ": " << error.message() << std::endl;
            disconnect("Connection error: " + error.message());
        }
    }
    
    bool check_rate_limit() {
        update_rate_limit_counters();

        // Check per-second limits first
        if (messages_this_second_ < rate_limit_config_.maxMessagesPerSecond &&
            bytes_this_second_ < rate_limit_config_.maxBytesPerSecond) {
            // Within normal limits - allow and increment counter
            messages_this_second_++;
            return true;
        }

        // Exceeded normal limits - check if burst tokens available for overflow
        if (burst_tokens_ > 0) {
            burst_tokens_--;
            messages_this_second_++;
            return true;
        }

        // Rate limit exceeded and no burst tokens available
        return false;
    }
    
    void update_rate_limit_counters() {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - last_rate_limit_reset_);
        
        if (elapsed.count() >= 1) {
            // Reset counters every second
            last_rate_limit_reset_ = now;
            messages_this_second_ = 0;
            bytes_this_second_ = 0;
            burst_tokens_ = std::min(burst_tokens_ + rate_limit_config_.burstAllowance, 
                                   rate_limit_config_.burstAllowance);
        }
    }
    
    // Using validateMessageHeader from protocol.hpp instead of local function
    
    boost::asio::ip::tcp::socket socket_;
    ClientId client_id_;
    RateLimitConfig rate_limit_config_;
    std::function<void(ClientId, const std::vector<uint8_t>&)> message_handler_;
    std::function<void(ClientId)> disconnect_handler_;
    
    std::atomic<ConnectionState> state_;
    
    // Message buffers
    std::vector<uint8_t> read_buffer_;
    std::vector<uint8_t> incoming_buffer_;
    std::queue<QueuedMessage> outgoing_queue_;
    std::vector<uint8_t> current_outgoing_;
    
    // Rate limiting state
    std::chrono::steady_clock::time_point last_rate_limit_reset_;
    uint32_t messages_this_second_;
    uint32_t bytes_this_second_;
    uint32_t burst_tokens_;
    
    // Statistics
    mutable std::mutex stats_mutex_;
    ConnectionStats stats_;
    
    // Synchronization
    mutable std::mutex queue_mutex_;
    std::atomic<bool> writing_;
    std::atomic<bool> disconnecting_;
    
    static constexpr size_t MAX_MESSAGE_SIZE = 65535;
    static constexpr size_t READ_BUFFER_SIZE = 8192;
    static constexpr size_t MAX_QUEUE_SIZE = 100;
};

// ConnectionManager Implementation

ConnectionManager::ConnectionManager(boost::asio::io_context& io_context)
    : io_context_(io_context)
{
}

ConnectionManager::~ConnectionManager() {
    // Disconnect all connections
    std::lock_guard<std::mutex> lock(connections_mutex_);
    for (auto& pair : connections_) {
        pair.second->disconnect("Server shutdown");
    }
    connections_.clear();
}

Result<void> ConnectionManager::create_connection(boost::asio::ip::tcp::socket socket,
                                                 ClientId client_id,
                                                 const RateLimitConfig& rate_limit_config) {
    std::lock_guard<std::mutex> lock(connections_mutex_);
    
    // Check if client ID already exists
    if (connections_.find(client_id) != connections_.end()) {
        return Result<void>::failure("Client ID already exists");
    }
    
    // Create new connection
    auto connection = std::make_shared<Connection>(
        std::move(socket),
        client_id,
        rate_limit_config,
        [this](ClientId id, const std::vector<uint8_t>& msg) { 
            handle_connection_message(id, msg); 
        },
        [this](ClientId id) { 
            handle_connection_disconnect(id); 
        }
    );
    
    connections_[client_id] = connection;
    
    std::cout << "Created connection for client " << client_id << std::endl;
    return Result<void>::success();
}

Result<void> ConnectionManager::start_connection(ClientId client_id) {
    std::lock_guard<std::mutex> lock(connections_mutex_);
    
    auto it = connections_.find(client_id);
    if (it == connections_.end()) {
        return Result<void>::failure("Connection not found");
    }
    
    it->second->start();
    std::cout << "Started connection for client " << client_id << std::endl;
    return Result<void>::success();
}

Result<void> ConnectionManager::send_message(ClientId client_id, const std::vector<uint8_t>& message) {
    std::lock_guard<std::mutex> lock(connections_mutex_);
    
    auto it = connections_.find(client_id);
    if (it == connections_.end()) {
        return Result<void>::failure("Connection not found");
    }
    
    if (!it->second->is_connected()) {
        return Result<void>::failure("Connection not active");
    }
    
    it->second->send_message(message);
    return Result<void>::success();
}

Result<void> ConnectionManager::disconnect_connection(ClientId client_id, const std::string& reason) {
    std::lock_guard<std::mutex> lock(connections_mutex_);
    
    auto it = connections_.find(client_id);
    if (it == connections_.end()) {
        return Result<void>::failure("Connection not found");
    }
    
    it->second->disconnect(reason);
    return Result<void>::success();
}

bool ConnectionManager::is_connection_active(ClientId client_id) const {
    std::lock_guard<std::mutex> lock(connections_mutex_);
    
    auto it = connections_.find(client_id);
    if (it == connections_.end()) {
        return false;
    }
    
    return it->second->is_connected();
}

Result<ConnectionState> ConnectionManager::get_connection_state(ClientId client_id) const {
    std::lock_guard<std::mutex> lock(connections_mutex_);
    
    auto it = connections_.find(client_id);
    if (it == connections_.end()) {
        return Result<ConnectionState>::failure("Connection not found");
    }
    
    return Result<ConnectionState>::success(it->second->get_state());
}

std::vector<ClientId> ConnectionManager::get_active_connections() const {
    std::lock_guard<std::mutex> lock(connections_mutex_);
    
    std::vector<ClientId> active_connections;
    for (const auto& pair : connections_) {
        if (pair.second->is_connected()) {
            active_connections.push_back(pair.first);
        }
    }
    
    return active_connections;
}

void ConnectionManager::set_message_handler(MessageHandler handler) {
    message_handler_ = handler;
}

void ConnectionManager::set_disconnect_handler(DisconnectHandler handler) {
    disconnect_handler_ = handler;
}

Result<ConnectionManager::ConnectionStats> ConnectionManager::get_connection_stats(ClientId client_id) const {
    std::lock_guard<std::mutex> lock(connections_mutex_);
    
    auto it = connections_.find(client_id);
    if (it == connections_.end()) {
        return Result<ConnectionStats>::failure("Connection not found");
    }
    
    return Result<ConnectionStats>::success(it->second->get_stats());
}

void ConnectionManager::handle_connection_message(ClientId client_id, const std::vector<uint8_t>& message) {
    if (message_handler_) {
        message_handler_(client_id, message);
    }
}

void ConnectionManager::handle_connection_disconnect(ClientId client_id) {
    // Remove from connections map
    {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        connections_.erase(client_id);
    }

    std::cout << "Connection disconnected for client " << client_id << std::endl;

    if (disconnect_handler_) {
        disconnect_handler_(client_id);
    }
}

Result<std::string> ConnectionManager::get_remote_address(ClientId client_id) const {
    std::lock_guard<std::mutex> lock(connections_mutex_);

    auto it = connections_.find(client_id);
    if (it == connections_.end()) {
        return Result<std::string>::failure("Connection not found");
    }

    return Result<std::string>::success(it->second->get_remote_address());
}

} // namespace agar