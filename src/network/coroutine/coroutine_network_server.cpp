/**
 * @file coroutine_network_server.cpp
 * @brief Implementation of C++20 coroutine-based network server
 */

#include "agar_server/network/coroutine_network_server.hpp"
#include <iostream>
#include <algorithm>
#include <numeric>

namespace agar::network {

    CoroutineNetworkServer::CoroutineNetworkServer(boost::asio::io_context& io_context,
                                                   const CoroutineNetworkServerConfig& config)
        : io_context_(io_context)
        , config_(config)
        , network_handler_(std::make_unique<CoroutineNetworkHandler>(io_context))
        , connection_manager_(std::make_unique<CoroutineConnectionManager>(io_context))
    {
        stats_.start_time = std::chrono::steady_clock::now();
        
        // Configure components
        network_handler_->set_max_message_size(config_.max_message_size);
        network_handler_->set_connection_timeout(config_.connection_timeout);
        
        connection_manager_->set_connection_timeout(config_.connection_timeout);
        connection_manager_->set_max_connections(config_.max_connections);
        connection_manager_->enable_arena_allocation(config_.use_arena_allocation);
        
        // Set up event handlers
        connection_manager_->set_message_handler(
            [this](ClientId client_id, const std::vector<uint8_t>& message) {
                handle_client_message(client_id, message);
            });
        
        connection_manager_->set_disconnect_handler(
            [this](ClientId client_id) {
                handle_client_disconnect(client_id);
            });
    }

    CoroutineNetworkServer::~CoroutineNetworkServer() {
        stop();
    }

    Result<void> CoroutineNetworkServer::start(const ServerConfig& config) {
        if (running_) {
            return Result<void>::error("Server already running");
        }
        
        try {
            // Start network handler
            auto start_result = network_handler_->start(config_.port, config_.bind_address);
            if (start_result.is_error()) {
                return start_result;
            }
            
            running_ = true;
            stopping_ = false;
            
            std::cout << "Coroutine network server started on " << config_.bind_address 
                      << ":" << config_.port << std::endl;
            
            // Start background tasks
            accept_connections_loop();
            server_maintenance_loop();
            
            if (performance_monitoring_enabled_) {
                monitor_performance();
            }
            
            return Result<void>::ok();
            
        } catch (const std::exception& e) {
            return Result<void>::error("Failed to start server: " + std::string(e.what()));
        }
    }

    Result<void> CoroutineNetworkServer::stop() {
        if (!running_ || stopping_.exchange(true)) {
            return Result<void>::ok();
        }
        
        std::cout << "Stopping coroutine network server..." << std::endl;
        
        // Stop network handler
        network_handler_->stop();
        
        // Disconnect all clients
        auto active_clients = get_connected_clients();
        for (ClientId client_id : active_clients) {
            disconnect_client(client_id, "Server shutdown");
        }
        
        running_ = false;
        std::cout << "Coroutine network server stopped" << std::endl;
        
        return Result<void>::ok();
    }

    bool CoroutineNetworkServer::is_running() const {
        return running_;
    }

    Result<void> CoroutineNetworkServer::broadcast_message(const IMessage& message) {
        // Convert IMessage to bytes (simplified - would need proper serialization)
        std::vector<uint8_t> message_data; // Placeholder
        
        // Broadcast asynchronously
        broadcast_message_async(message_data);
        
        return Result<void>::ok();
    }

    Result<void> CoroutineNetworkServer::send_to_client(ClientId client_id, const IMessage& message) {
        // Convert IMessage to bytes (simplified - would need proper serialization)
        std::vector<uint8_t> message_data; // Placeholder
        
        return connection_manager_->send_message(client_id, message_data);
    }

    std::vector<ClientId> CoroutineNetworkServer::get_connected_clients() const {
        return connection_manager_->get_active_connections();
    }

    size_t CoroutineNetworkServer::get_connection_count() const {
        return connection_manager_->get_active_connections().size();
    }

    Result<void> CoroutineNetworkServer::disconnect_client(ClientId client_id, const std::string& reason) {
        return connection_manager_->disconnect_connection(client_id, reason);
    }

    void CoroutineNetworkServer::set_connection_callback(std::function<void(ClientId)> callback) {
        connection_callback_ = callback;
    }

    void CoroutineNetworkServer::set_disconnection_callback(std::function<void(ClientId)> callback) {
        disconnection_callback_ = callback;
    }

