#pragma once

#include <concepts>
#include <type_traits>
#include <span>
#include <vector>
#include <chrono>
#include <boost/asio.hpp>
#include "agar_server/data_types.hpp"

namespace agar::network::concepts {

    // Core network concepts for type safety

    /**
     * @brief Concept for network message types
     * 
     * Ensures that message types can be serialized, deserialized, and have size information.
     */
    template<typename T>
    concept NetworkMessage = requires(T t, std::span<const uint8_t> data) {
        // Must be able to serialize to bytes
        { t.serialize() } -> std::convertible_to<std::vector<uint8_t>>;
        
        // Must be able to deserialize from bytes
        { t.deserialize(data) } -> std::convertible_to<bool>;
        
        // Must provide size information
        { t.size() } -> std::convertible_to<size_t>;
        
        // Must be copyable and movable
        requires std::copyable<T>;
        requires std::movable<T>;
    };

    /**
     * @brief Concept for socket-like types
     * 
     * Ensures that socket types support async read/write operations.
     */
    template<typename T>
    concept NetworkSocket = requires(T t, boost::asio::mutable_buffer read_buf, boost::asio::const_buffer write_buf) {
        // Must support async read operations
        { t.async_read_some(read_buf, std::declval<std::function<void(boost::system::error_code, size_t)>>()) };
        
        // Must support async write operations  
        { t.async_write_some(write_buf, std::declval<std::function<void(boost::system::error_code, size_t)>>()) };
        
        // Must be closeable
        { t.close() };
        
        // Must be queryable for open state
        { t.is_open() } -> std::convertible_to<bool>;
    };

    /**
     * @brief Concept for SSL/TLS socket types
     * 
     * Extends NetworkSocket with TLS-specific operations.
     */
    template<typename T>
    concept TlsSocket = NetworkSocket<T> && requires(T t) {
        // Must support handshake operations
        { t.async_handshake(std::declval<typename T::handshake_type>(), 
                           std::declval<std::function<void(boost::system::error_code)>>()) };
        
        // Must provide access to underlying socket
        { t.lowest_layer() } -> NetworkSocket;
    };

    /**
     * @brief Concept for connection types
     * 
     * Ensures that connection types provide essential connection management operations.
     */
    template<typename T>
    concept Connection = requires(T t, std::vector<uint8_t> message) {
        // Must have a client ID
        { t.get_client_id() } -> std::convertible_to<ClientId>;
        
        // Must be queryable for active state
        { t.is_active() } -> std::convertible_to<bool>;
        
        // Must support message sending (returns awaitable)
        { t.send_message(message) };
        
        // Must support disconnection (returns awaitable)
        { t.disconnect() };
        
        // Must provide statistics
        { t.get_stats() };
    };

    /**
     * @brief Concept for coroutine task types
     * 
     * Ensures that task types support coroutine operations.
     */
    template<typename T>
    concept CoroutineTask = requires(T t) {
        // Must be awaitable
        requires requires { co_await t; };
        
        // Must have done() method
        { t.done() } -> std::convertible_to<bool>;
        
        // Must be movable but not copyable
        requires std::movable<T>;
        requires !std::copyable<T>;
    };

    /**
     * @brief Concept for awaitable types
     * 
     * Ensures that types can be used in co_await expressions.
     */
    template<typename T>
    concept Awaitable = requires(T t, std::coroutine_handle<> h) {
        // Must implement awaiter interface
        { t.await_ready() } -> std::convertible_to<bool>;
        { t.await_suspend(h) };
        { t.await_resume() };
    };

    /**
     * @brief Concept for network handlers
     * 
     * Ensures that handler types can process network events.
     */
    template<typename T>
    concept NetworkHandler = requires(T t, ClientId client_id, std::vector<uint8_t> message) {
        // Must handle messages
        { t.handle_message(client_id, message) };
        
        // Must handle connections
        { t.handle_connection(client_id) };
        
        // Must handle disconnections
        { t.handle_disconnect(client_id) };
    };

    /**
     * @brief Concept for rate limiters
     * 
     * Ensures that rate limiter types can control message flow.
     */
    template<typename T>
    concept RateLimiter = requires(T t, ClientId client_id, size_t message_size) {
        // Must check if operation is allowed
        { t.is_allowed(client_id, message_size) } -> std::convertible_to<bool>;
        
        // Must record operations
        { t.record_operation(client_id, message_size) };
        
        // Must support reset
        { t.reset(client_id) };
    };

    /**
     * @brief Concept for serializable game objects
     * 
     * Ensures that game objects can be serialized for network transmission.
     */
    template<typename T>
    concept SerializableGameObject = requires(T t) {
        // Must have an ID
        { t.getId() } -> std::convertible_to<uint64_t>;
        
        // Must be serializable
        { t.serialize() } -> std::convertible_to<std::vector<uint8_t>>;
        
        // Must be deserializable
        { T::deserialize(std::declval<std::span<const uint8_t>>()) } -> std::convertible_to<T>;
        
        // Must provide size
        { t.getSerializedSize() } -> std::convertible_to<size_t>;
        
        // Must be copyable for transmission
        requires std::copyable<T>;
    };

