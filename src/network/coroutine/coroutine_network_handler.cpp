/**
 * @file coroutine_network_handler.cpp
 * @brief Implementation of C++20 coroutine-based network operations
 */

#include "agar_server/network/coroutine_network_handler.hpp"
#include "network/protocol/protocol.hpp"
#include <iostream>
#include <algorithm>

namespace agar::network {

    CoroutineNetworkHandler::CoroutineNetworkHandler(boost::asio::io_context& io_context)
        : io_context_(io_context)
        , acceptor_(std::make_unique<boost::asio::ip::tcp::acceptor>(io_context))
        , timer_(std::make_unique<boost::asio::steady_timer>(io_context))
    {
    }

    CoroutineNetworkHandler::~CoroutineNetworkHandler() {
        stop();
    }

    AwaitableAccept CoroutineNetworkHandler::async_accept() {
        return AwaitableAccept(*acceptor_);
    }

    AwaitableTlsHandshake CoroutineNetworkHandler::async_tls_handshake(
        boost::asio::ssl::stream<boost::asio::ip::tcp::socket>& ssl_socket) {
        return AwaitableTlsHandshake(ssl_socket);
    }

    AwaitableTimer CoroutineNetworkHandler::async_wait(std::chrono::milliseconds duration) {
        return AwaitableTimer(*timer_, duration);
    }

    Task<void> CoroutineNetworkHandler::handle_connection(boost::asio::ip::tcp::socket socket, ClientId client_id) {
        register_connection(client_id);
        
        try {
            std::cout << "Starting coroutine-based connection handling for client " << client_id << std::endl;
            
            // Start message reading loop
            co_await read_message_loop(socket, client_id);
            
        } catch (const std::exception& e) {
            std::cerr << "Connection error for client " << client_id << ": " << e.what() << std::endl;
        }
        
        // Cleanup connection
        co_await cleanup_connection(client_id);
        
        if (disconnect_handler_) {
            disconnect_handler_(client_id);
        }
    }

    Task<void> CoroutineNetworkHandler::handle_tls_connection(
        boost::asio::ssl::stream<boost::asio::ip::tcp::socket> ssl_socket, ClientId client_id) {
        
        register_connection(client_id);
        
        try {
            std::cout << "Starting TLS handshake for client " << client_id << std::endl;
            
            // Perform TLS handshake
            auto handshake_result = co_await async_tls_handshake(ssl_socket);
            if (handshake_result.is_error()) {
                std::cerr << "TLS handshake failed for client " << client_id 
                          << ": " << handshake_result.error() << std::endl;
                co_return;
            }
            
            std::cout << "TLS handshake successful for client " << client_id << std::endl;
            
            // Start message reading loop with SSL socket
            // Note: This would require adapting read_message_loop for SSL sockets
            // For now, we'll use the regular socket after extracting it
            // In a full implementation, we'd have separate SSL message handling
            
        } catch (const std::exception& e) {
            std::cerr << "TLS connection error for client " << client_id << ": " << e.what() << std::endl;
        }
        
        // Cleanup connection
        co_await cleanup_connection(client_id);
        
        if (disconnect_handler_) {
            disconnect_handler_(client_id);
        }
    }

    Task<Result<std::vector<uint8_t>>> CoroutineNetworkHandler::process_game_message(std::span<const std::byte> data) {
        try {
            // Validate message size
            if (data.size() > max_message_size_) {
                co_return Result<std::vector<uint8_t>>::error("Message too large");
            }
            
            if (data.size() < sizeof(MessageHeader)) {
                co_return Result<std::vector<uint8_t>>::error("Message too small");
            }
            
            // Parse message header
            MessageHeader header;
            std::memcpy(&header, data.data(), sizeof(MessageHeader));
            
            // Convert from network byte order
            header.length = networkToHost16(header.length);
            
            // Validate header
            if (header.length != data.size()) {
                co_return Result<std::vector<uint8_t>>::error("Invalid message length");
            }
            
            if (header.type < MessageType::JOIN_REQUEST || header.type > MessageType::SNAPSHOT_DELTA) {
                co_return Result<std::vector<uint8_t>>::error("Invalid message type");
            }
            
            // Convert to vector for processing
            std::vector<uint8_t> message_data(data.begin(), data.end());
            
            co_return Result<std::vector<uint8_t>>::ok(std::move(message_data));
            
        } catch (const std::exception& e) {
            co_return Result<std::vector<uint8_t>>::error("Message processing failed: " + std::string(e.what()));
        }
    }

