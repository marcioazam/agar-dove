/**
 * @file network.hpp
 * @brief TCP server and connection management using Boost.Asio
 * 
 * This file contains the TCP server implementation, connection management,
 * and message queuing system for the agar-lite server. Uses asynchronous
 * operations for scalability and proper resource management.
 */

#pragma once

#include "../src/network/protocol/protocol.hpp"
#include "../../include/agar_server/vec2.hpp"
#include <boost/asio.hpp>
#include <boost/system/error_code.hpp>
#include <memory>
#include <vector>
#include <queue>
#include <unordered_map>
#include <chrono>
#include <functional>
#include <atomic>
#include <mutex>

namespace agar {

// Forward declarations
class TcpServer;
class Connection;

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
 * @brief Network connection interface for game logic interaction
 */
class IConnection {
public:
    virtual ~IConnection() = default;
    virtual void sendMessage(const std::vector<uint8_t>& message) = 0;
    virtual bool isConnected() const = 0;
    virtual void disconnect() = 0;
    virtual uint32_t getPlayerId() const = 0;
    virtual ConnectionState getState() const = 0;
    virtual std::string getRemoteAddress() const = 0;
};

/**
 * @brief TCP connection handler with message queuing and rate limiting
 * 
 * Manages individual client connections with asynchronous I/O, message queuing,
 * rate limiting, and proper cleanup. Each connection runs independently with
 * its own message buffers and rate limiting state.
 */
class Connection : public IConnection, public std::enable_shared_from_this<Connection> {
public:
    using MessageHandler = std::function<void(std::shared_ptr<Connection>, const std::vector<uint8_t>&)>;
    using DisconnectHandler = std::function<void(std::shared_ptr<Connection>)>;
    
    /**
     * @brief Create a new connection
     * @param socket TCP socket for this connection
     * @param messageHandler Callback for received messages
     * @param disconnectHandler Callback for disconnection events
     * @param rateLimitConfig Rate limiting configuration
     */
    Connection(boost::asio::ip::tcp::socket socket,
               MessageHandler messageHandler,
               DisconnectHandler disconnectHandler,
               const RateLimitConfig& rateLimitConfig = {});
    
    ~Connection();
    
    // IConnection interface
    void sendMessage(const std::vector<uint8_t>& message) override;
    bool isConnected() const override;
    void disconnect() override;
    uint32_t getPlayerId() const override { return playerId_; }
    ConnectionState getState() const override { return state_; }
    std::string getRemoteAddress() const override;
    
    /**
     * @brief Start the connection (begin reading messages)
     */
    void start();
    
    /**
     * @brief Set the player ID for this connection
     * @param playerId Unique player identifier
     */
    void setPlayerId(uint32_t playerId) { playerId_ = playerId; }
    
    /**
     * @brief Set connection state
     * @param state New connection state
     */
    void setState(ConnectionState state) { state_ = state; }
    
    /**
     * @brief Get connection statistics
     */
    struct Stats {
        uint64_t messagesReceived = 0;
        uint64_t messagesSent = 0;
        uint64_t bytesReceived = 0;
        uint64_t bytesSent = 0;
        uint32_t queuedMessages = 0;
        std::chrono::steady_clock::time_point connectTime;
    };
    
    Stats getStats() const { return stats_; }
    
    /**
     * @brief Get the underlying socket (for server use)
     */
    boost::asio::ip::tcp::socket& getSocket() { return socket_; }

private:
    void startRead();
    void handleRead(const boost::system::error_code& error, size_t bytesTransferred);
    void processIncomingData();
    void startWrite();
    void handleWrite(const boost::system::error_code& error, size_t bytesTransferred);
    void handleError(const boost::system::error_code& error);
    bool checkRateLimit();
    void updateRateLimitCounters();
    
    boost::asio::ip::tcp::socket socket_;
    MessageHandler messageHandler_;
    DisconnectHandler disconnectHandler_;
    RateLimitConfig rateLimitConfig_;
    
    std::atomic<ConnectionState> state_;
    std::atomic<uint32_t> playerId_;
    
    // Message buffers
    std::vector<uint8_t> readBuffer_;
    std::vector<uint8_t> incomingBuffer_;
    std::queue<QueuedMessage> outgoingQueue_;
    std::vector<uint8_t> currentOutgoing_;
    
    // Rate limiting state
    std::chrono::steady_clock::time_point lastRateLimitReset_;
    uint32_t messagesThisSecond_;
    uint32_t bytesThisSecond_;
    uint32_t burstTokens_;
    
