#pragma once

#include <coroutine>
#include <memory>
#include <span>
#include <concepts>
#include <chrono>
#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>
#include "agar_server/result.hpp"
#include "agar_server/data_types.hpp"

namespace agar::network {

    // C++20 concepts for type safety in network templates
    template<typename T>
    concept NetworkMessage = requires(T t) {
        { t.serialize() } -> std::convertible_to<std::vector<uint8_t>>;
        { t.deserialize(std::span<const uint8_t>{}) } -> std::convertible_to<bool>;
        { t.size() } -> std::convertible_to<size_t>;
    };

    template<typename T>
    concept NetworkSocket = requires(T t) {
        { t.async_read_some(std::declval<boost::asio::mutable_buffer>(), std::declval<std::function<void(boost::system::error_code, size_t)>>()) };
        { t.async_write_some(std::declval<boost::asio::const_buffer>(), std::declval<std::function<void(boost::system::error_code, size_t)>>()) };
        { t.close() };
        { t.is_open() } -> std::convertible_to<bool>;
    };

    // Forward declarations
    template<typename T> class Task;
    class CoroutineNetworkHandler;

    // Coroutine task type for async operations
    template<typename T = void>
    class Task {
    public:
        struct promise_type {
            Task get_return_object() {
                return Task{std::coroutine_handle<promise_type>::from_promise(*this)};
            }
            
            std::suspend_never initial_suspend() noexcept { return {}; }
            std::suspend_never final_suspend() noexcept { return {}; }
            
            void return_void() noexcept {}
            
            void unhandled_exception() {
                exception_ = std::current_exception();
            }
            
            std::exception_ptr exception_;
        };

        using handle_type = std::coroutine_handle<promise_type>;

        Task(handle_type h) : handle_(h) {}
        
        ~Task() {
            if (handle_) {
                handle_.destroy();
            }
        }

        // Non-copyable but movable
        Task(const Task&) = delete;
        Task& operator=(const Task&) = delete;
        
        Task(Task&& other) noexcept : handle_(std::exchange(other.handle_, {})) {}
        Task& operator=(Task&& other) noexcept {
            if (this != &other) {
                if (handle_) {
                    handle_.destroy();
                }
                handle_ = std::exchange(other.handle_, {});
            }
            return *this;
        }

        bool done() const noexcept {
            return handle_ && handle_.done();
        }

        void resume() {
            if (handle_ && !handle_.done()) {
                handle_.resume();
            }
        }

        T get_result() {
            if (handle_.promise().exception_) {
                std::rethrow_exception(handle_.promise().exception_);
            }
            if constexpr (!std::is_void_v<T>) {
                return handle_.promise().result_;
            }
        }

    private:
        handle_type handle_;
    };

    // Specialization for Task<T> with return value
    template<typename T>
    requires (!std::is_void_v<T>)
    class Task<T> {
    public:
        struct promise_type {
            Task get_return_object() {
                return Task{std::coroutine_handle<promise_type>::from_promise(*this)};
            }
            
            std::suspend_never initial_suspend() noexcept { return {}; }
            std::suspend_never final_suspend() noexcept { return {}; }
            
            void return_value(T value) noexcept {
                result_ = std::move(value);
            }
            
            void unhandled_exception() {
                exception_ = std::current_exception();
            }
            
            T result_;
            std::exception_ptr exception_;
        };

        using handle_type = std::coroutine_handle<promise_type>;

        Task(handle_type h) : handle_(h) {}
        
        ~Task() {
            if (handle_) {
                handle_.destroy();
            }
        }

        // Non-copyable but movable
        Task(const Task&) = delete;
        Task& operator=(const Task&) = delete;
        
        Task(Task&& other) noexcept : handle_(std::exchange(other.handle_, {})) {}
        Task& operator=(Task&& other) noexcept {
            if (this != &other) {
                if (handle_) {
                    handle_.destroy();
                }
                handle_ = std::exchange(other.handle_, {});
            }
            return *this;
        }

        bool done() const noexcept {
            return handle_ && handle_.done();
        }

        void resume() {
            if (handle_ && !handle_.done()) {
                handle_.resume();
            }
        }

        T get_result() {
            if (handle_.promise().exception_) {
                std::rethrow_exception(handle_.promise().exception_);
            }
            return std::move(handle_.promise().result_);
        }

    private:
        handle_type handle_;
    };

    // Awaitable for accepting connections
    class AwaitableAccept {
    public:
        AwaitableAccept(boost::asio::ip::tcp::acceptor& acceptor) 
            : acceptor_(acceptor), socket_(acceptor.get_executor()) {}

