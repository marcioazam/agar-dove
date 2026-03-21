#pragma once

#include "agar_server/interfaces.hpp"
#include "agar_server/result.hpp"
#include "agar_server/data_types.hpp"
#include "agar_server/network/coroutine_network_handler.hpp"
#include "agar_server/network/coroutine_connection_manager.hpp"
#include "agar_server/network/network_concepts.hpp"
#include <boost/asio.hpp>
#include <memory>
#include <atomic>

namespace agar::network {

    /**
     * @brief Configuration for coroutine-based network server
     */
    struct CoroutineNetworkServerConfig {
        uint16_t port = 7777;
        std::string bind_address = "0.0.0.0";
        uint32_t max_connections = 1000;
        std::chrono::seconds connection_timeout{30};
        size_t max_message_size = 65535;
        bool enable_tls = false;
        bool use_arena_allocation = true;
        
        // Rate limiting configuration
        RateLimitConfig rate_limit_config;
    };

    /**
     * @brief Modern C++20 coroutine-based network server
     * 
     * Implements INetworkServer using C++20 coroutines for async I/O operations.
     * Provides sub-millisecond latency for high-performance game networking.
     */
    class CoroutineNetworkServer : public INetworkServer {
    public:
        explicit CoroutineNetworkServer(boost::asio::io_context& io_context,
                                       const CoroutineNetworkServerConfig& config = {});
        
        ~CoroutineNetworkServer();

        // Non-copyable but movable
        CoroutineNetworkServer(const CoroutineNetworkServer&) = delete;
        CoroutineNetworkServer& operator=(const CoroutineNetworkServer&) = delete;
        CoroutineNetworkServer(CoroutineNetworkServer&&) noexcept = default;
        CoroutineNetworkServer& operator=(CoroutineNetworkServer&&) noexcept = default;

        // INetworkServer interface
        Result<void> start(const ServerConfig& config) override;
        Result<void> stop() override;
        bool is_running() const override;
        Result<void> broadcast_message(const IMessage& message) override;
        Result<void> send_to_client(ClientId client_id, const IMessage& message) override;
        std::vector<ClientId> get_connected_clients() const override;
        size_t get_connection_count() const override;
        Result<void> disconnect_client(ClientId client_id, const std::string& reason = "") override;
        void set_connection_callback(std::function<void(ClientId)> callback) override;
        void set_disconnection_callback(std::function<void(ClientId)> callback) override;
        void set_message_callback(std::function<void(ClientId, const IMessage&)> callback) override;

        // Coroutine-specific methods
        Task<void> handle_client_connection(boost::asio::ip::tcp::socket socket, ClientId client_id);
        Task<void> broadcast_message_async(const std::vector<uint8_t>& message);
        Task<void> server_maintenance_loop();

        // Configuration and statistics
        void update_config(const CoroutineNetworkServerConfig& config);
        CoroutineNetworkServerConfig get_config() const { return config_; }
        
        struct ServerStats {
            std::atomic<uint64_t> total_connections{0};
            std::atomic<uint64_t> active_connections{0};
            std::atomic<uint64_t> messages_processed{0};
            std::atomic<uint64_t> bytes_transferred{0};
            std::chrono::steady_clock::time_point start_time;
            std::atomic<double> average_latency_ms{0.0};
        };
        
        ServerStats get_stats() const { return stats_; }

        // Advanced features
        void enable_performance_monitoring(bool enable) { performance_monitoring_enabled_ = enable; }
        void set_latency_target(std::chrono::microseconds target) { latency_target_ = target; }
        
        // Health and diagnostics
        bool is_healthy() const;
        std::vector<std::string> get_health_issues() const;

    private:
        boost::asio::io_context& io_context_;
        CoroutineNetworkServerConfig config_;
        
        // Core components
        std::unique_ptr<CoroutineNetworkHandler> network_handler_;
        std::unique_ptr<CoroutineConnectionManager> connection_manager_;
        
        // Server state
        std::atomic<bool> running_{false};
        std::atomic<bool> stopping_{false};
        
        // Event handlers
        std::function<void(ClientId)> connection_callback_;
        std::function<void(ClientId)> disconnection_callback_;
        std::function<void(ClientId, const IMessage&)> message_callback_;
        
        // Statistics and monitoring
        mutable ServerStats stats_;
        std::atomic<bool> performance_monitoring_enabled_{true};
        std::chrono::microseconds latency_target_{1000}; // 1ms target
        
        // Internal tasks
        Task<void> accept_connections_loop();
        Task<void> monitor_performance();
        Task<void> cleanup_connections();
        
        // Helper methods
        void handle_new_connection(ClientId client_id);
        void handle_client_disconnect(ClientId client_id);
        void handle_client_message(ClientId client_id, const std::vector<uint8_t>& message);
        void update_performance_stats();
        
        static constexpr std::chrono::seconds MAINTENANCE_INTERVAL{10};
        static constexpr std::chrono::seconds PERFORMANCE_CHECK_INTERVAL{1};
    };

    /**
     * @brief Factory for creating coroutine network servers
     * 
     * Provides a convenient way to create properly configured coroutine servers.
     */
    class CoroutineNetworkServerFactory {
    public:
        static std::unique_ptr<CoroutineNetworkServer> create_game_server(
            boost::asio::io_context& io_context,
            uint16_t port = 7777,
            uint32_t max_connections = 1000);
        
        static std::unique_ptr<CoroutineNetworkServer> create_high_performance_server(
            boost::asio::io_context& io_context,
            const CoroutineNetworkServerConfig& config);
        
        static std::unique_ptr<CoroutineNetworkServer> create_tls_server(
            boost::asio::io_context& io_context,
            const CoroutineNetworkServerConfig& config,
            const std::string& cert_file,
            const std::string& key_file);
    };

    /**
     * @brief Performance optimizer for coroutine network operations
     * 
     * Provides utilities to optimize coroutine-based networking for sub-millisecond latency.
     */
    class CoroutinePerformanceOptimizer {
    public:
        explicit CoroutinePerformanceOptimizer(CoroutineNetworkServer& server);
        
        // Performance tuning
        void optimize_for_latency();
        void optimize_for_throughput();
        void optimize_for_memory_usage();
        
        // Monitoring and analysis
        void start_latency_monitoring();
        void stop_latency_monitoring();
        std::chrono::microseconds get_average_latency() const;
        std::chrono::microseconds get_p99_latency() const;
        
        // Recommendations
        struct PerformanceRecommendation {
            std::string category;
            std::string description;
            std::string action;
            int priority; // 1-10, 10 being highest
        };
        
        std::vector<PerformanceRecommendation> analyze_performance() const;

    private:
        CoroutineNetworkServer& server_;
        std::atomic<bool> monitoring_active_{false};
        
        // Latency tracking
        mutable std::mutex latency_mutex_;
        std::vector<std::chrono::microseconds> latency_samples_;
        
        void collect_latency_sample(std::chrono::microseconds latency);
        void optimize_io_context();
        void optimize_memory_allocation();
        void optimize_coroutine_scheduling();
    };

} // namespace agar::network