/**
 * @file connection_manager.hpp
 * @brief Connection management for individual client connections
 * 
 * Handles individual client connection lifecycle, message queuing,
 * rate limiting, and connection state management.
 */

#pragma once

#include "agar_server/interfaces.hpp"
#include "agar_server/result.hpp"
#include "agar_server/data_types.hpp"
#include "network/protocol/protocol.hpp"
#include <boost/asio.hpp>
#include <memory>
#include <vector>
#include <queue>
#include <chrono>
#include <functional>
#include <atomic>
#include <mutex>

namespace agar {

/**
 * @brief Connection state enumeration
 */
enum class ConnectionState {
    CONNECTING,
    CONNECTED,
    AUTHENTICATED,
    DISCONNECTING,
    DISCONNECTED
};

/**
 * @brief Rate limiting configuration
 */
struct RateLimitConfig {
    uint32_t maxMessagesPerSecond = 60;
    uint32_t maxBytesPerSecond = 8192;
    uint32_t burstAllowance = 10;
};

/**
 * @brief Message queue entry for outbound messages
 */
struct QueuedMessage {
    std::vector<uint8_t> data;
    std::chrono::steady_clock::time_point timestamp;
    
    QueuedMessage(const std::vector<uint8_t>& msgData) 
        : data(msgData), timestamp(std::chrono::steady_clock::now()) {}
};

/**
 * @brief Interface for connection management operations
 */
class IConnectionManager {
public:
    using MessageHandler = std::function<void(ClientId, const std::vector<uint8_t>&)>;
    using DisconnectHandler = std::function<void(ClientId)>;
    
    virtual ~IConnectionManager() = default;
    
    /**
     * @brief Create a new connection from socket
     * @param socket TCP socket for the connection
     * @param client_id Unique client identifier
     * @param rate_limit_config Rate limiting configuration
     * @return Result containing success or error details
     */
    virtual Result<void> create_connection(boost::asio::ip::tcp::socket socket,
                                          ClientId client_id,
                                          const RateLimitConfig& rate_limit_config) = 0;
    
    /**
     * @brief Start a connection (begin message processing)
     * @param client_id Client identifier
     * @return Result indicating success or error details
     */
    virtual Result<void> start_connection(ClientId client_id) = 0;
    
    /**
     * @brief Send message to a specific connection
     * @param client_id Target client identifier
     * @param message Message data to send
     * @return Result indicating success or error details
     */
    virtual Result<void> send_message(ClientId client_id, const std::vector<uint8_t>& message) = 0;
    
    /**
     * @brief Disconnect a specific connection
     * @param client_id Client to disconnect
     * @param reason Reason for disconnection
     * @return Result indicating success or error details
     */
    virtual Result<void> disconnect_connection(ClientId client_id, const std::string& reason = "") = 0;
    
    /**
     * @brief Check if connection is active
     * @param client_id Client identifier to check
     * @return true if connection is active
     */
    virtual bool is_connection_active(ClientId client_id) const = 0;
    
    /**
     * @brief Get connection state
     * @param client_id Client identifier
     * @return Connection state or error if not found
     */
    virtual Result<ConnectionState> get_connection_state(ClientId client_id) const = 0;
    
    /**
     * @brief Get all active connection IDs
     * @return Vector of active client identifiers
     */
    virtual std::vector<ClientId> get_active_connections() const = 0;
    
    /**
     * @brief Set message handler for all connections
     * @param handler Callback for received messages
     */
    virtual void set_message_handler(MessageHandler handler) = 0;
    
    /**
     * @brief Set disconnect handler for all connections
     * @param handler Callback for disconnection events
     */
    virtual void set_disconnect_handler(DisconnectHandler handler) = 0;
    
    /**
     * @brief Get connection statistics
     */
    struct ConnectionStats {
        uint64_t messages_received = 0;
        uint64_t messages_sent = 0;
        uint64_t bytes_received = 0;
        uint64_t bytes_sent = 0;
        uint32_t queued_messages = 0;
        std::chrono::steady_clock::time_point connect_time;
    };
    
    virtual Result<ConnectionStats> get_connection_stats(ClientId client_id) const = 0;

    /**
     * @brief Get remote address of a connection
     * @param client_id Client identifier
     * @return IP address string or error if not found
     */
    virtual Result<std::string> get_remote_address(ClientId client_id) const = 0;
};

/**
 * @brief Concrete implementation of connection management
 * 
 * Manages individual TCP connections with asynchronous I/O, message queuing,
 * rate limiting, and proper cleanup. Each connection runs independently.
 */
class ConnectionManager : public IConnectionManager {
public:
    /**
     * @brief Create connection manager
     * @param io_context Boost.Asio IO context for async operations
     */
    explicit ConnectionManager(boost::asio::io_context& io_context);
    
    ~ConnectionManager();
    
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

private:
    class Connection;
    
    boost::asio::io_context& io_context_;
    MessageHandler message_handler_;
    DisconnectHandler disconnect_handler_;
    
    mutable std::mutex connections_mutex_;
    std::unordered_map<ClientId, std::shared_ptr<Connection>> connections_;
    
    void handle_connection_message(ClientId client_id, const std::vector<uint8_t>& message);
    void handle_connection_disconnect(ClientId client_id);
    
    static constexpr size_t MAX_MESSAGE_SIZE = 65535;
    static constexpr size_t READ_BUFFER_SIZE = 8192;
    static constexpr size_t MAX_QUEUE_SIZE = 100;
};

} // namespace agar