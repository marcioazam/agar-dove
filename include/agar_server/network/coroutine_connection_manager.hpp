#pragma once

#include "agar_server/network/coroutine_network_handler.hpp"
#include "agar_server/interfaces.hpp"
#include "agar_server/result.hpp"
#include "agar_server/data_types.hpp"
#include "agar_server/memory/arena_allocator.hpp"
#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>
#include <memory>
#include <unordered_map>
#include <concepts>

namespace agar::network {

    // C++20 concept for connection types
    template<typename T>
    concept ConnectionType = requires(T t) {
        { t.get_client_id() } -> std::convertible_to<ClientId>;
        { t.is_active() } -> std::convertible_to<bool>;
        { t.send_message(std::vector<uint8_t>{}) } -> std::convertible_to<Task<Result<void>>>;
        { t.disconnect() } -> std::convertible_to<Task<void>>;
    };

    // Forward declaration
    class CoroutineConnection;

    /**
     * @brief Coroutine-based connection manager
     * 
     * Manages client connections using C++20 coroutines for async I/O operations.
     * Integrates with arena allocator for efficient memory management.
     */
    class CoroutineConnectionManager : public IConnectionManager {
    public:
        explicit CoroutineConnectionManager(boost::asio::io_context& io_context);
        ~CoroutineConnectionManager();

        // Non-copyable but movable
        CoroutineConnectionManager(const CoroutineConnectionManager&) = delete;
        CoroutineConnectionManager& operator=(const CoroutineConnectionManager&) = delete;
        CoroutineConnectionManager(CoroutineConnectionManager&&) noexcept = default;
        CoroutineConnectionManager& operator=(CoroutineConnectionManager&&) noexcept = default;

        // IConnectionManager interface
        Result<void> create_connection(boost::asio::ip::tcp::socket socket,
                                      ClientId client_id,
                                      const RateLimitConfig& rate_limit_config) override;
        
        Result<void> start_connection(ClientId client_id) override;
        Result<void> send_message(ClientId client_id, const std::vector<uint8_t>& message) override;
        Result<void> disconnect_connection(ClientId client_id, const std::string& reason = "") override;
        bool is_connection_active(ClientId client_id) const override;
        Result<ConnectionState> get_connection_state(ClientId client_id) const override;
        std::vector<ClientId> get_active_connections() const override;
        void set_message_handler(MessageHandler handler) override;
        void set_disconnect_handler(DisconnectHandler handler) override;
        Result<ConnectionStats> get_connection_stats(ClientId client_id) const override;
        Result<std::string> get_remote_address(ClientId client_id) const override;

        // Coroutine-specific methods
        Task<Result<void>> create_tls_connection(boost::asio::ssl::stream<boost::asio::ip::tcp::socket> ssl_socket,
                                                ClientId client_id,
                                                const RateLimitConfig& rate_limit_config);
        
        Task<void> broadcast_message_async(const std::vector<uint8_t>& message);
        Task<void> cleanup_inactive_connections();
        
        // Configuration
        void set_connection_timeout(std::chrono::seconds timeout) { connection_timeout_ = timeout; }
        void set_max_connections(size_t max_connections) { max_connections_ = max_connections; }
        void enable_arena_allocation(bool enable) { use_arena_allocation_ = enable; }

        // Statistics and monitoring
        size_t get_total_connections() const;
        size_t get_memory_usage() const;
        double get_average_latency() const;

    private:
        boost::asio::io_context& io_context_;
        std::unique_ptr<CoroutineNetworkHandler> network_handler_;
        
        // Connection storage with arena allocation
        using ConnectionAllocator = memory::ArenaAllocator<CoroutineConnection>;
        std::unique_ptr<ConnectionAllocator> connection_allocator_;
        
        mutable std::mutex connections_mutex_;
        std::unordered_map<ClientId, std::shared_ptr<CoroutineConnection>> connections_;
        
        // Event handlers
        MessageHandler message_handler_;
        DisconnectHandler disconnect_handler_;
        
        // Configuration
        std::chrono::seconds connection_timeout_{30};
        size_t max_connections_{1000};
        bool use_arena_allocation_{true};
        
        // Statistics
        mutable std::mutex stats_mutex_;
        std::atomic<size_t> total_connections_created_{0};
        std::atomic<size_t> total_messages_processed_{0};
        
        // Internal helpers
        std::shared_ptr<CoroutineConnection> create_connection_internal(
            boost::asio::ip::tcp::socket socket,
            ClientId client_id,
            const RateLimitConfig& rate_limit_config);
        
        void handle_connection_message(ClientId client_id, const std::vector<uint8_t>& message);
        void handle_connection_disconnect(ClientId client_id);
        Task<void> connection_cleanup_task();
    };

