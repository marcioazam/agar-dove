/**
 * @file coroutine_connection_manager.cpp
 * @brief Implementation of coroutine-based connection management
 */

#include "agar_server/network/coroutine_connection_manager.hpp"
#include "network/protocol/protocol.hpp"
#include <iostream>
#include <algorithm>

namespace agar::network {

    // CoroutineConnectionManager Implementation

    CoroutineConnectionManager::CoroutineConnectionManager(boost::asio::io_context& io_context)
        : io_context_(io_context)
        , network_handler_(std::make_unique<CoroutineNetworkHandler>(io_context))
    {
        if (use_arena_allocation_) {
            // Initialize arena allocator for connections (1MB arena)
            connection_allocator_ = std::make_unique<ConnectionAllocator>(1024 * 1024);
        }
        
        // Set up network handler callbacks
        network_handler_->set_message_handler(
            [this](ClientId client_id, const std::vector<uint8_t>& message) {
                handle_connection_message(client_id, message);
            });
        
        network_handler_->set_disconnect_handler(
            [this](ClientId client_id) {
                handle_connection_disconnect(client_id);
            });
        
        // Start cleanup task
        connection_cleanup_task();
    }

    CoroutineConnectionManager::~CoroutineConnectionManager() {
        // Disconnect all connections
        auto active_connections = get_active_connections();
        for (ClientId client_id : active_connections) {
            disconnect_connection(client_id, "Manager shutdown");
        }
    }

    Result<void> CoroutineConnectionManager::create_connection(boost::asio::ip::tcp::socket socket,
                                                              ClientId client_id,
                                                              const RateLimitConfig& rate_limit_config) {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        
        // Check connection limit
        if (connections_.size() >= max_connections_) {
            return Result<void>::error("Connection limit reached");
        }
        
        // Check if client ID already exists
        if (connections_.find(client_id) != connections_.end()) {
            return Result<void>::error("Client ID already exists");
        }
        
        try {
            auto connection = create_connection_internal(std::move(socket), client_id, rate_limit_config);
            connections_[client_id] = connection;
            total_connections_created_++;
            
            std::cout << "Created coroutine connection for client " << client_id << std::endl;
            return Result<void>::ok();
            
        } catch (const std::exception& e) {
            return Result<void>::error("Failed to create connection: " + std::string(e.what()));
        }
    }

    Result<void> CoroutineConnectionManager::start_connection(ClientId client_id) {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        
        auto it = connections_.find(client_id);
        if (it == connections_.end()) {
            return Result<void>::error("Connection not found");
        }
        
        // Start the connection asynchronously
        auto start_task = it->second->start();
        // Note: In a full implementation, we'd track this task for proper lifecycle management
        
        std::cout << "Started coroutine connection for client " << client_id << std::endl;
        return Result<void>::ok();
    }

    Result<void> CoroutineConnectionManager::send_message(ClientId client_id, const std::vector<uint8_t>& message) {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        
        auto it = connections_.find(client_id);
        if (it == connections_.end()) {
            return Result<void>::error("Connection not found");
        }
        
        if (!it->second->is_active()) {
            return Result<void>::error("Connection not active");
        }
        
        // Send message asynchronously
        auto send_task = it->second->send_message(message);
        // Note: In a full implementation, we'd handle the result properly
        
        return Result<void>::ok();
    }

    Result<void> CoroutineConnectionManager::disconnect_connection(ClientId client_id, const std::string& reason) {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        
        auto it = connections_.find(client_id);
        if (it == connections_.end()) {
            return Result<void>::error("Connection not found");
        }
        
        // Disconnect asynchronously
        auto disconnect_task = it->second->disconnect(reason);
        
        return Result<void>::ok();
    }

    bool CoroutineConnectionManager::is_connection_active(ClientId client_id) const {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        
        auto it = connections_.find(client_id);
        if (it == connections_.end()) {
            return false;
        }
        
        return it->second->is_active();
    }