    void CoroutineNetworkServer::set_message_callback(std::function<void(ClientId, const IMessage&)> callback) {
        message_callback_ = callback;
    }

    Task<void> CoroutineNetworkServer::handle_client_connection(boost::asio::ip::tcp::socket socket, ClientId client_id) {
        try {
            std::cout << "Handling new client connection " << client_id << " with coroutines" << std::endl;
            
            // Create connection through connection manager
            auto create_result = connection_manager_->create_connection(
                std::move(socket), client_id, config_.rate_limit_config);
            
            if (create_result.is_error()) {
                std::cerr << "Failed to create connection for client " << client_id 
                          << ": " << create_result.error() << std::endl;
                co_return;
            }
            
            // Start the connection
            auto start_result = connection_manager_->start_connection(client_id);
            if (start_result.is_error()) {
                std::cerr << "Failed to start connection for client " << client_id 
                          << ": " << start_result.error() << std::endl;
                co_return;
            }
            
            // Update statistics
            stats_.total_connections++;
            stats_.active_connections++;
            
            // Notify connection callback
            handle_new_connection(client_id);
            
        } catch (const std::exception& e) {
            std::cerr << "Error handling client connection " << client_id 
                      << ": " << e.what() << std::endl;
        }
    }

    Task<void> CoroutineNetworkServer::broadcast_message_async(const std::vector<uint8_t>& message) {
        co_await connection_manager_->broadcast_message_async(message);
        
        // Update statistics
        stats_.messages_processed += get_connection_count();
        stats_.bytes_transferred += message.size() * get_connection_count();
    }

    Task<void> CoroutineNetworkServer::server_maintenance_loop() {
        while (running_) {
            try {
                // Wait for maintenance interval
                co_await network_handler_->async_wait(
                    std::chrono::duration_cast<std::chrono::milliseconds>(MAINTENANCE_INTERVAL));
                
                if (!running_) break;
                
                // Perform maintenance tasks
                co_await cleanup_connections();
                update_performance_stats();
                
                std::cout << "Server maintenance: " << get_connection_count() 
                          << " active connections" << std::endl;
                
            } catch (const std::exception& e) {
                std::cerr << "Server maintenance error: " << e.what() << std::endl;
            }
        }
    }

    void CoroutineNetworkServer::update_config(const CoroutineNetworkServerConfig& config) {
        config_ = config;
        
        // Update component configurations
        network_handler_->set_max_message_size(config_.max_message_size);
        network_handler_->set_connection_timeout(config_.connection_timeout);
        
        connection_manager_->set_connection_timeout(config_.connection_timeout);
        connection_manager_->set_max_connections(config_.max_connections);
        connection_manager_->enable_arena_allocation(config_.use_arena_allocation);
    }

    bool CoroutineNetworkServer::is_healthy() const {
        // Check if server is running and responsive
        if (!running_) return false;
        
        // Check connection count is within limits
        size_t connection_count = get_connection_count();
        if (connection_count > config_.max_connections * 0.9) {
            return false; // Near capacity
        }
        
        // Check average latency is within target
        if (performance_monitoring_enabled_) {
            auto avg_latency = std::chrono::microseconds(static_cast<long>(stats_.average_latency_ms.load() * 1000));
            if (avg_latency > latency_target_) {
                return false;
            }
        }
        
        return true;
    }

    std::vector<std::string> CoroutineNetworkServer::get_health_issues() const {
        std::vector<std::string> issues;
        
        if (!running_) {
            issues.push_back("Server not running");
        }
        
        size_t connection_count = get_connection_count();
        if (connection_count > config_.max_connections * 0.9) {
            issues.push_back("Connection count near maximum (" + 
                            std::to_string(connection_count) + "/" + 
                            std::to_string(config_.max_connections) + ")");
        }
        
        if (performance_monitoring_enabled_) {
            auto avg_latency = std::chrono::microseconds(static_cast<long>(stats_.average_latency_ms.load() * 1000));
            if (avg_latency > latency_target_) {
                issues.push_back("Average latency (" + 
                                std::to_string(avg_latency.count()) + "μs) exceeds target (" + 
                                std::to_string(latency_target_.count()) + "μs)");
            }
        }
        
        return issues;
    }

    Task<void> CoroutineNetworkServer::accept_connections_loop() {
        while (running_) {
            try {
                // Accept new connection
                auto accept_result = co_await network_handler_->async_accept();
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
                
                // Handle connection in separate coroutine
                handle_client_connection(std::move(socket), client_id);
                
            } catch (const std::exception& e) {
                if (running_) {
                    std::cerr << "Accept loop error: " << e.what() << std::endl;
                }
            }
        }
    }