    Task<void> CoroutineNetworkHandler::connection_keepalive(ClientId client_id, std::chrono::seconds interval) {
        while (running_) {
            // Wait for the specified interval
            co_await async_wait(std::chrono::duration_cast<std::chrono::milliseconds>(interval));
            
            // Check if connection is still active
            {
                std::lock_guard<std::mutex> lock(connections_mutex_);
                auto it = connections_.find(client_id);
                if (it == connections_.end() || !it->second->is_active.load()) {
                    co_return; // Connection no longer active
                }
                
                // Update last activity time
                it->second->last_activity = std::chrono::steady_clock::now();
            }
            
            // Check for timeout
            auto stats = get_connection_stats(client_id);
            auto now = std::chrono::steady_clock::now();
            auto time_since_activity = now - stats.last_activity;
            
            if (time_since_activity > connection_timeout_) {
                std::cout << "Connection " << client_id << " timed out" << std::endl;
                co_await cleanup_connection(client_id);
                co_return;
            }
        }
    }

    void CoroutineNetworkHandler::set_message_handler(std::function<void(ClientId, const std::vector<uint8_t>&)> handler) {
        message_handler_ = handler;
    }

    void CoroutineNetworkHandler::set_disconnect_handler(std::function<void(ClientId)> handler) {
        disconnect_handler_ = handler;
    }

    CoroutineConnectionStats CoroutineNetworkHandler::get_connection_stats(ClientId client_id) const {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        auto it = connections_.find(client_id);
        if (it != connections_.end()) {
            return *it->second;
        }
        return CoroutineConnectionStats{}; // Return default stats if not found
    }

    size_t CoroutineNetworkHandler::get_active_connection_count() const {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        return std::count_if(connections_.begin(), connections_.end(),
            [](const auto& pair) { return pair.second->is_active.load(); });
    }

    std::vector<ClientId> CoroutineNetworkHandler::get_active_connections() const {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        std::vector<ClientId> active_connections;
        
        for (const auto& pair : connections_) {
            if (pair.second->is_active.load()) {
                active_connections.push_back(pair.first);
            }
        }
        
        return active_connections;
    }

    Result<void> CoroutineNetworkHandler::start(uint16_t port, const std::string& bind_address) {
        if (running_) {
            return Result<void>::error("Handler already running");
        }
        
        try {
            // Create endpoint
            boost::asio::ip::tcp::endpoint endpoint(
                boost::asio::ip::address::from_string(bind_address), port);
            
            // Open and configure acceptor
            acceptor_->open(endpoint.protocol());
            acceptor_->set_option(boost::asio::ip::tcp::acceptor::reuse_address(true));
            acceptor_->bind(endpoint);
            acceptor_->listen();
            
            running_ = true;
            
            std::cout << "Coroutine network handler started on " << bind_address 
                      << ":" << port << std::endl;
            
            // Start accept loop
            accept_loop();
            
            return Result<void>::ok();
            
        } catch (const std::exception& e) {
            return Result<void>::error("Failed to start handler: " + std::string(e.what()));
        }
    }

    void CoroutineNetworkHandler::stop() {
        if (!running_) {
            return;
        }
        
        running_ = false;
        
        // Close acceptor
        if (acceptor_ && acceptor_->is_open()) {
            boost::system::error_code ec;
            acceptor_->close(ec);
        }
        
        // Cleanup all connections
        std::vector<ClientId> active_connections = get_active_connections();
        for (ClientId client_id : active_connections) {
            cleanup_connection(client_id);
        }
        
        std::cout << "Coroutine network handler stopped" << std::endl;
    }