    Result<ConnectionState> CoroutineConnectionManager::get_connection_state(ClientId client_id) const {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        
        auto it = connections_.find(client_id);
        if (it == connections_.end()) {
            return Result<ConnectionState>::error("Connection not found");
        }
        
        return Result<ConnectionState>::ok(it->second->get_state());
    }

    std::vector<ClientId> CoroutineConnectionManager::get_active_connections() const {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        
        std::vector<ClientId> active_connections;
        for (const auto& pair : connections_) {
            if (pair.second->is_active()) {
                active_connections.push_back(pair.first);
            }
        }
        
        return active_connections;
    }

    void CoroutineConnectionManager::set_message_handler(MessageHandler handler) {
        message_handler_ = handler;
    }

    void CoroutineConnectionManager::set_disconnect_handler(DisconnectHandler handler) {
        disconnect_handler_ = handler;
    }

    Result<IConnectionManager::ConnectionStats> CoroutineConnectionManager::get_connection_stats(ClientId client_id) const {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        
        auto it = connections_.find(client_id);
        if (it == connections_.end()) {
            return Result<ConnectionStats>::error("Connection not found");
        }
        
        return Result<ConnectionStats>::ok(it->second->get_stats());
    }

    Result<std::string> CoroutineConnectionManager::get_remote_address(ClientId client_id) const {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        
        auto it = connections_.find(client_id);
        if (it == connections_.end()) {
            return Result<std::string>::error("Connection not found");
        }
        
        return Result<std::string>::ok(it->second->get_remote_address());
    }

    Task<Result<void>> CoroutineConnectionManager::create_tls_connection(
        boost::asio::ssl::stream<boost::asio::ip::tcp::socket> ssl_socket,
        ClientId client_id,
        const RateLimitConfig& rate_limit_config) {
        
        std::lock_guard<std::mutex> lock(connections_mutex_);
        
        // Check connection limit
        if (connections_.size() >= max_connections_) {
            co_return Result<void>::error("Connection limit reached");
        }
        
        // Check if client ID already exists
        if (connections_.find(client_id) != connections_.end()) {
            co_return Result<void>::error("Client ID already exists");
        }
        
        try {
            auto connection = std::make_shared<CoroutineConnection>(
                std::move(ssl_socket), client_id, rate_limit_config, io_context_);
            
            connection->set_message_handler(
                [this](ClientId id, const std::vector<uint8_t>& msg) {
                    handle_connection_message(id, msg);
                });
            
            connection->set_disconnect_handler(
                [this](ClientId id) {
                    handle_connection_disconnect(id);
                });
            
            connections_[client_id] = connection;
            total_connections_created_++;
            
            std::cout << "Created TLS coroutine connection for client " << client_id << std::endl;
            co_return Result<void>::ok();
            
        } catch (const std::exception& e) {
            co_return Result<void>::error("Failed to create TLS connection: " + std::string(e.what()));
        }
    }

    Task<void> CoroutineConnectionManager::broadcast_message_async(const std::vector<uint8_t>& message) {
        auto active_connections = get_active_connections();
        
        // Send to all active connections concurrently
        std::vector<Task<Result<void>>> send_tasks;
        
        {
            std::lock_guard<std::mutex> lock(connections_mutex_);
            for (ClientId client_id : active_connections) {
                auto it = connections_.find(client_id);
                if (it != connections_.end() && it->second->is_active()) {
                    send_tasks.push_back(it->second->send_message(message));
                }
            }
        }
        
        // Wait for all sends to complete (simplified - in production use proper task coordination)
        for (auto& task : send_tasks) {
            // Note: This is a simplified approach. In production, we'd use proper coroutine coordination
            // such as when_all or similar constructs
        }
        
        co_return;
    }