        bool await_ready() const noexcept { return false; }
        
        void await_suspend(std::coroutine_handle<> handle) {
            acceptor_.async_accept(socket_, 
                [this, handle](const boost::system::error_code& ec) mutable {
                    error_code_ = ec;
                    handle.resume();
                });
        }
        
        Result<boost::asio::ip::tcp::socket> await_resume() {
            if (error_code_) {
                return Result<boost::asio::ip::tcp::socket>::error(
                    "Accept failed: " + error_code_.message());
            }
            return Result<boost::asio::ip::tcp::socket>::ok(std::move(socket_));
        }

    private:
        boost::asio::ip::tcp::acceptor& acceptor_;
        boost::asio::ip::tcp::socket socket_;
        boost::system::error_code error_code_;
    };

    // Awaitable for reading data
    template<NetworkSocket SocketType>
    class AwaitableRead {
    public:
        AwaitableRead(SocketType& socket, std::span<std::byte> buffer) 
            : socket_(socket), buffer_(buffer) {}

        bool await_ready() const noexcept { return false; }
        
        void await_suspend(std::coroutine_handle<> handle) {
            socket_.async_read_some(
                boost::asio::buffer(buffer_.data(), buffer_.size()),
                [this, handle](const boost::system::error_code& ec, size_t bytes_transferred) mutable {
                    error_code_ = ec;
                    bytes_transferred_ = bytes_transferred;
                    handle.resume();
                });
        }
        
        Result<size_t> await_resume() {
            if (error_code_) {
                return Result<size_t>::error("Read failed: " + error_code_.message());
            }
            return Result<size_t>::ok(bytes_transferred_);
        }

    private:
        SocketType& socket_;
        std::span<std::byte> buffer_;
        boost::system::error_code error_code_;
        size_t bytes_transferred_ = 0;
    };

    // Awaitable for writing data
    template<NetworkSocket SocketType>
    class AwaitableWrite {
    public:
        AwaitableWrite(SocketType& socket, std::span<const std::byte> buffer) 
            : socket_(socket), buffer_(buffer) {}

        bool await_ready() const noexcept { return false; }
        
        void await_suspend(std::coroutine_handle<> handle) {
            boost::asio::async_write(socket_,
                boost::asio::buffer(buffer_.data(), buffer_.size()),
                [this, handle](const boost::system::error_code& ec, size_t bytes_transferred) mutable {
                    error_code_ = ec;
                    bytes_transferred_ = bytes_transferred;
                    handle.resume();
                });
        }
        
        Result<size_t> await_resume() {
            if (error_code_) {
                return Result<size_t>::error("Write failed: " + error_code_.message());
            }
            return Result<size_t>::ok(bytes_transferred_);
        }

    private:
        SocketType& socket_;
        std::span<const std::byte> buffer_;
        boost::system::error_code error_code_;
        size_t bytes_transferred_ = 0;
    };

    // Awaitable for TLS handshake
    class AwaitableTlsHandshake {
    public:
        using SslSocket = boost::asio::ssl::stream<boost::asio::ip::tcp::socket>;
        
        AwaitableTlsHandshake(SslSocket& ssl_socket) 
            : ssl_socket_(ssl_socket) {}

        bool await_ready() const noexcept { return false; }
        
        void await_suspend(std::coroutine_handle<> handle) {
            ssl_socket_.async_handshake(boost::asio::ssl::stream_base::server,
                [this, handle](const boost::system::error_code& ec) mutable {
                    error_code_ = ec;
                    handle.resume();
                });
        }
        
        Result<void> await_resume() {
            if (error_code_) {
                return Result<void>::error("TLS handshake failed: " + error_code_.message());
            }
            return Result<void>::ok();
        }

    private:
        SslSocket& ssl_socket_;
        boost::system::error_code error_code_;
    };

    // Awaitable for timer operations
    class AwaitableTimer {
    public:
        AwaitableTimer(boost::asio::steady_timer& timer, std::chrono::milliseconds duration)
            : timer_(timer) {
            timer_.expires_after(duration);
        }

        bool await_ready() const noexcept { return false; }
        
        void await_suspend(std::coroutine_handle<> handle) {
            timer_.async_wait([this, handle](const boost::system::error_code& ec) mutable {
                error_code_ = ec;
                handle.resume();
            });
        }
        
        Result<void> await_resume() {
            if (error_code_ && error_code_ != boost::asio::error::operation_aborted) {
                return Result<void>::error("Timer failed: " + error_code_.message());
            }
            return Result<void>::ok();
        }