    Task<void> CoroutineNetworkServer::monitor_performance() {
        while (running_ && performance_monitoring_enabled_) {
            try {
                // Wait for performance check interval
                co_await network_handler_->async_wait(
                    std::chrono::duration_cast<std::chrono::milliseconds>(PERFORMANCE_CHECK_INTERVAL));
                
                if (!running_) break;
                
                update_performance_stats();
                
                // Check if performance is degrading
                auto avg_latency = std::chrono::microseconds(static_cast<long>(stats_.average_latency_ms.load() * 1000));
                if (avg_latency > latency_target_ * 2) {
                    std::cerr << "WARNING: Average latency (" << avg_latency.count() 
                              << "μs) significantly exceeds target (" << latency_target_.count() << "μs)" << std::endl;
                }
                
            } catch (const std::exception& e) {
                std::cerr << "Performance monitoring error: " << e.what() << std::endl;
            }
        }
    }

    Task<void> CoroutineNetworkServer::cleanup_connections() {
        co_await connection_manager_->cleanup_inactive_connections();
        
        // Update active connection count
        stats_.active_connections = get_connection_count();
    }

    void CoroutineNetworkServer::handle_new_connection(ClientId client_id) {
        std::cout << "New coroutine-based client connected with ID " << client_id << std::endl;
        
        if (connection_callback_) {
            connection_callback_(client_id);
        }
    }

    void CoroutineNetworkServer::handle_client_disconnect(ClientId client_id) {
        std::cout << "Coroutine-based client " << client_id << " disconnected" << std::endl;
        
        // Update statistics
        if (stats_.active_connections > 0) {
            stats_.active_connections--;
        }
        
        if (disconnection_callback_) {
            disconnection_callback_(client_id);
        }
    }

    void CoroutineNetworkServer::handle_client_message(ClientId client_id, const std::vector<uint8_t>& message) {
        // Update statistics
        stats_.messages_processed++;
        stats_.bytes_transferred += message.size();
        
        // Convert to IMessage and call callback (simplified)
        if (message_callback_) {
            // Would need proper message deserialization here
            // message_callback_(client_id, deserialized_message);
        }
    }

    void CoroutineNetworkServer::update_performance_stats() {
        // Calculate average latency (simplified - would need actual latency measurements)
        // This is a placeholder implementation
        double simulated_latency = 0.5; // 0.5ms average
        stats_.average_latency_ms = simulated_latency;
    }

    // Factory Implementation

    std::unique_ptr<CoroutineNetworkServer> CoroutineNetworkServerFactory::create_game_server(
        boost::asio::io_context& io_context,
        uint16_t port,
        uint32_t max_connections) {
        
        CoroutineNetworkServerConfig config;
        config.port = port;
        config.max_connections = max_connections;
        config.use_arena_allocation = true;
        config.connection_timeout = std::chrono::seconds(30);
        
        return std::make_unique<CoroutineNetworkServer>(io_context, config);
    }

    std::unique_ptr<CoroutineNetworkServer> CoroutineNetworkServerFactory::create_high_performance_server(
        boost::asio::io_context& io_context,
        const CoroutineNetworkServerConfig& config) {
        
        auto server = std::make_unique<CoroutineNetworkServer>(io_context, config);
        
        // Optimize for performance
        server->enable_performance_monitoring(true);
        server->set_latency_target(std::chrono::microseconds(500)); // 0.5ms target
        
        return server;
    }

    std::unique_ptr<CoroutineNetworkServer> CoroutineNetworkServerFactory::create_tls_server(
        boost::asio::io_context& io_context,
        const CoroutineNetworkServerConfig& config,
        const std::string& cert_file,
        const std::string& key_file) {
        
        CoroutineNetworkServerConfig tls_config = config;
        tls_config.enable_tls = true;
        
        auto server = std::make_unique<CoroutineNetworkServer>(io_context, tls_config);
        
        // TLS configuration would be set up here
        std::cout << "TLS server created with cert: " << cert_file << ", key: " << key_file << std::endl;
        
        return server;
    }

    // Performance Optimizer Implementation

    CoroutinePerformanceOptimizer::CoroutinePerformanceOptimizer(CoroutineNetworkServer& server)
        : server_(server) {
    }