    Task<void> CoroutineConnectionManager::cleanup_inactive_connections() {
        while (true) {
            // Wait for cleanup interval
            co_await network_handler_->async_wait(std::chrono::seconds(30));
            
            std::vector<ClientId> inactive_connections;
            
            {
                std::lock_guard<std::mutex> lock(connections_mutex_);
                for (auto it = connections_.begin(); it != connections_.end();) {
                    if (!it->second->is_active()) {
                        inactive_connections.push_back(it->first);
                        it = connections_.erase(it);
                    } else {
                        ++it;
                    }
                }
            }
            
            if (!inactive_connections.empty()) {
                std::cout << "Cleaned up " << inactive_connections.size() 
                          << " inactive connections" << std::endl;
            }
        }
    }

    size_t CoroutineConnectionManager::get_total_connections() const {
        return total_connections_created_.load();
    }

    size_t CoroutineConnectionManager::get_memory_usage() const {
        if (connection_allocator_) {
            return connection_allocator_->bytes_allocated();
        }
        return 0;
    }

    double CoroutineConnectionManager::get_average_latency() const {
        // Simplified implementation - in production, track actual latencies
        return 0.5; // Placeholder: 0.5ms average
    }

    std::shared_ptr<CoroutineConnection> CoroutineConnectionManager::create_connection_internal(
        boost::asio::ip::tcp::socket socket,
        ClientId client_id,
        const RateLimitConfig& rate_limit_config) {
        
        auto connection = std::make_shared<CoroutineConnection>(
            std::move(socket), client_id, rate_limit_config, io_context_);
        
        connection->set_message_handler(
            [this](ClientId id, const std::vector<uint8_t>& msg) {
                handle_connection_message(id, msg);
            });
        
        connection->set_disconnect_handler(
            [this](ClientId id) {
                handle_connection_disconnect(id);
            });
        
        return connection;
    }

    void CoroutineConnectionManager::handle_connection_message(ClientId client_id, const std::vector<uint8_t>& message) {
        total_messages_processed_++;
        
        if (message_handler_) {
            message_handler_(client_id, message);
        }
    }

    void CoroutineConnectionManager::handle_connection_disconnect(ClientId client_id) {
        // Remove from connections map
        {
            std::lock_guard<std::mutex> lock(connections_mutex_);
            connections_.erase(client_id);
        }
        
        std::cout << "Coroutine connection disconnected for client " << client_id << std::endl;
        
        if (disconnect_handler_) {
            disconnect_handler_(client_id);
        }
    }

    Task<void> CoroutineConnectionManager::connection_cleanup_task() {
        co_await cleanup_inactive_connections();
    }

    // CoroutineConnection Implementation

    CoroutineConnection::CoroutineConnection(boost::asio::ip::tcp::socket socket,
                                           ClientId client_id,
                                           const RateLimitConfig& rate_limit_config,
                                           boost::asio::io_context& io_context)
        : io_context_(io_context)
        , client_id_(client_id)
        , rate_limit_config_(rate_limit_config)
        , socket_variant_(std::move(socket))
        , is_tls_connection_(false)
        , read_buffer_(READ_BUFFER_SIZE)
        , last_rate_reset_(std::chrono::steady_clock::now())
        , burst_tokens_(rate_limit_config.burstAllowance)
    {
        stats_.connect_time = std::chrono::steady_clock::now();
    }

    CoroutineConnection::CoroutineConnection(boost::asio::ssl::stream<boost::asio::ip::tcp::socket> ssl_socket,
                                           ClientId client_id,
                                           const RateLimitConfig& rate_limit_config,
                                           boost::asio::io_context& io_context)
        : io_context_(io_context)
        , client_id_(client_id)
        , rate_limit_config_(rate_limit_config)
        , socket_variant_(std::move(ssl_socket))
        , is_tls_connection_(true)
        , read_buffer_(READ_BUFFER_SIZE)
        , last_rate_reset_(std::chrono::steady_clock::now())
        , burst_tokens_(rate_limit_config.burstAllowance)
    {
        stats_.connect_time = std::chrono::steady_clock::now();
    }

    CoroutineConnection::~CoroutineConnection() {
        // Cleanup is handled by disconnect()
    }