    /**
     * @brief Concept for network protocols
     * 
     * Ensures that protocol types can encode/decode messages.
     */
    template<typename T>
    concept NetworkProtocol = requires(T t, std::span<const uint8_t> data) {
        // Must encode messages
        { t.encode_message(std::declval<NetworkMessage auto>()) } -> std::convertible_to<std::vector<uint8_t>>;
        
        // Must decode messages
        { t.decode_message(data) };
        
        // Must validate messages
        { t.validate_message(data) } -> std::convertible_to<bool>;
        
        // Must provide protocol version
        { t.get_version() } -> std::convertible_to<uint32_t>;
    };

    /**
     * @brief Concept for connection managers
     * 
     * Ensures that connection manager types can manage multiple connections.
     */
    template<typename T>
    concept ConnectionManager = requires(T t, ClientId client_id) {
        // Must create connections
        { t.create_connection(std::declval<NetworkSocket auto>(), client_id) };
        
        // Must start connections
        { t.start_connection(client_id) };
        
        // Must send messages
        { t.send_message(client_id, std::declval<std::vector<uint8_t>>()) };
        
        // Must disconnect connections
        { t.disconnect_connection(client_id) };
        
        // Must query connection state
        { t.is_connection_active(client_id) } -> std::convertible_to<bool>;
        
        // Must provide active connections list
        { t.get_active_connections() } -> std::convertible_to<std::vector<ClientId>>;
    };

    /**
     * @brief Concept for network statistics
     * 
     * Ensures that statistics types provide network metrics.
     */
    template<typename T>
    concept NetworkStatistics = requires(T t) {
        // Must provide connection count
        { t.get_connection_count() } -> std::convertible_to<size_t>;
        
        // Must provide message counts
        { t.get_messages_sent() } -> std::convertible_to<uint64_t>;
        { t.get_messages_received() } -> std::convertible_to<uint64_t>;
        
        // Must provide byte counts
        { t.get_bytes_sent() } -> std::convertible_to<uint64_t>;
        { t.get_bytes_received() } -> std::convertible_to<uint64_t>;
        
        // Must provide timing information
        { t.get_uptime() } -> std::convertible_to<std::chrono::milliseconds>;
    };

    /**
     * @brief Concept for memory allocators used in networking
     * 
     * Ensures that allocator types can manage network-related memory.
     */
    template<typename T, typename ValueType>
    concept NetworkAllocator = requires(T t, size_t n) {
        // Must provide standard allocator interface
        typename T::value_type;
        requires std::same_as<typename T::value_type, ValueType>;
        
        // Must allocate and deallocate
        { t.allocate(n) } -> std::convertible_to<ValueType*>;
        { t.deallocate(std::declval<ValueType*>(), n) };
        
        // Must provide construction/destruction
        { t.construct(std::declval<ValueType*>(), std::declval<ValueType>()) };
        { t.destroy(std::declval<ValueType*>()) };
    };

    /**
     * @brief Concept for thread-safe types
     * 
     * Ensures that types are safe for concurrent access.
     */
    template<typename T>
    concept ThreadSafe = requires {
        // Must be documented as thread-safe (compile-time check)
        requires T::is_thread_safe;
    } || requires(T t) {
        // Or must provide explicit locking mechanism
        { t.lock() };
        { t.unlock() };
    };

    /**
     * @brief Concept for error handling types
     * 
     * Ensures that types provide proper error information.
     */
    template<typename T>
    concept ErrorType = requires(T t) {
        // Must provide error code
        { t.code() } -> std::convertible_to<int>;
        
        // Must provide error message
        { t.message() } -> std::convertible_to<std::string>;
        
        // Must be comparable
        { t == t } -> std::convertible_to<bool>;
        { t != t } -> std::convertible_to<bool>;
    };

    // Composite concepts for complex requirements

    /**
     * @brief Concept for complete network server types
     * 
     * Combines multiple concepts for full server functionality.
     */
    template<typename T>
    concept NetworkServer = ConnectionManager<T> && NetworkStatistics<T> && requires(T t) {
        // Must start and stop
        { t.start() };
        { t.stop() };
        { t.is_running() } -> std::convertible_to<bool>;
        
        // Must handle configuration
        { t.configure(std::declval<typename T::config_type>()) };
    };

    /**
     * @brief Concept for coroutine-based network operations
     * 
     * Ensures types support async coroutine operations.
     */
    template<typename T>
    concept CoroutineNetworkOps = requires(T t) {
        // Must provide awaitable operations
        { t.async_accept() } -> Awaitable;
        { t.async_read(std::declval<NetworkSocket auto>(), std::declval<std::span<std::byte>>()) } -> Awaitable;
        { t.async_write(std::declval<NetworkSocket auto>(), std::declval<std::span<const std::byte>>()) } -> Awaitable;
    };

} // namespace agar::network::concepts