    private:
        boost::asio::steady_timer& timer_;
        boost::system::error_code error_code_;
    };

    // Connection statistics for coroutine-based connections
    struct CoroutineConnectionStats {
        std::atomic<uint64_t> messages_received{0};
        std::atomic<uint64_t> messages_sent{0};
        std::atomic<uint64_t> bytes_received{0};
        std::atomic<uint64_t> bytes_sent{0};
        std::chrono::steady_clock::time_point connect_time;
        std::chrono::steady_clock::time_point last_activity;
        std::atomic<bool> is_active{true};
    };

    // Main coroutine network handler class
    class CoroutineNetworkHandler {
    public:
        explicit CoroutineNetworkHandler(boost::asio::io_context& io_context);
        ~CoroutineNetworkHandler();

        // Non-copyable but movable
        CoroutineNetworkHandler(const CoroutineNetworkHandler&) = delete;
        CoroutineNetworkHandler& operator=(const CoroutineNetworkHandler&) = delete;
        CoroutineNetworkHandler(CoroutineNetworkHandler&&) noexcept = default;
        CoroutineNetworkHandler& operator=(CoroutineNetworkHandler&&) noexcept = default;

        // Coroutine-based network operations
        AwaitableAccept async_accept();
        
        template<NetworkSocket SocketType>
        AwaitableRead<SocketType> async_read(SocketType& socket, std::span<std::byte> buffer);
        
        template<NetworkSocket SocketType>
        AwaitableWrite<SocketType> async_write(SocketType& socket, std::span<const std::byte> buffer);
        
        AwaitableTlsHandshake async_tls_handshake(boost::asio::ssl::stream<boost::asio::ip::tcp::socket>& ssl_socket);
        
        AwaitableTimer async_wait(std::chrono::milliseconds duration);

        // High-level coroutine operations
        Task<void> handle_connection(boost::asio::ip::tcp::socket socket, ClientId client_id);
        Task<void> handle_tls_connection(boost::asio::ssl::stream<boost::asio::ip::tcp::socket> ssl_socket, ClientId client_id);
        Task<Result<std::vector<uint8_t>>> process_game_message(std::span<const std::byte> data);
        Task<void> connection_keepalive(ClientId client_id, std::chrono::seconds interval);

        // Configuration and management
        void set_message_handler(std::function<void(ClientId, const std::vector<uint8_t>&)> handler);
        void set_disconnect_handler(std::function<void(ClientId)> handler);
        void set_max_message_size(size_t max_size) { max_message_size_ = max_size; }
        void set_connection_timeout(std::chrono::seconds timeout) { connection_timeout_ = timeout; }

        // Statistics and monitoring
        CoroutineConnectionStats get_connection_stats(ClientId client_id) const;
        size_t get_active_connection_count() const;
        std::vector<ClientId> get_active_connections() const;

        // Lifecycle management
        Result<void> start(uint16_t port, const std::string& bind_address = "0.0.0.0");
        void stop();
        bool is_running() const { return running_; }

    private:
        boost::asio::io_context& io_context_;
        std::unique_ptr<boost::asio::ip::tcp::acceptor> acceptor_;
        std::unique_ptr<boost::asio::steady_timer> timer_;
        
        // Connection management
        mutable std::mutex connections_mutex_;
        std::unordered_map<ClientId, std::shared_ptr<CoroutineConnectionStats>> connections_;
        
        // Event handlers
        std::function<void(ClientId, const std::vector<uint8_t>&)> message_handler_;
        std::function<void(ClientId)> disconnect_handler_;
        
        // Configuration
        size_t max_message_size_ = 65535;
        std::chrono::seconds connection_timeout_{30};
        std::atomic<bool> running_{false};
        
        // Internal helpers
        Task<void> accept_loop();
        Task<void> read_message_loop(boost::asio::ip::tcp::socket& socket, ClientId client_id);
        Task<void> cleanup_connection(ClientId client_id);
        void register_connection(ClientId client_id);
        void unregister_connection(ClientId client_id);
        
        static constexpr size_t READ_BUFFER_SIZE = 8192;
    };

    // Template method implementations
    template<NetworkSocket SocketType>
    AwaitableRead<SocketType> CoroutineNetworkHandler::async_read(SocketType& socket, std::span<std::byte> buffer) {
        return AwaitableRead<SocketType>(socket, buffer);
    }

    template<NetworkSocket SocketType>
    AwaitableWrite<SocketType> CoroutineNetworkHandler::async_write(SocketType& socket, std::span<const std::byte> buffer) {
        return AwaitableWrite<SocketType>(socket, buffer);
    }

} // namespace agar::network