    Task<Result<void>> CoroutineConnection::start() {
        state_ = ConnectionState::CONNECTED;
        
        try {
            // Start read and write loops concurrently
            auto read_task = read_loop();
            auto write_task = write_loop();
            
            // Note: In a full implementation, we'd properly coordinate these tasks
            // For now, we'll just start the read loop
            co_await read_task;
            
            co_return Result<void>::ok();
            
        } catch (const std::exception& e) {
            co_return Result<void>::error("Failed to start connection: " + std::string(e.what()));
        }
    }

    Task<Result<void>> CoroutineConnection::send_message(const std::vector<uint8_t>& message) {
        if (!is_active() || message.empty() || message.size() > MAX_MESSAGE_SIZE) {
            co_return Result<void>::error("Invalid message or connection not active");
        }
        
        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            
            // Check queue size limit
            if (outgoing_queue_.size() >= MAX_QUEUE_SIZE) {
                co_return Result<void>::error("Outgoing queue full");
            }
            
            outgoing_queue_.push(message);
        }
        
        // Update statistics
        update_stats(0, message.size());
        
        co_return Result<void>::ok();
    }

    Task<void> CoroutineConnection::disconnect(const std::string& reason) {
        if (state_ == ConnectionState::DISCONNECTED) {
            co_return;
        }
        
        state_ = ConnectionState::DISCONNECTING;
        
        if (!reason.empty()) {
            std::cout << "Disconnecting client " << client_id_ << ": " << reason << std::endl;
        }
        
        // Close the socket
        std::visit([](auto& socket) {
            if constexpr (std::is_same_v<std::decay_t<decltype(socket)>, boost::asio::ip::tcp::socket>) {
                if (socket.is_open()) {
                    boost::system::error_code ec;
                    socket.close(ec);
                }
            } else {
                // SSL socket
                if (socket.lowest_layer().is_open()) {
                    boost::system::error_code ec;
                    socket.lowest_layer().close(ec);
                }
            }
        }, socket_variant_);
        
        state_ = ConnectionState::DISCONNECTED;
        
        if (disconnect_handler_) {
            disconnect_handler_(client_id_);
        }
        
        co_return;
    }

    void CoroutineConnection::set_message_handler(std::function<void(ClientId, const std::vector<uint8_t>&)> handler) {
        message_handler_ = handler;
    }

    void CoroutineConnection::set_disconnect_handler(std::function<void(ClientId)> handler) {
        disconnect_handler_ = handler;
    }

    IConnectionManager::ConnectionStats CoroutineConnection::get_stats() const {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        return stats_;
    }

    std::string CoroutineConnection::get_remote_address() const {
        return std::visit([](const auto& socket) -> std::string {
            try {
                if constexpr (std::is_same_v<std::decay_t<decltype(socket)>, boost::asio::ip::tcp::socket>) {
                    if (socket.is_open()) {
                        auto endpoint = socket.remote_endpoint();
                        return endpoint.address().to_string() + ":" + std::to_string(endpoint.port());
                    }
                } else {
                    // SSL socket
                    if (socket.lowest_layer().is_open()) {
                        auto endpoint = socket.lowest_layer().remote_endpoint();
                        return endpoint.address().to_string() + ":" + std::to_string(endpoint.port());
                    }
                }
            } catch (const std::exception&) {
                // Socket might be closed
            }
            return "unknown";
        }, socket_variant_);
    }

    bool CoroutineConnection::check_rate_limit() {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - last_rate_reset_);
        
        if (elapsed.count() >= 1) {
            // Reset counters every second
            last_rate_reset_ = now;
            messages_this_second_ = 0;
            bytes_this_second_ = 0;
            burst_tokens_ = std::min(burst_tokens_.load() + rate_limit_config_.burstAllowance, 
                                   rate_limit_config_.burstAllowance);
        }
        
        // Check per-second limits
        if (messages_this_second_ < rate_limit_config_.maxMessagesPerSecond &&
            bytes_this_second_ < rate_limit_config_.maxBytesPerSecond) {
            messages_this_second_++;
            return true;
        }
        
        // Check burst tokens
        if (burst_tokens_ > 0) {
            burst_tokens_--;
            messages_this_second_++;
            return true;
        }
        
        return false;
    }

    void CoroutineConnection::update_activity() {
        // Update last activity time for connection timeout tracking
        // This would be implemented in a full version
    }

    Task<void> CoroutineConnection::read_loop() {
        while (is_active()) {
            try {
                // Read data based on socket type
                Result<size_t> read_result = std::visit([this](auto& socket) -> Task<Result<size_t>> {
                    co_return co_await read_from_socket(socket, std::span<std::byte>(read_buffer_));
                }, socket_variant_);
                
                // Note: This is simplified - in practice we'd need proper coroutine coordination
                // For now, we'll break the loop as this is a demonstration
                break;
                
            } catch (const std::exception& e) {
                std::cerr << "Read loop error for client " << client_id_ 
                          << ": " << e.what() << std::endl;
                break;
            }
        }
        
        co_return;
    }

    Task<void> CoroutineConnection::write_loop() {
        while (is_active()) {
            std::vector<uint8_t> message;
            
            // Get next message from queue
            {
                std::lock_guard<std::mutex> lock(queue_mutex_);
                if (outgoing_queue_.empty()) {
                    // No messages to send, wait a bit
                    co_await CoroutineNetworkHandler(io_context_).async_wait(std::chrono::milliseconds(10));
                    continue;
                }
                
                message = std::move(outgoing_queue_.front());
                outgoing_queue_.pop();
            }
            
            try {
                // Write message based on socket type
                std::visit([this, &message](auto& socket) -> Task<Result<size_t>> {
                    std::span<const std::byte> buffer(
                        reinterpret_cast<const std::byte*>(message.data()), 
                        message.size());
                    co_return co_await write_to_socket(socket, buffer);
                }, socket_variant_);
                
            } catch (const std::exception& e) {
                std::cerr << "Write loop error for client " << client_id_ 
                          << ": " << e.what() << std::endl;
                break;
            }
        }
        
        co_return;
    }

    Task<void> CoroutineConnection::process_messages() {
        // Process incoming message buffer
        while (message_buffer_.size() >= sizeof(MessageHeader)) {
            // Parse message header
            MessageHeader header;
            std::memcpy(&header, message_buffer_.data(), sizeof(MessageHeader));
            header.length = networkToHost16(header.length);
            
            // Validate header
            if (!validate_message_header(header)) {
                co_await disconnect("Invalid message header");
                co_return;
            }
            
            // Check if we have complete message
            if (message_buffer_.size() < header.length) {
                break; // Wait for more data
            }
            
            // Extract complete message
            std::vector<uint8_t> message(message_buffer_.begin(), 
                                       message_buffer_.begin() + header.length);
            
            // Remove processed message from buffer
            message_buffer_.erase(message_buffer_.begin(), 
                                message_buffer_.begin() + header.length);
            
            // Handle the message
            if (message_handler_) {
                message_handler_(client_id_, message);
            }
            
            // Update statistics
            update_stats(message.size(), 0);
        }
        
        co_return;
    }

    void CoroutineConnection::update_stats(size_t bytes_received, size_t bytes_sent) {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        
        if (bytes_received > 0) {
            stats_.messages_received++;
            stats_.bytes_received += bytes_received;
        }
        
        if (bytes_sent > 0) {
            stats_.messages_sent++;
            stats_.bytes_sent += bytes_sent;
        }
    }

    bool CoroutineConnection::validate_message_header(const MessageHeader& header) const {
        // Check message size bounds
        if (header.length < sizeof(MessageHeader) || header.length > MAX_MESSAGE_SIZE) {
            return false;
        }
        
        // Check message type validity
        if (header.type < MessageType::JOIN_REQUEST || header.type > MessageType::SNAPSHOT_DELTA) {
            return false;
        }
        
        return true;
    }

} // namespace agar::network