    // Statistics
    mutable std::mutex statsMutex_;
    Stats stats_;
    
    // Synchronization
    mutable std::mutex queueMutex_;
    std::atomic<bool> writing_;
    std::atomic<bool> disconnecting_;
    
    static constexpr size_t MAX_MESSAGE_SIZE = 65535;
    static constexpr size_t READ_BUFFER_SIZE = 8192;
    static constexpr size_t MAX_QUEUE_SIZE = 100;
};

/**
 * @brief TCP server with connection management and lifecycle handling
 * 
 * Manages client connections, handles new connection acceptance, and provides
 * connection lifecycle management. Uses Boost.Asio for asynchronous operations
 * and supports configurable connection limits and rate limiting.
 */
class TcpServer {
public:
    using ConnectionHandler = std::function<void(std::shared_ptr<Connection>)>;
    using MessageHandler = std::function<void(std::shared_ptr<Connection>, const std::vector<uint8_t>&)>;
    
    /**
     * @brief Server configuration
     */
    struct Config {
        uint16_t port = 7777;
        uint32_t maxConnections = 100;
        std::string bindAddress = "0.0.0.0";
        RateLimitConfig rateLimitConfig;
        bool reuseAddress = true;
    };
    
    /**
     * @brief Create TCP server
     * @param ioContext Boost.Asio IO context
     * @param config Server configuration
     */
    TcpServer(boost::asio::io_context& ioContext, const Config& config = {});
    
    ~TcpServer();
    
    /**
     * @brief Start the server (begin accepting connections)
     * @return true if server started successfully
     */
    bool start();
    
    /**
     * @brief Stop the server and disconnect all clients
     */
    void stop();
    
    /**
     * @brief Check if server is running
     */
    bool isRunning() const { return running_; }
    
    /**
     * @brief Set connection handler (called when new client connects)
     * @param handler Connection handler callback
     */
    void setConnectionHandler(ConnectionHandler handler) { connectionHandler_ = handler; }
    
    /**
     * @brief Set message handler (called when message received from any client)
     * @param handler Message handler callback
     */
    void setMessageHandler(MessageHandler handler) { messageHandler_ = handler; }
    
    /**
     * @brief Get all active connections
     */
    std::vector<std::shared_ptr<Connection>> getConnections() const;
    
    /**
     * @brief Get connection by player ID
     * @param playerId Player identifier
     * @return Connection pointer or nullptr if not found
     */
    std::shared_ptr<Connection> getConnection(uint32_t playerId) const;
    
    /**
     * @brief Disconnect a specific client
     * @param playerId Player identifier
     */
    void disconnectClient(uint32_t playerId);
    
    /**
     * @brief Broadcast message to all connected clients
     * @param message Message data to broadcast
     */
    void broadcastMessage(const std::vector<uint8_t>& message);
    
    /**
     * @brief Send message to specific client
     * @param playerId Target player ID
     * @param message Message data to send
     * @return true if message was queued successfully
     */
    bool sendToClient(uint32_t playerId, const std::vector<uint8_t>& message);
    
    /**
     * @brief Register an authenticated connection with player ID
     * @param playerId Player ID
     * @param connection Connection to register
     */
    void registerAuthenticatedConnection(uint32_t playerId, std::shared_ptr<Connection> connection);
    
    /**
     * @brief Get server statistics
     */
    struct Stats {
        uint32_t activeConnections = 0;
        uint32_t totalConnections = 0;
        uint64_t totalMessagesReceived = 0;
        uint64_t totalMessagesSent = 0;
        uint64_t totalBytesReceived = 0;
        uint64_t totalBytesSent = 0;
        std::chrono::steady_clock::time_point startTime;
    };
    
    Stats getStats() const;

private:
    void startAccept();
    void handleAccept(std::shared_ptr<Connection> newConnection, 
                     const boost::system::error_code& error);
    void handleConnectionDisconnect(std::shared_ptr<Connection> connection);
    void cleanupConnections();
    
    boost::asio::io_context& ioContext_;
    boost::asio::ip::tcp::acceptor acceptor_;
    Config config_;
    
    ConnectionHandler connectionHandler_;
    MessageHandler messageHandler_;
    
    // Connection management
    mutable std::mutex connectionsMutex_;
    std::unordered_map<uint32_t, std::shared_ptr<Connection>> connections_;
    std::vector<std::weak_ptr<Connection>> allConnections_;
    