    /**
     * @brief Individual coroutine-based connection
     * 
     * Represents a single client connection managed with C++20 coroutines.
     * Supports both regular TCP and TLS connections.
     */
    class CoroutineConnection : public std::enable_shared_from_this<CoroutineConnection> {
    public:
        CoroutineConnection(boost::asio::ip::tcp::socket socket,
                           ClientId client_id,
                           const RateLimitConfig& rate_limit_config,
                           boost::asio::io_context& io_context);
        
        CoroutineConnection(boost::asio::ssl::stream<boost::asio::ip::tcp::socket> ssl_socket,
                           ClientId client_id,
                           const RateLimitConfig& rate_limit_config,
                           boost::asio::io_context& io_context);
        
        ~CoroutineConnection();

        // Connection interface
        ClientId get_client_id() const noexcept { return client_id_; }
        bool is_active() const noexcept { return state_ == ConnectionState::CONNECTED || state_ == ConnectionState::AUTHENTICATED; }
        ConnectionState get_state() const noexcept { return state_; }
        
        Task<Result<void>> start();
        Task<Result<void>> send_message(const std::vector<uint8_t>& message);
        Task<void> disconnect(const std::string& reason = "");
        
        // Configuration
        void set_message_handler(std::function<void(ClientId, const std::vector<uint8_t>&)> handler);
        void set_disconnect_handler(std::function<void(ClientId)> handler);
        
        // Statistics
        ConnectionStats get_stats() const;
        std::string get_remote_address() const;
        
        // Rate limiting
        bool check_rate_limit();
        void update_activity();

    private:
        boost::asio::io_context& io_context_;
        ClientId client_id_;
        RateLimitConfig rate_limit_config_;
        
        // Socket management (variant for TCP vs TLS)
        std::variant<
            boost::asio::ip::tcp::socket,
            boost::asio::ssl::stream<boost::asio::ip::tcp::socket>
        > socket_variant_;
        
        bool is_tls_connection_;
        std::atomic<ConnectionState> state_{ConnectionState::CONNECTING};
        
        // Message handling
        std::function<void(ClientId, const std::vector<uint8_t>&)> message_handler_;
        std::function<void(ClientId)> disconnect_handler_;
        
        // Buffers and queues
        std::vector<std::byte> read_buffer_;
        std::vector<std::byte> message_buffer_;
        std::queue<std::vector<uint8_t>> outgoing_queue_;
        mutable std::mutex queue_mutex_;
        
        // Rate limiting
        std::chrono::steady_clock::time_point last_rate_reset_;
        std::atomic<uint32_t> messages_this_second_{0};
        std::atomic<uint32_t> bytes_this_second_{0};
        std::atomic<uint32_t> burst_tokens_;
        
        // Statistics
        mutable std::mutex stats_mutex_;
        ConnectionStats stats_;
        
        // Coroutine tasks
        Task<void> read_loop();
        Task<void> write_loop();
        Task<void> process_messages();
        
        // Internal helpers
        template<typename SocketType>
        Task<Result<size_t>> read_from_socket(SocketType& socket, std::span<std::byte> buffer);
        
        template<typename SocketType>
        Task<Result<size_t>> write_to_socket(SocketType& socket, std::span<const std::byte> buffer);
        
        void update_stats(size_t bytes_received, size_t bytes_sent);
        bool validate_message_header(const MessageHeader& header) const;
        
        static constexpr size_t READ_BUFFER_SIZE = 8192;
        static constexpr size_t MAX_MESSAGE_SIZE = 65535;
        static constexpr size_t MAX_QUEUE_SIZE = 100;
    };

    // Template implementations for socket operations
    template<typename SocketType>
    Task<Result<size_t>> CoroutineConnection::read_from_socket(SocketType& socket, std::span<std::byte> buffer) {
        try {
            if constexpr (std::is_same_v<SocketType, boost::asio::ip::tcp::socket>) {
                // Regular TCP socket
                CoroutineNetworkHandler handler(io_context_);
                auto result = co_await handler.async_read(socket, buffer);
                co_return result;
            } else {
                // SSL socket - would need specialized handling
                // For now, return error as placeholder
                co_return Result<size_t>::error("SSL read not implemented in template");
            }
        } catch (const std::exception& e) {
            co_return Result<size_t>::error("Read failed: " + std::string(e.what()));
        }
    }

    template<typename SocketType>
    Task<Result<size_t>> CoroutineConnection::write_to_socket(SocketType& socket, std::span<const std::byte> buffer) {
        try {
            if constexpr (std::is_same_v<SocketType, boost::asio::ip::tcp::socket>) {
                // Regular TCP socket
                CoroutineNetworkHandler handler(io_context_);
                auto result = co_await handler.async_write(socket, buffer);
                co_return result;
            } else {
                // SSL socket - would need specialized handling
                // For now, return error as placeholder
                co_return Result<size_t>::error("SSL write not implemented in template");
            }
        } catch (const std::exception& e) {
            co_return Result<size_t>::error("Write failed: " + std::string(e.what()));
        }
    }

} // namespace agar::network