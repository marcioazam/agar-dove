#pragma once

#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <chrono>
#include <thread>
#include <atomic>
#include <queue>
#include <mutex>

// Include protocol definitions
#include "../shared/protocol.hpp"

// Forward declare ASIO types to avoid including headers in header file
namespace asio {
    class io_context;
    namespace ip {
        class tcp;
        template<typename Protocol> class basic_socket;
        using tcp_socket = basic_socket<tcp>;
    }
}

namespace agar {

// Network connection states
enum class ConnectionState {
    Disconnected,
    Connecting,
    Connected,
    Disconnecting,
    Error
};

// Network error types
enum class NetworkError {
    None,
    ConnectionFailed,
    ConnectionTimeout,
    ConnectionLost,
    InvalidMessage,
    InvalidMessageSize,
    InvalidMessageType,
    SendFailed,
    ReceiveFailed,
    PacketTooLarge,
    PacketTooSmall,
    ValidationFailed,
    MalformedPacket,
    UnknownMessageType,
    EntityValidationFailed,
    BufferOverflow,
    NetworkTimeout,
    SocketError
};

// Error logging categories
enum class LogCategory {
    NETWORK,
    PROTOCOL,
    VALIDATION,
    CONNECTION,
    SECURITY
};

// Callback types for network events
using ConnectionCallback = std::function<void(bool success, const std::string& error)>;
using MessageCallback = std::function<void(const std::vector<uint8_t>& data)>;
using ErrorCallback = std::function<void(NetworkError error, const std::string& message)>;
using JoinAcceptCallback = std::function<void(const protocol::JoinAccept& joinAccept)>;
using SnapshotDeltaCallback = std::function<void(const protocol::SnapshotDelta& snapshot)>;

class NetworkManager {
public:
    NetworkManager();
    ~NetworkManager();
    
    // Core connection management
    bool Initialize();
    void Shutdown();
    
    // Connection operations
    void ConnectAsync(const std::string& host, uint16_t port, ConnectionCallback callback);
    void ConnectAndJoin(const std::string& host, uint16_t port, const std::string& playerName, 
                       ConnectionCallback connectionCallback, JoinAcceptCallback joinCallback);
    void Disconnect();
    bool IsConnected() const;
    ConnectionState GetConnectionState() const;
    
    // Message operations
    bool SendMessage(const std::vector<uint8_t>& data);
    bool SendJoinRequest(const protocol::JoinRequest& request);
    bool SendInput(const protocol::InputMessage& input);
    
    // Message processing
    void ProcessMessages();
    void ProcessReceivedMessage(const std::vector<uint8_t>& messageData);
    void SetMessageCallback(MessageCallback callback);
    void SetErrorCallback(ErrorCallback callback);
    void SetJoinAcceptCallback(JoinAcceptCallback callback);
    void SetSnapshotDeltaCallback(SnapshotDeltaCallback callback);
    
    // Connection info
    std::string GetConnectedHost() const { return m_connectedHost; }
    uint16_t GetConnectedPort() const { return m_connectedPort; }
    uint32_t GetPlayerId() const { return m_playerId; }
    
    // Connection timeout management
    void SetConnectionTimeout(std::chrono::seconds timeout) { m_connectionTimeout = timeout; }
    std::chrono::seconds GetConnectionTimeout() const { return m_connectionTimeout; }
    
    // Statistics
    uint64_t GetBytesSent() const { return m_bytesSent; }
    uint64_t GetBytesReceived() const { return m_bytesReceived; }
    uint32_t GetMessagesReceived() const { return m_messagesReceived; }
    
private:
    // Internal connection management
    void DoConnect(const std::string& host, uint16_t port);
    void OnConnectComplete(bool success, const std::string& message);
    void OnDisconnect();
    
    // Message handling
    void StartReceiveLoop();
    
    // Protocol message handlers
    void HandleJoinAccept(const std::vector<uint8_t>& data);
    void HandleSnapshotDelta(const std::vector<uint8_t>& data);
    
    // Message validation
    bool ValidateMessage(const std::vector<uint8_t>& data) const;
    bool ValidateMessageSize(size_t size, protocol::MessageType type) const;
    bool ValidateMessageType(uint8_t type) const;
    bool ValidatePacketSize(size_t size) const;
    bool ValidateEntityData(const protocol::EntityData& entity) const;
    
    // Connection monitoring
    void CheckConnectionHealth();
    void OnConnectionTimeout();
    void StartConnectionTimeoutTimer();
    void UpdateLastMessageTime();
    bool IsConnectionTimedOut() const;
    
    // Error logging
    void LogError(NetworkError error, const std::string& message, LogCategory category = LogCategory::NETWORK) const;
    void LogWarning(const std::string& message, LogCategory category = LogCategory::NETWORK) const;
    void LogInfo(const std::string& message, LogCategory category = LogCategory::NETWORK) const;
    
    // Implementation details (Pimpl idiom)
    class Impl;
    std::unique_ptr<Impl> m_pImpl;
    
    // ASIO components (removed for now)
    // std::unique_ptr<asio::io_context> m_ioContext;
    // std::unique_ptr<asio::ip::tcp_socket> m_socket;
    std::unique_ptr<std::thread> m_networkThread;
    
    // Connection state
    std::atomic<ConnectionState> m_connectionState;
    std::string m_connectedHost;
    uint16_t m_connectedPort;
    uint32_t m_playerId;
    std::string m_pendingPlayerName; // For auto-join after connection
    
    // Connection timing
    std::chrono::steady_clock::time_point m_connectionStartTime;
    std::chrono::steady_clock::time_point m_lastMessageTime;
    std::chrono::seconds m_connectionTimeout;
    
    // Message buffers
    std::vector<uint8_t> m_receiveHeaderBuffer;
    std::vector<uint8_t> m_receiveBodyBuffer;
    // Removed send queue for simplified implementation
    // std::queue<std::vector<uint8_t>> m_sendQueue;
    // std::mutex m_sendQueueMutex;
    
    // Callbacks
    ConnectionCallback m_connectionCallback;      // User's join completion callback (called from HandleJoinAccept)
    ConnectionCallback m_asyncConnectCallback;    // Internal async connect callback (called from OnConnectComplete)
    MessageCallback m_messageCallback;
    ErrorCallback m_errorCallback;
    JoinAcceptCallback m_joinAcceptCallback;
    SnapshotDeltaCallback m_snapshotDeltaCallback;
    
    // Statistics
    std::atomic<uint64_t> m_bytesSent;
    std::atomic<uint64_t> m_bytesReceived;
    std::atomic<uint32_t> m_messagesReceived;
    
    // Configuration
    static constexpr size_t MAX_MESSAGE_SIZE = 65536;
    static constexpr size_t MIN_MESSAGE_SIZE = 3;
    static constexpr size_t MESSAGE_HEADER_SIZE = 3; // ProtocolHeader: 1 byte type + 2 bytes length
    static constexpr std::chrono::seconds DEFAULT_CONNECTION_TIMEOUT{5}; // 5 seconds as per requirements
    static constexpr std::chrono::seconds MESSAGE_TIMEOUT{3}; // 3 seconds for disconnection detection
    static constexpr std::chrono::seconds HEARTBEAT_INTERVAL{1}; // 1 second heartbeat check
    
    // State management
    bool m_initialized = false;
    std::atomic<bool> m_shouldStop;
};

} // namespace agar