    void CoroutinePerformanceOptimizer::optimize_for_latency() {
        std::cout << "Optimizing coroutine server for latency..." << std::endl;
        
        optimize_io_context();
        optimize_coroutine_scheduling();
        
        // Set aggressive latency target
        server_.set_latency_target(std::chrono::microseconds(500));
    }

    void CoroutinePerformanceOptimizer::optimize_for_throughput() {
        std::cout << "Optimizing coroutine server for throughput..." << std::endl;
        
        optimize_memory_allocation();
        
        // Increase connection limits for throughput
        auto config = server_.get_config();
        config.max_connections = std::min(config.max_connections * 2, 10000u);
        server_.update_config(config);
    }

    void CoroutinePerformanceOptimizer::optimize_for_memory_usage() {
        std::cout << "Optimizing coroutine server for memory usage..." << std::endl;
        
        // Enable arena allocation
        auto config = server_.get_config();
        config.use_arena_allocation = true;
        server_.update_config(config);
    }

    void CoroutinePerformanceOptimizer::start_latency_monitoring() {
        monitoring_active_ = true;
        std::cout << "Started latency monitoring for coroutine server" << std::endl;
    }

    void CoroutinePerformanceOptimizer::stop_latency_monitoring() {
        monitoring_active_ = false;
        std::cout << "Stopped latency monitoring for coroutine server" << std::endl;
    }

    std::chrono::microseconds CoroutinePerformanceOptimizer::get_average_latency() const {
        std::lock_guard<std::mutex> lock(latency_mutex_);
        
        if (latency_samples_.empty()) {
            return std::chrono::microseconds(0);
        }
        
        auto total = std::accumulate(latency_samples_.begin(), latency_samples_.end(), 
                                   std::chrono::microseconds(0));
        return total / latency_samples_.size();
    }

    std::chrono::microseconds CoroutinePerformanceOptimizer::get_p99_latency() const {
        std::lock_guard<std::mutex> lock(latency_mutex_);
        
        if (latency_samples_.empty()) {
            return std::chrono::microseconds(0);
        }
        
        auto sorted_samples = latency_samples_;
        std::sort(sorted_samples.begin(), sorted_samples.end());
        
        size_t p99_index = static_cast<size_t>(sorted_samples.size() * 0.99);
        return sorted_samples[std::min(p99_index, sorted_samples.size() - 1)];
    }

    std::vector<CoroutinePerformanceOptimizer::PerformanceRecommendation> 
    CoroutinePerformanceOptimizer::analyze_performance() const {
        
        std::vector<PerformanceRecommendation> recommendations;
        
        auto stats = server_.get_stats();
        auto avg_latency = get_average_latency();
        
        // Analyze latency
        if (avg_latency > std::chrono::microseconds(1000)) {
            recommendations.push_back({
                "Latency",
                "Average latency exceeds 1ms target",
                "Consider optimizing I/O operations and reducing coroutine overhead",
                8
            });
        }
        
        // Analyze connection count
        if (stats.active_connections > 800) {
            recommendations.push_back({
                "Connections",
                "High connection count may impact performance",
                "Consider implementing connection pooling or load balancing",
                6
            });
        }
        
        // Analyze memory usage
        recommendations.push_back({
            "Memory",
            "Enable arena allocation for better memory management",
            "Configure arena allocator for game objects",
            7
        });
        
        return recommendations;
    }

    void CoroutinePerformanceOptimizer::collect_latency_sample(std::chrono::microseconds latency) {
        if (!monitoring_active_) return;
        
        std::lock_guard<std::mutex> lock(latency_mutex_);
        
        latency_samples_.push_back(latency);
        
        // Keep only recent samples (last 1000)
        if (latency_samples_.size() > 1000) {
            latency_samples_.erase(latency_samples_.begin());
        }
    }

    void CoroutinePerformanceOptimizer::optimize_io_context() {
        // Placeholder for I/O context optimization
        std::cout << "Optimizing I/O context for coroutine operations" << std::endl;
    }

    void CoroutinePerformanceOptimizer::optimize_memory_allocation() {
        // Placeholder for memory allocation optimization
        std::cout << "Optimizing memory allocation for coroutines" << std::endl;
    }

    void CoroutinePerformanceOptimizer::optimize_coroutine_scheduling() {
        // Placeholder for coroutine scheduling optimization
        std::cout << "Optimizing coroutine scheduling" << std::endl;
    }

} // namespace agar::network