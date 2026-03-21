#include "net.hpp"

// Include platform-specific networking headers
#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    #undef SendMessage  // Undefine Windows macro that conflicts with our method
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <unistd.h>
    #include <errno.h>
#endif

#include <iostream>
#include <cstring>
#include <iomanip>
#include <sstream>

namespace agar {

// Platform-specific socket type
#ifdef _WIN32
    using SocketType = SOCKET;
    const SocketType INVALID_SOCKET_VALUE = INVALID_SOCKET;
#else
    using SocketType = int;
    const SocketType INVALID_SOCKET_VALUE = -1;
#endif

class NetworkManager::Impl {
public:
    SocketType socket = INVALID_SOCKET_VALUE;
    bool wsaInitialized = false;
    
    bool InitializeWinsock() {
#ifdef _WIN32
        if (wsaInitialized) return true;
        
        WSADATA wsaData;
        int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
        if (result != 0) {
            return false;
        }
        wsaInitialized = true;
#endif
        return true;
    }
    
    void CleanupWinsock() {
#ifdef _WIN32
        if (wsaInitialized) {
            WSACleanup();
            wsaInitialized = false;
        }
#endif
    }
    
    void CloseSocket() {
        if (socket != INVALID_SOCKET_VALUE) {
#ifdef _WIN32
            closesocket(socket);
#else
            close(socket);
#endif
            socket = INVALID_SOCKET_VALUE;
        }
    }
};

NetworkManager::NetworkManager() 
    : m_connectionState(ConnectionState::Disconnected)
    , m_connectedPort(0)
    , m_playerId(0)
    , m_connectionTimeout(DEFAULT_CONNECTION_TIMEOUT)
    , m_bytesSent(0)
    , m_bytesReceived(0)
    , m_messagesReceived(0)
    , m_shouldStop(false)
    , m_initialized(false)
    , m_pImpl(std::make_unique<Impl>()) {
    
    m_receiveHeaderBuffer.resize(MESSAGE_HEADER_SIZE);
    m_lastMessageTime = std::chrono::steady_clock::now();
    
    LogInfo("NetworkManager initialized", LogCategory::NETWORK);
}

NetworkManager::~NetworkManager() {
    Shutdown();
}

bool NetworkManager::Initialize() {
    if (m_initialized) {
        return true;
    }
    
    if (!m_pImpl->InitializeWinsock()) {
        if (m_errorCallback) {
            m_errorCallback(NetworkError::ConnectionFailed, "Failed to initialize Winsock");
        }
        return false;
    }
    
    m_initialized = true;
    return true;
}

void NetworkManager::Shutdown() {
    if (!m_initialized) {
        return;
    }
    
    // Stop network operations
    m_shouldStop = true;
    
    // Disconnect if connected
    if (IsConnected()) {
        Disconnect();
    }
    
    // Wait for network thread to finish
    if (m_networkThread && m_networkThread->joinable()) {
        m_networkThread->join();
    }
    
    // Cleanup
    m_pImpl->CleanupWinsock();
    m_networkThread.reset();
    
    m_initialized = false;
}

void NetworkManager::ConnectAndJoin(const std::string& host, uint16_t port, const std::string& playerName,
                                   ConnectionCallback connectionCallback, JoinAcceptCallback joinCallback) {
    if (!m_initialized) {
        if (connectionCallback) {
            connectionCallback(false, "NetworkManager not initialized");
        }
        return;
    }

    if (m_connectionState != ConnectionState::Disconnected) {
        if (connectionCallback) {
            connectionCallback(false, "Already connected or connecting");
        }
        return;
    }

    // Store callbacks and player name for auto-join
    // NOTE: m_connectionCallback will be called ONLY from HandleJoinAccept, not from ConnectAsync callback
    m_connectionCallback = connectionCallback;
    m_joinAcceptCallback = joinCallback;
    m_pendingPlayerName = playerName;

    // Connect first - use a local callback that sends JoinRequest but does NOT call m_connectionCallback
    // m_connectionCallback will be called later in HandleJoinAccept when JoinAccept is received
    ConnectionCallback userCallback = connectionCallback; // Capture for error handling
    ConnectAsync(host, port, [this, userCallback](bool success, const std::string& error) {
        if (success) {
            // Send join request automatically after connection
            protocol::JoinRequest joinRequest(m_pendingPlayerName);
            if (!SendJoinRequest(joinRequest)) {
                if (userCallback) {
                    userCallback(false, "Failed to send join request");
                }
                // Clear m_connectionCallback since we already reported failure
                m_connectionCallback = nullptr;
            }
            // Success callback will be called later in HandleJoinAccept when JoinAccept is received
        } else {
            if (userCallback) {
                userCallback(false, error);
            }
            // Clear m_connectionCallback since we already reported failure
            m_connectionCallback = nullptr;
        }
    });
}

void NetworkManager::ConnectAsync(const std::string& host, uint16_t port, ConnectionCallback callback) {
    if (!m_initialized) {
        if (callback) {
            callback(false, "NetworkManager not initialized");
        }
        return;
    }

    if (m_connectionState != ConnectionState::Disconnected) {
        if (callback) {
            callback(false, "Already connected or connecting");
        }
        return;
    }

    // Store in async callback (NOT m_connectionCallback which is for user's join callback)
    m_asyncConnectCallback = callback;
    m_connectedHost = host;
    m_connectedPort = port;
    m_connectionState = ConnectionState::Connecting;
    m_connectionStartTime = std::chrono::steady_clock::now();
    
    // Start connection in separate thread
    m_shouldStop = false;
    m_networkThread = std::make_unique<std::thread>(&NetworkManager::DoConnect, this, host, port);
}

void NetworkManager::Disconnect() {
    if (m_connectionState == ConnectionState::Disconnected) {
        return;
    }
    
    m_connectionState = ConnectionState::Disconnecting;
    m_pImpl->CloseSocket();
    OnDisconnect();
}

bool NetworkManager::IsConnected() const {
    return m_connectionState == ConnectionState::Connected;
}

ConnectionState NetworkManager::GetConnectionState() const {
    return m_connectionState;
}

bool NetworkManager::SendMessage(const std::vector<uint8_t>& data) {
    if (!IsConnected()) {
        LogError(NetworkError::ConnectionLost, "Cannot send message: not connected", LogCategory::NETWORK);
        return false;
    }
    
    if (!ValidatePacketSize(data.size())) {
        LogError(NetworkError::InvalidMessageSize, 
                "Message size validation failed: " + std::to_string(data.size()) + " bytes", 
                LogCategory::VALIDATION);
        if (m_errorCallback) {
            m_errorCallback(NetworkError::InvalidMessageSize, "Invalid message size");
        }
        return false;
    }
    
    if (!ValidateMessage(data)) {
        LogError(NetworkError::InvalidMessage, "Message validation failed", LogCategory::VALIDATION);
        if (m_errorCallback) {
            m_errorCallback(NetworkError::InvalidMessage, "Invalid message format");
        }
        return false;
    }
    
    try {
        // Send message directly without additional length prefix
        // The protocol header already contains the length field
        int result = send(m_pImpl->socket, reinterpret_cast<const char*>(data.data()),
                         static_cast<int>(data.size()), 0);
        
        if (result == SOCKET_ERROR) {
            LogError(NetworkError::SendFailed, 
                    "Socket send failed with error code: " + std::to_string(errno), 
                    LogCategory::NETWORK);
            if (m_errorCallback) {
                m_errorCallback(NetworkError::SendFailed, "Failed to send message");
            }
            return false;
        }
        
        m_bytesSent += result;
        LogInfo("Message sent successfully: " + std::to_string(result) + " bytes", LogCategory::NETWORK);
        return true;
        
    } catch (const std::exception& e) {
        LogError(NetworkError::SendFailed, 
                "Exception during message send: " + std::string(e.what()), 
                LogCategory::NETWORK);
        if (m_errorCallback) {
            m_errorCallback(NetworkError::SendFailed, 
                          "Failed to send message: " + std::string(e.what()));
        }
        return false;
    }
}

bool NetworkManager::SendJoinRequest(const protocol::JoinRequest& request) {
    // Manual serialization with correct sizes (35 bytes total)
    // Header: 1 byte type + 2 bytes length (network byte order)
    // Body: 32 bytes playerName
    constexpr size_t PACKET_SIZE = 35;
    std::vector<uint8_t> data(PACKET_SIZE);
    size_t offset = 0;

    // Type (1 byte)
    data[offset++] = static_cast<uint8_t>(request.header.type);

    // Length in network byte order (2 bytes)
    uint16_t netLength = protocol::hostToNetwork16(static_cast<uint16_t>(PACKET_SIZE));
    std::memcpy(data.data() + offset, &netLength, sizeof(uint16_t));
    offset += sizeof(uint16_t);

    // Player name (32 bytes)
    std::memcpy(data.data() + offset, request.playerName, 32);

    return SendMessage(data);
}

bool NetworkManager::SendInput(const protocol::InputMessage& input) {
    // Manual serialization with correct sizes (15 bytes total)
    // Header: 1 byte type + 2 bytes length (network byte order)
    // Body: 4 bytes seq + 4 bytes dirX + 4 bytes dirY
    constexpr size_t PACKET_SIZE = 15;
    std::vector<uint8_t> data(PACKET_SIZE);
    size_t offset = 0;

    // Helper to convert float to network byte order
    auto floatToNetwork = [](float value) -> float {
        uint32_t intVal;
        std::memcpy(&intVal, &value, sizeof(uint32_t));
        // Swap bytes
        intVal = ((intVal & 0xFF) << 24) | (((intVal >> 8) & 0xFF) << 16) |
                 (((intVal >> 16) & 0xFF) << 8) | ((intVal >> 24) & 0xFF);
        float result;
        std::memcpy(&result, &intVal, sizeof(float));
        return result;
    };

    // Helper to convert uint32 to network byte order
    auto uint32ToNetwork = [](uint32_t value) -> uint32_t {
        return ((value & 0xFF) << 24) | (((value >> 8) & 0xFF) << 16) |
               (((value >> 16) & 0xFF) << 8) | ((value >> 24) & 0xFF);
    };

    // Type (1 byte)
    data[offset++] = static_cast<uint8_t>(input.header.type);

    // Length in network byte order (2 bytes)
    uint16_t netLength = protocol::hostToNetwork16(static_cast<uint16_t>(PACKET_SIZE));
    std::memcpy(data.data() + offset, &netLength, sizeof(uint16_t));
    offset += sizeof(uint16_t);

    // Sequence number in network byte order (4 bytes)
    uint32_t netSeq = uint32ToNetwork(input.sequenceNumber);
    std::memcpy(data.data() + offset, &netSeq, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    // Direction in network byte order (8 bytes)
    float netDirX = floatToNetwork(input.directionX);
    float netDirY = floatToNetwork(input.directionY);
    std::memcpy(data.data() + offset, &netDirX, sizeof(float));
    offset += sizeof(float);
    std::memcpy(data.data() + offset, &netDirY, sizeof(float));

    return SendMessage(data);
}

void NetworkManager::ProcessMessages() {
    // Process any pending messages
    // In a real implementation, this would process received messages from a queue
}

void NetworkManager::SetMessageCallback(MessageCallback callback) {
    m_messageCallback = callback;
}

void NetworkManager::SetErrorCallback(ErrorCallback callback) {
    m_errorCallback = callback;
}

void NetworkManager::SetJoinAcceptCallback(JoinAcceptCallback callback) {
    m_joinAcceptCallback = callback;
}

void NetworkManager::SetSnapshotDeltaCallback(SnapshotDeltaCallback callback) {
    m_snapshotDeltaCallback = callback;
}

void NetworkManager::DoConnect(const std::string& host, uint16_t port) {
    try {
        LogInfo("Attempting connection to " + host + ":" + std::to_string(port), LogCategory::CONNECTION);
        
        // Create socket
        m_pImpl->socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (m_pImpl->socket == INVALID_SOCKET_VALUE) {
            std::string errorMsg = "Failed to create socket";
#ifdef _WIN32
            errorMsg += " (WSA Error: " + std::to_string(WSAGetLastError()) + ")";
#else
            errorMsg += " (Error: " + std::string(strerror(errno)) + ")";
#endif
            LogError(NetworkError::SocketError, errorMsg, LogCategory::CONNECTION);
            OnConnectComplete(false, errorMsg);
            return;
        }
        
        // Set socket timeout for connection
        struct timeval timeout;
        timeout.tv_sec = static_cast<long>(m_connectionTimeout.count());
        timeout.tv_usec = 0;
        
#ifdef _WIN32
        DWORD timeoutMs = static_cast<DWORD>(m_connectionTimeout.count() * 1000);
        setsockopt(m_pImpl->socket, SOL_SOCKET, SO_RCVTIMEO, 
                  reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
        setsockopt(m_pImpl->socket, SOL_SOCKET, SO_SNDTIMEO, 
                  reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
#else
        setsockopt(m_pImpl->socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        setsockopt(m_pImpl->socket, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
#endif
        
        // Resolve hostname
        struct addrinfo hints = {};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        
        struct addrinfo* result = nullptr;
        int status = getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &result);
        if (status != 0) {
            std::string errorMsg = "Failed to resolve hostname: " + host;
#ifdef _WIN32
            errorMsg += " (GAI Error: " + std::to_string(status) + ")";
#else
            errorMsg += " (" + std::string(gai_strerror(status)) + ")";
#endif
            LogError(NetworkError::ConnectionFailed, errorMsg, LogCategory::CONNECTION);
            OnConnectComplete(false, errorMsg);
            return;
        }
        
        // Check connection timeout before attempting connect
        auto elapsed = std::chrono::steady_clock::now() - m_connectionStartTime;
        if (elapsed >= m_connectionTimeout) {
            freeaddrinfo(result);
            LogError(NetworkError::ConnectionTimeout, "Connection timeout before connect attempt", LogCategory::CONNECTION);
            OnConnectComplete(false, "Connection timeout");
            return;
        }
        
        // Connect to server
        int connectResult = connect(m_pImpl->socket, result->ai_addr, static_cast<int>(result->ai_addrlen));
        freeaddrinfo(result);
        
        if (connectResult == SOCKET_ERROR) {
            std::string errorMsg = "Failed to connect to server";
#ifdef _WIN32
            int wsaError = WSAGetLastError();
            errorMsg += " (WSA Error: " + std::to_string(wsaError) + ")";
            if (wsaError == WSAECONNREFUSED) {
                errorMsg += " - Connection refused";
            } else if (wsaError == WSAEHOSTUNREACH) {
                errorMsg += " - Host unreachable";
            } else if (wsaError == WSAETIMEDOUT) {
                errorMsg += " - Connection timeout";
            }
#else
            errorMsg += " (" + std::string(strerror(errno)) + ")";
            if (errno == ECONNREFUSED) {
                errorMsg += " - Connection refused";
            } else if (errno == EHOSTUNREACH) {
                errorMsg += " - Host unreachable";
            } else if (errno == ETIMEDOUT) {
                errorMsg += " - Connection timeout";
            }
#endif
            LogError(NetworkError::ConnectionFailed, errorMsg, LogCategory::CONNECTION);
            OnConnectComplete(false, errorMsg);
            return;
        }
        
        LogInfo("Successfully connected to " + host + ":" + std::to_string(port), LogCategory::CONNECTION);
        OnConnectComplete(true, "Connected successfully");
        
        // Start receiving messages and connection monitoring
        StartReceiveLoop();
        
    } catch (const std::exception& e) {
        LogError(NetworkError::ConnectionFailed, 
                "Exception during connection: " + std::string(e.what()), 
                LogCategory::CONNECTION);
        OnConnectComplete(false, "Connection error: " + std::string(e.what()));
    }
}

void NetworkManager::OnConnectComplete(bool success, const std::string& message) {
    if (success) {
        m_connectionState = ConnectionState::Connected;
    } else {
        m_connectionState = ConnectionState::Error;
        m_pImpl->CloseSocket();
    }

    // Call the async connect callback (NOT m_connectionCallback which is for user's join callback)
    if (m_asyncConnectCallback) {
        m_asyncConnectCallback(success, message);
        m_asyncConnectCallback = nullptr; // Clear after use
    }

    if (!success && m_errorCallback) {
        m_errorCallback(NetworkError::ConnectionFailed, message);
    }
}

void NetworkManager::OnDisconnect() {
    m_connectionState = ConnectionState::Disconnected;
    
    if (m_errorCallback) {
        m_errorCallback(NetworkError::ConnectionLost, "Connection lost");
    }
}

void NetworkManager::StartReceiveLoop() {
    LogInfo("Starting message receive loop", LogCategory::NETWORK);
    
    // Update last message time
    UpdateLastMessageTime();
    
    while (IsConnected() && !m_shouldStop) {
        // Check for connection timeout
        if (IsConnectionTimedOut()) {
            LogError(NetworkError::NetworkTimeout, "Connection timeout - no messages received", LogCategory::CONNECTION);
            if (m_errorCallback) {
                m_errorCallback(NetworkError::NetworkTimeout, "Connection timeout");
            }
            break;
        }
        
        // Try to receive protocol header (3 bytes: 1 type + 2 length)
        char headerBuffer[MESSAGE_HEADER_SIZE];
        int received = recv(m_pImpl->socket, headerBuffer, MESSAGE_HEADER_SIZE, 0);

        if (received <= 0) {
            // Connection lost or error
            if (received == 0) {
                LogInfo("Server closed connection gracefully", LogCategory::CONNECTION);
            } else {
                std::string errorMsg = "Socket receive error";
#ifdef _WIN32
                int wsaError = WSAGetLastError();
                errorMsg += " (WSA Error: " + std::to_string(wsaError) + ")";
#else
                errorMsg += " (" + std::string(strerror(errno)) + ")";
#endif
                LogError(NetworkError::ReceiveFailed, errorMsg, LogCategory::NETWORK);
            }
            break;
        }

        if (received != MESSAGE_HEADER_SIZE) {
            LogWarning("Incomplete header received: " + std::to_string(received) + " bytes", LogCategory::PROTOCOL);
            continue;
        }

        // Parse ProtocolHeader: 1 byte type + 2 bytes length (network byte order)
        uint8_t messageType = static_cast<uint8_t>(headerBuffer[0]);
        uint16_t rawLength;
        std::memcpy(&rawLength, headerBuffer + 1, sizeof(uint16_t));
        uint16_t messageLength = protocol::networkToHost16(rawLength);

        LogInfo("Received header: type=" + std::to_string(messageType) +
                " length=" + std::to_string(messageLength), LogCategory::PROTOCOL);

        // Validate message length
        if (!ValidatePacketSize(messageLength)) {
            LogError(NetworkError::InvalidMessageSize,
                    "Invalid message length: " + std::to_string(messageLength),
                    LogCategory::VALIDATION);
            if (m_errorCallback) {
                m_errorCallback(NetworkError::InvalidMessageSize, "Invalid packet size");
            }
            continue; // Skip this message but don't disconnect
        }

        if (messageLength > MESSAGE_HEADER_SIZE) {
            // Receive remaining message body (messageLength includes header)
            size_t bodySize = messageLength - MESSAGE_HEADER_SIZE;
            std::vector<uint8_t> messageBuffer(messageLength);

            // Copy header to message buffer
            std::memcpy(messageBuffer.data(), headerBuffer, MESSAGE_HEADER_SIZE);

            // Receive body - loop until all bytes received (TCP fragmentation handling)
            size_t totalBodyReceived = 0;
            while (totalBodyReceived < bodySize && !m_shouldStop) {
                int chunkReceived = recv(m_pImpl->socket,
                                        reinterpret_cast<char*>(messageBuffer.data() + MESSAGE_HEADER_SIZE + totalBodyReceived),
                                        static_cast<int>(bodySize - totalBodyReceived), 0);

                if (chunkReceived <= 0) {
                    // Connection lost or error
                    LogWarning("Connection lost while receiving message body", LogCategory::PROTOCOL);
                    break;
                }
                totalBodyReceived += chunkReceived;
            }

            if (totalBodyReceived != bodySize) {
                LogWarning("Incomplete message body received: " + std::to_string(totalBodyReceived) +
                          " of " + std::to_string(bodySize) + " bytes", LogCategory::PROTOCOL);
                continue;
            }

            int bodyReceived = static_cast<int>(totalBodyReceived);

            m_bytesReceived += MESSAGE_HEADER_SIZE + bodyReceived;
            m_messagesReceived++;
            UpdateLastMessageTime();

            // Validate message before processing
            if (ValidateMessage(messageBuffer)) {
                ProcessReceivedMessage(messageBuffer);

                if (m_messageCallback) {
                    m_messageCallback(messageBuffer);
                }
            } else {
                LogWarning("Message validation failed, ignoring packet", LogCategory::VALIDATION);
                // Continue operation but log the issue
            }
        }
        
        // Small delay to prevent busy waiting and allow other threads to run
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    
    LogInfo("Message receive loop ended", LogCategory::NETWORK);
    
    // Connection ended - trigger disconnect if still marked as connected
    if (IsConnected()) {
        Disconnect();
    }
}

bool NetworkManager::ValidateMessage(const std::vector<uint8_t>& data) const {
    if (!ValidatePacketSize(data.size())) {
        return false;
    }
    
    // Check minimum message size for message type
    if (data.size() < sizeof(protocol::MessageType)) {
        LogWarning("Message too small to contain message type", LogCategory::VALIDATION);
        return false;
    }
    
    // Validate message type
    uint8_t messageType = data[0];
    if (!ValidateMessageType(messageType)) {
        LogWarning("Invalid message type: " + std::to_string(messageType), LogCategory::VALIDATION);
        return false;
    }
    
    // Validate message size for specific message type
    auto msgType = static_cast<protocol::MessageType>(messageType);
    if (!ValidateMessageSize(data.size(), msgType)) {
        LogWarning("Invalid message size for type " + std::to_string(messageType) + 
                  ": " + std::to_string(data.size()) + " bytes", LogCategory::VALIDATION);
        return false;
    }
    
    return true;
}

bool NetworkManager::ValidateMessageSize(size_t size, protocol::MessageType type) const {
    return protocol::MessageValidator::validateMessageSize(size, type);
}

bool NetworkManager::ValidateMessageType(uint8_t type) const {
    return protocol::MessageValidator::validateMessageType(type);
}

bool NetworkManager::ValidatePacketSize(size_t size) const {
    if (size < MIN_MESSAGE_SIZE) {
        LogWarning("Packet too small: " + std::to_string(size) + " bytes (min: " + 
                  std::to_string(MIN_MESSAGE_SIZE) + ")", LogCategory::VALIDATION);
        return false;
    }
    
    if (size > MAX_MESSAGE_SIZE) {
        LogWarning("Packet too large: " + std::to_string(size) + " bytes (max: " + 
                  std::to_string(MAX_MESSAGE_SIZE) + ")", LogCategory::VALIDATION);
        return false;
    }
    
    return true;
}

bool NetworkManager::ValidateEntityData(const protocol::EntityData& entity) const {
    if (!entity.isValid()) {
        LogWarning("Invalid entity data - ID: " + std::to_string(entity.id) +
                  ", pos: (" + std::to_string(entity.x) + ", " + std::to_string(entity.y) + ")" +
                  ", radius: " + std::to_string(entity.radius), LogCategory::VALIDATION);
        return false;
    }
    return true;
}

void NetworkManager::ProcessReceivedMessage(const std::vector<uint8_t>& messageData) {
    if (messageData.empty()) {
        LogWarning("Received empty message data", LogCategory::PROTOCOL);
        return;
    }
    
    // Get message type from first byte
    auto messageType = static_cast<protocol::MessageType>(messageData[0]);
    
    LogInfo("Processing message type: " + std::to_string(static_cast<uint8_t>(messageType)), 
            LogCategory::PROTOCOL);
    
    switch (messageType) {
        case protocol::MessageType::JoinAccept:
            HandleJoinAccept(messageData);
            break;
            
        case protocol::MessageType::SnapshotDelta:
            HandleSnapshotDelta(messageData);
            break;
            
        case protocol::MessageType::JoinRequest:
        case protocol::MessageType::Input:
            // These are client-to-server messages, should not be received by client
            LogWarning("Received client-to-server message type: " + 
                      std::to_string(static_cast<uint8_t>(messageType)), 
                      LogCategory::SECURITY);
            if (m_errorCallback) {
                m_errorCallback(NetworkError::UnknownMessageType, 
                              "Received unexpected message type from server");
            }
            break;
            
        default:
            LogError(NetworkError::UnknownMessageType, 
                    "Unknown message type received: " + std::to_string(static_cast<uint8_t>(messageType)), 
                    LogCategory::PROTOCOL);
            if (m_errorCallback) {
                m_errorCallback(NetworkError::UnknownMessageType, "Unknown message type received");
            }
            break;
    }
}

void NetworkManager::HandleJoinAccept(const std::vector<uint8_t>& data) {
    // JoinAccept format: header(3) + playerId(4) + worldWidth(2) + worldHeight(2) = 11 bytes
    if (data.size() != 11) {
        LogError(NetworkError::MalformedPacket,
                "JoinAccept size mismatch: expected 11, got " + std::to_string(data.size()),
                LogCategory::PROTOCOL);
        if (m_errorCallback) {
            m_errorCallback(NetworkError::MalformedPacket, "Invalid JoinAccept size");
        }
        return;
    }

    protocol::JoinAccept joinAccept;

    // Parse header (network byte order)
    joinAccept.header.type = static_cast<protocol::MessageType>(data[0]);
    uint16_t rawLength;
    std::memcpy(&rawLength, data.data() + 1, sizeof(uint16_t));
    joinAccept.header.length = protocol::networkToHost16(rawLength);

    // Parse playerId (network byte order)
    uint32_t rawPlayerId;
    std::memcpy(&rawPlayerId, data.data() + 3, sizeof(uint32_t));
    // Server uses hostToNetwork32, so we need networkToHost32
    joinAccept.playerId = ((rawPlayerId & 0xFF) << 24) |
                          (((rawPlayerId >> 8) & 0xFF) << 16) |
                          (((rawPlayerId >> 16) & 0xFF) << 8) |
                          ((rawPlayerId >> 24) & 0xFF);

    // Parse worldWidth/Height (network byte order)
    uint16_t rawWidth, rawHeight;
    std::memcpy(&rawWidth, data.data() + 7, sizeof(uint16_t));
    std::memcpy(&rawHeight, data.data() + 9, sizeof(uint16_t));
    joinAccept.worldWidth = protocol::networkToHost16(rawWidth);
    joinAccept.worldHeight = protocol::networkToHost16(rawHeight);

    if (!joinAccept.isValid()) {
        LogError(NetworkError::ValidationFailed,
                "JoinAccept validation failed - Player ID: " + std::to_string(joinAccept.playerId) +
                ", World: " + std::to_string(joinAccept.worldWidth) + "x" + std::to_string(joinAccept.worldHeight),
                LogCategory::VALIDATION);
        if (m_errorCallback) {
            m_errorCallback(NetworkError::ValidationFailed, "Invalid JoinAccept message");
        }
        return;
    }

    // Store player ID
    m_playerId = joinAccept.playerId;

    LogInfo("Successfully joined game - Player ID: " + std::to_string(m_playerId) +
            ", World: " + std::to_string(joinAccept.worldWidth) + "x" + std::to_string(joinAccept.worldHeight),
            LogCategory::CONNECTION);

    // Call join accept callback
    if (m_joinAcceptCallback) {
        m_joinAcceptCallback(joinAccept);
    }

    // Call connection callback to indicate successful join
    if (m_connectionCallback) {
        m_connectionCallback(true, "Successfully joined game");
        m_connectionCallback = nullptr; // Clear callback after use
    }
}

void NetworkManager::HandleSnapshotDelta(const std::vector<uint8_t>& data) {
    // Server sends: ProtocolHeader(3) + uint32_t serverTick(4) + EntityData(17) + counts(6) = 30 bytes minimum
    // EntityData on server: id(4) + type(1) + x(4) + y(4) + radius(4) = 17 bytes (no mass field)
    // All multi-byte fields are in NETWORK byte order (big-endian)
    constexpr size_t SERVER_ENTITY_SIZE = 17;  // Server's EntityData size (without mass)
    constexpr size_t SERVER_SNAPSHOT_MIN_SIZE = 3 + 4 + SERVER_ENTITY_SIZE + 6;  // 30 bytes

    if (data.size() < SERVER_SNAPSHOT_MIN_SIZE) {
        LogWarning("SnapshotDelta too small: " + std::to_string(data.size()) + " bytes (min " +
                   std::to_string(SERVER_SNAPSHOT_MIN_SIZE) + ")", LogCategory::PROTOCOL);
        if (m_errorCallback) {
            m_errorCallback(NetworkError::InvalidMessage, "SnapshotDelta message too small");
        }
        return;
    }

    // Helper lambda to convert 32-bit from network to host order
    auto networkToHost32 = [](uint32_t value) -> uint32_t {
        return ((value & 0xFF) << 24) |
               (((value >> 8) & 0xFF) << 16) |
               (((value >> 16) & 0xFF) << 8) |
               ((value >> 24) & 0xFF);
    };

    // Helper lambda to convert float from network to host order
    auto networkToHostFloat = [&networkToHost32](float value) -> float {
        uint32_t intVal;
        std::memcpy(&intVal, &value, sizeof(uint32_t));
        intVal = networkToHost32(intVal);
        float result;
        std::memcpy(&result, &intVal, sizeof(float));
        return result;
    };

    // Helper to deserialize EntityData (17 bytes)
    auto deserializeEntity = [&](size_t& off) -> protocol::EntityData {
        protocol::EntityData entity;
        uint32_t entId;
        std::memcpy(&entId, data.data() + off, sizeof(uint32_t));
        entity.id = networkToHost32(entId);
        off += sizeof(uint32_t);

        entity.type = static_cast<protocol::EntityType>(data[off]);
        off += 1;

        float nx, ny, nr;
        std::memcpy(&nx, data.data() + off, sizeof(float));
        entity.x = networkToHostFloat(nx);
        off += sizeof(float);

        std::memcpy(&ny, data.data() + off, sizeof(float));
        entity.y = networkToHostFloat(ny);
        off += sizeof(float);

        std::memcpy(&nr, data.data() + off, sizeof(float));
        entity.radius = networkToHostFloat(nr);
        off += sizeof(float);

        return entity;
    };

    protocol::SnapshotDelta snapshot;
    size_t offset = 0;

    // Parse header: type(1) + length(2) = 3 bytes
    snapshot.header.type = static_cast<protocol::MessageType>(data[offset]);
    offset += 1;

    uint16_t rawLen;
    std::memcpy(&rawLen, data.data() + offset, sizeof(uint16_t));
    snapshot.header.length = protocol::networkToHost16(rawLen);
    offset += 2;

    // Parse serverTick (uint32_t on server) - NETWORK BYTE ORDER
    uint32_t serverTick32;
    std::memcpy(&serverTick32, data.data() + offset, sizeof(uint32_t));
    snapshot.serverTick = networkToHost32(serverTick32);
    offset += sizeof(uint32_t);

    // Parse player state (EntityData: 17 bytes)
    snapshot.playerState = deserializeEntity(offset);

    // Parse counts - NETWORK BYTE ORDER
    uint16_t addedCount, removedCount, updatedCount;
    std::memcpy(&addedCount, data.data() + offset, sizeof(uint16_t));
    addedCount = protocol::networkToHost16(addedCount);
    offset += sizeof(uint16_t);

    std::memcpy(&removedCount, data.data() + offset, sizeof(uint16_t));
    removedCount = protocol::networkToHost16(removedCount);
    offset += sizeof(uint16_t);

    std::memcpy(&updatedCount, data.data() + offset, sizeof(uint16_t));
    updatedCount = protocol::networkToHost16(updatedCount);
    offset += sizeof(uint16_t);

    // Calculate expected size
    size_t expectedSize = SERVER_SNAPSHOT_MIN_SIZE +
                          addedCount * SERVER_ENTITY_SIZE +
                          removedCount * sizeof(uint32_t) +
                          updatedCount * SERVER_ENTITY_SIZE;

    if (data.size() < expectedSize) {
        LogWarning("SnapshotDelta incomplete: " + std::to_string(data.size()) + " bytes, expected " +
                   std::to_string(expectedSize), LogCategory::PROTOCOL);
        return;
    }

    // Parse added entities
    snapshot.added.resize(addedCount);
    for (uint16_t i = 0; i < addedCount; ++i) {
        snapshot.added[i] = deserializeEntity(offset);
    }

    // Parse removed entity IDs
    snapshot.removed.resize(removedCount);
    for (uint16_t i = 0; i < removedCount; ++i) {
        uint32_t remId;
        std::memcpy(&remId, data.data() + offset, sizeof(uint32_t));
        snapshot.removed[i] = networkToHost32(remId);
        offset += sizeof(uint32_t);
    }

    // Parse updated entities
    snapshot.updated.resize(updatedCount);
    for (uint16_t i = 0; i < updatedCount; ++i) {
        snapshot.updated[i] = deserializeEntity(offset);
    }

    // Set counts to match vectors for isValid()
    snapshot.addedCount = static_cast<uint16_t>(snapshot.added.size());
    snapshot.removedCount = static_cast<uint16_t>(snapshot.removed.size());
    snapshot.updatedCount = static_cast<uint16_t>(snapshot.updated.size());

    LogInfo("Parsed SnapshotDelta: tick=" + std::to_string(snapshot.serverTick) +
            " id=" + std::to_string(snapshot.playerState.id) +
            " pos=(" + std::to_string(snapshot.playerState.x) + "," + std::to_string(snapshot.playerState.y) + ")" +
            " radius=" + std::to_string(snapshot.playerState.radius) +
            " added=" + std::to_string(addedCount) +
            " removed=" + std::to_string(removedCount) +
            " updated=" + std::to_string(updatedCount), LogCategory::PROTOCOL);

    // Call snapshot delta callback
    if (m_snapshotDeltaCallback) {
        m_snapshotDeltaCallback(snapshot);
    }
}

void NetworkManager::UpdateLastMessageTime() {
    m_lastMessageTime = std::chrono::steady_clock::now();
}

bool NetworkManager::IsConnectionTimedOut() const {
    auto now = std::chrono::steady_clock::now();
    auto elapsed = now - m_lastMessageTime;
    return elapsed >= MESSAGE_TIMEOUT;
}

void NetworkManager::CheckConnectionHealth() {
    if (!IsConnected()) {
        return;
    }
    
    if (IsConnectionTimedOut()) {
        LogError(NetworkError::NetworkTimeout, 
                "Connection health check failed - timeout detected", 
                LogCategory::CONNECTION);
        OnConnectionTimeout();
    }
}

void NetworkManager::OnConnectionTimeout() {
    LogError(NetworkError::NetworkTimeout, "Connection timeout detected", LogCategory::CONNECTION);
    
    if (m_errorCallback) {
        m_errorCallback(NetworkError::NetworkTimeout, "Connection timeout");
    }
    
    // Force disconnect
    Disconnect();
}

void NetworkManager::StartConnectionTimeoutTimer() {
    // This would be implemented with a timer in a full implementation
    // For now, timeout checking is done in the receive loop
    m_lastMessageTime = std::chrono::steady_clock::now();
}

// Enhanced error logging with categories and timestamps
void NetworkManager::LogError(NetworkError error, const std::string& message, LogCategory category) const {
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    
    std::string categoryStr;
    switch (category) {
        case LogCategory::NETWORK: categoryStr = "NETWORK"; break;
        case LogCategory::PROTOCOL: categoryStr = "PROTOCOL"; break;
        case LogCategory::VALIDATION: categoryStr = "VALIDATION"; break;
        case LogCategory::CONNECTION: categoryStr = "CONNECTION"; break;
        case LogCategory::SECURITY: categoryStr = "SECURITY"; break;
        default: categoryStr = "UNKNOWN"; break;
    }
    
    std::string errorTypeStr;
    switch (error) {
        case NetworkError::None: errorTypeStr = "NONE"; break;
        case NetworkError::ConnectionFailed: errorTypeStr = "CONNECTION_FAILED"; break;
        case NetworkError::ConnectionTimeout: errorTypeStr = "CONNECTION_TIMEOUT"; break;
        case NetworkError::ConnectionLost: errorTypeStr = "CONNECTION_LOST"; break;
        case NetworkError::InvalidMessage: errorTypeStr = "INVALID_MESSAGE"; break;
        case NetworkError::InvalidMessageSize: errorTypeStr = "INVALID_MESSAGE_SIZE"; break;
        case NetworkError::InvalidMessageType: errorTypeStr = "INVALID_MESSAGE_TYPE"; break;
        case NetworkError::SendFailed: errorTypeStr = "SEND_FAILED"; break;
        case NetworkError::ReceiveFailed: errorTypeStr = "RECEIVE_FAILED"; break;
        case NetworkError::PacketTooLarge: errorTypeStr = "PACKET_TOO_LARGE"; break;
        case NetworkError::PacketTooSmall: errorTypeStr = "PACKET_TOO_SMALL"; break;
        case NetworkError::ValidationFailed: errorTypeStr = "VALIDATION_FAILED"; break;
        case NetworkError::MalformedPacket: errorTypeStr = "MALFORMED_PACKET"; break;
        case NetworkError::UnknownMessageType: errorTypeStr = "UNKNOWN_MESSAGE_TYPE"; break;
        case NetworkError::EntityValidationFailed: errorTypeStr = "ENTITY_VALIDATION_FAILED"; break;
        case NetworkError::BufferOverflow: errorTypeStr = "BUFFER_OVERFLOW"; break;
        case NetworkError::NetworkTimeout: errorTypeStr = "NETWORK_TIMEOUT"; break;
        case NetworkError::SocketError: errorTypeStr = "SOCKET_ERROR"; break;
        default: errorTypeStr = "UNKNOWN_ERROR"; break;
    }
    
    std::ostringstream oss;
    oss << "[" << std::put_time(std::gmtime(&time_t), "%Y-%m-%dT%H:%M:%SZ") << "] "
        << "ERROR [" << categoryStr << "] " << errorTypeStr << ": " << message;
    
    std::cerr << oss.str() << std::endl;
}

void NetworkManager::LogWarning(const std::string& message, LogCategory category) const {
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    
    std::string categoryStr;
    switch (category) {
        case LogCategory::NETWORK: categoryStr = "NETWORK"; break;
        case LogCategory::PROTOCOL: categoryStr = "PROTOCOL"; break;
        case LogCategory::VALIDATION: categoryStr = "VALIDATION"; break;
        case LogCategory::CONNECTION: categoryStr = "CONNECTION"; break;
        case LogCategory::SECURITY: categoryStr = "SECURITY"; break;
        default: categoryStr = "UNKNOWN"; break;
    }
    
    std::ostringstream oss;
    oss << "[" << std::put_time(std::gmtime(&time_t), "%Y-%m-%dT%H:%M:%SZ") << "] "
        << "WARN [" << categoryStr << "] " << message;
    
    std::cout << oss.str() << std::endl;
}

void NetworkManager::LogInfo(const std::string& message, LogCategory category) const {
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    
    std::string categoryStr;
    switch (category) {
        case LogCategory::NETWORK: categoryStr = "NETWORK"; break;
        case LogCategory::PROTOCOL: categoryStr = "PROTOCOL"; break;
        case LogCategory::VALIDATION: categoryStr = "VALIDATION"; break;
        case LogCategory::CONNECTION: categoryStr = "CONNECTION"; break;
        case LogCategory::SECURITY: categoryStr = "SECURITY"; break;
        default: categoryStr = "UNKNOWN"; break;
    }
    
    std::ostringstream oss;
    oss << "[" << std::put_time(std::gmtime(&time_t), "%Y-%m-%dT%H:%M:%SZ") << "] "
        << "INFO [" << categoryStr << "] " << message;
    
    std::cout << oss.str() << std::endl;
}

} // namespace agar