    // Server state
    std::atomic<bool> running_;
    std::atomic<bool> stopping_;
    
    // Statistics
    mutable std::mutex statsMutex_;
    Stats stats_;
};

/**
 * @brief Network manager for high-level network operations
 * 
 * Provides a high-level interface for network operations, integrating
 * the TCP server with game logic and providing convenient methods for
 * common networking tasks.
 */
class NetworkManager {
public:
    /**
     * @brief Create network manager
     * @param ioContext Boost.Asio IO context
     * @param serverConfig Server configuration
     */
    NetworkManager(boost::asio::io_context& ioContext, 
                   const TcpServer::Config& serverConfig = {});
    
    ~NetworkManager();
    
    /**
     * @brief Start the network manager
     * @return true if started successfully
     */
    bool start();
    
    /**
     * @brief Stop the network manager
     */
    void stop();
    
    /**
     * @brief Check if network manager is running
     */
    bool isRunning() const { return server_ && server_->isRunning(); }
    
    /**
     * @brief Send join accept message to client
     * @param playerId Target player ID
     * @param worldWidth World width
     * @param worldHeight World height
     * @return true if message was sent successfully
     */
    bool sendJoinAccept(uint32_t playerId, uint16_t worldWidth, uint16_t worldHeight);
    
    /**
     * @brief Send snapshot delta to client
     * @param playerId Target player ID
     * @param delta Snapshot delta message
     * @param addedEntities Added entities
     * @param removedIds Removed entity IDs
     * @param updatedEntities Updated entities
     * @return true if message was sent successfully
     */
    bool sendSnapshotDelta(uint32_t playerId, const SnapshotDelta& delta,
                          const std::vector<EntityData>& addedEntities,
                          const std::vector<uint32_t>& removedIds,
                          const std::vector<EntityData>& updatedEntities);
    
    /**
     * @brief Broadcast snapshot delta to all clients
     * @param delta Snapshot delta message
     * @param addedEntities Added entities
     * @param removedIds Removed entity IDs
     * @param updatedEntities Updated entities
     */
    void broadcastSnapshotDelta(const SnapshotDelta& delta,
                               const std::vector<EntityData>& addedEntities,
                               const std::vector<uint32_t>& removedIds,
                               const std::vector<EntityData>& updatedEntities);
    
    /**
     * @brief Disconnect a client
     * @param playerId Player ID to disconnect
     */
    void disconnectClient(uint32_t playerId);
    
    /**
     * @brief Disconnect a client gracefully with reason
     * @param playerId Player ID to disconnect
     * @param reason Reason for disconnection (for logging)
     */
    void disconnectClientWithReason(uint32_t playerId, const std::string& reason);
    
    /**
     * @brief Get all connected player IDs
     */
    std::vector<uint32_t> getConnectedPlayers() const;
    
    /**
     * @brief Set handlers for network events
     */
    using JoinRequestHandler = std::function<void(uint32_t playerId, const std::string& playerName)>;
    using InputHandler = std::function<void(uint32_t playerId, const Input& input)>;
    using DisconnectHandler = std::function<void(uint32_t playerId)>;
    
    void setJoinRequestHandler(JoinRequestHandler handler) { joinRequestHandler_ = handler; }
    void setInputHandler(InputHandler handler) { inputHandler_ = handler; }
    void setDisconnectHandler(DisconnectHandler handler) { disconnectHandler_ = handler; }
    
    /**
     * @brief Get network statistics
     */
    TcpServer::Stats getStats() const;

private:
    void handleNewConnection(std::shared_ptr<Connection> connection);
    void handleMessage(std::shared_ptr<Connection> connection, const std::vector<uint8_t>& message);
    void handleDisconnection(std::shared_ptr<Connection> connection);
    void processJoinRequest(std::shared_ptr<Connection> connection, const JoinRequest& request);
    void processInput(std::shared_ptr<Connection> connection, const Input& input);
    
    boost::asio::io_context& ioContext_;
    std::unique_ptr<TcpServer> server_;
    
    // Event handlers
    JoinRequestHandler joinRequestHandler_;
    InputHandler inputHandler_;
    DisconnectHandler disconnectHandler_;
    
    // Player ID management
    std::atomic<uint32_t> nextPlayerId_;
    mutable std::mutex playerMutex_;
    std::unordered_map<std::shared_ptr<Connection>, uint32_t> connectionToPlayer_;
};

} // namespace agar