    Task<void> CoroutineNetworkHandler::accept_loop() {
        while (running_) {
            try {
                // Accept new connection
                auto accept_result = co_await async_accept();
                if (accept_result.is_error()) {
                    if (running_) { // Only log if we're still supposed to be running
                        std::cerr << "Accept failed: " << accept_result.error() << std::endl;
                    }
                    continue;
                }
                
                auto socket = accept_result.take_value();
                
                // Generate client ID (simplified - in production use proper ID generation)
                static std::atomic<ClientId> next_id{1};
                ClientId client_id = next_id.fetch_add(1);
                
                std::cout << "Accepted new connection, assigned client ID " << client_id << std::endl;
                
                // Start connection handling coroutine
                handle_connection(std::move(socket), client_id);
                
            } catch (const std::exception& e) {
                if (running_) {
                    std::cerr << "Accept loop error: " << e.what() << std::endl;
                }
            }
        }
    }

    Task<void> CoroutineNetworkHandler::read_message_loop(boost::asio::ip::tcp::socket& socket, ClientId client_id) {
        std::vector<std::byte> read_buffer(READ_BUFFER_SIZE);
        std::vector<std::byte> message_buffer;
        
        while (running_ && socket.is_open()) {
            try {
                // Read data from socket
                auto read_result = co_await async_read(socket, std::span<std::byte>(read_buffer));
                if (read_result.is_error()) {
                    std::cout << "Read failed for client " << client_id 
                              << ": " << read_result.error() << std::endl;
                    break;
                }
                
                size_t bytes_read = read_result.value();
                if (bytes_read == 0) {
                    std::cout << "Client " << client_id << " disconnected" << std::endl;
                    break;
                }
                
                // Update statistics
                {
                    std::lock_guard<std::mutex> lock(connections_mutex_);
                    auto it = connections_.find(client_id);
                    if (it != connections_.end()) {
                        it->second->bytes_received += bytes_read;
                        it->second->last_activity = std::chrono::steady_clock::now();
                    }
                }
                
                // Append to message buffer
                message_buffer.insert(message_buffer.end(), 
                                    read_buffer.begin(), 
                                    read_buffer.begin() + bytes_read);
                
                // Process complete messages
                while (message_buffer.size() >= sizeof(MessageHeader)) {
                    // Parse message header
                    MessageHeader header;
                    std::memcpy(&header, message_buffer.data(), sizeof(MessageHeader));
                    header.length = networkToHost16(header.length);
                    
                    // Check if we have complete message
                    if (message_buffer.size() < header.length) {
                        break; // Wait for more data
                    }
                    
                    // Extract complete message
                    std::span<const std::byte> message_data(message_buffer.data(), header.length);
                    
                    // Process the message
                    auto process_result = co_await process_game_message(message_data);
                    if (process_result.is_ok() && message_handler_) {
                        auto processed_message = process_result.take_value();
                        message_handler_(client_id, processed_message);
                        
                        // Update message statistics
                        {
                            std::lock_guard<std::mutex> lock(connections_mutex_);
                            auto it = connections_.find(client_id);
                            if (it != connections_.end()) {
                                it->second->messages_received++;
                            }
                        }
                    }
                    
                    // Remove processed message from buffer
                    message_buffer.erase(message_buffer.begin(), 
                                       message_buffer.begin() + header.length);
                }
                
            } catch (const std::exception& e) {
                std::cerr << "Message loop error for client " << client_id 
                          << ": " << e.what() << std::endl;
                break;
            }
        }
    }

    Task<void> CoroutineNetworkHandler::cleanup_connection(ClientId client_id) {
        std::cout << "Cleaning up connection for client " << client_id << std::endl;
        
        {
            std::lock_guard<std::mutex> lock(connections_mutex_);
            auto it = connections_.find(client_id);
            if (it != connections_.end()) {
                it->second->is_active = false;
                connections_.erase(it);
            }
        }
        
        co_return;
    }

    void CoroutineNetworkHandler::register_connection(ClientId client_id) {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        
        auto stats = std::make_shared<CoroutineConnectionStats>();
        stats->connect_time = std::chrono::steady_clock::now();
        stats->last_activity = stats->connect_time;
        stats->is_active = true;
        
        connections_[client_id] = stats;
        
        std::cout << "Registered connection for client " << client_id << std::endl;
    }

    void CoroutineNetworkHandler::unregister_connection(ClientId client_id) {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        connections_.erase(client_id);
        
        std::cout << "Unregistered connection for client " << client_id << std::endl;
    }

} // namespace agar::network