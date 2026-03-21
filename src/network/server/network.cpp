/**
 * @file network.cpp
 * @brief Implementation of TCP server and connection management
 */

#include "network.hpp"
#include <iostream>
#include <algorithm>

namespace agar {

// Connection Implementation

Connection::Connection(boost::asio::ip::tcp::socket socket,
                      MessageHandler messageHandler,
                      DisconnectHandler disconnectHandler,
                      const RateLimitConfig& rateLimitConfig)
    : socket_(std::move(socket))
    , messageHandler_(messageHandler)
    , disconnectHandler_(disconnectHandler)
    , rateLimitConfig_(rateLimitConfig)
    , state_(ConnectionState::CONNECTING)
    , playerId_(0)
    , readBuffer_(READ_BUFFER_SIZE)
    , lastRateLimitReset_(std::chrono::steady_clock::now())
    , messagesThisSecond_(0)
    , bytesThisSecond_(0)
    , burstTokens_(rateLimitConfig.burstAllowance)
    , writing_(false)
    , disconnecting_(false)
{
    stats_.connectTime = std::chrono::steady_clock::now();
}

Connection::~Connection() {
    if (socket_.is_open()) {
        boost::system::error_code ec;
        socket_.close(ec);
    }
}

void Connection::start() {
    state_ = ConnectionState::CONNECTED;
    startRead();
}

void Connection::sendMessage(const std::vector<uint8_t>& message) {
    if (!isConnected() || message.empty() || message.size() > MAX_MESSAGE_SIZE) {
        return;
    }
    
    std::lock_guard<std::mutex> lock(queueMutex_);
    
    // Check queue size limit
    if (outgoingQueue_.size() >= MAX_QUEUE_SIZE) {
        // Drop oldest message to make room
        outgoingQueue_.pop();
    }
    
    outgoingQueue_.emplace(message);
    
    // Update statistics
    {
        std::lock_guard<std::mutex> statsLock(statsMutex_);
        stats_.messagesSent++;
        stats_.bytesSent += message.size();
        stats_.queuedMessages = static_cast<uint32_t>(outgoingQueue_.size());
    }
    
    // Start writing if not already writing
    if (!writing_.exchange(true)) {
        startWrite();
    }
}

bool Connection::isConnected() const {
    return socket_.is_open() && 
           (state_ == ConnectionState::CONNECTED || state_ == ConnectionState::AUTHENTICATED);
}

void Connection::disconnect() {
    if (disconnecting_.exchange(true)) {
        return; // Already disconnecting
    }
    
    state_ = ConnectionState::DISCONNECTING;
    
    boost::system::error_code ec;
    socket_.shutdown(boost::asio::ip::tcp::socket::shutdown_both, ec);
    socket_.close(ec);
    
    state_ = ConnectionState::DISCONNECTED;
    
    if (disconnectHandler_) {
        disconnectHandler_(shared_from_this());
    }
}

std::string Connection::getRemoteAddress() const {
    try {
        if (socket_.is_open()) {
            auto endpoint = socket_.remote_endpoint();
            return endpoint.address().to_string() + ":" + std::to_string(endpoint.port());
        }
    } catch (const std::exception&) {
        // Socket might be closed
    }
    return "unknown";
}

void Connection::startRead() {
    if (!isConnected()) {
        return;
    }
    
    auto self = shared_from_this();
    socket_.async_read_some(
        boost::asio::buffer(readBuffer_),
        [this, self](const boost::system::error_code& error, size_t bytesTransferred) {
            handleRead(error, bytesTransferred);
        }
    );
}

void Connection::handleRead(const boost::system::error_code& error, size_t bytesTransferred) {
    if (error) {
        handleError(error);
        return;
    }
    
    if (bytesTransferred == 0) {
        disconnect();
        return;
    }
    
    // Check rate limiting
    if (!checkRateLimit()) {
        disconnect();
        return;
    }
    
    // Update statistics
    {
        std::lock_guard<std::mutex> lock(statsMutex_);
        stats_.messagesReceived++;
        stats_.bytesReceived += bytesTransferred;
    }
    
    // Append to incoming buffer
    incomingBuffer_.insert(incomingBuffer_.end(), 
                          readBuffer_.begin(), 
                          readBuffer_.begin() + bytesTransferred);
    
    // Process complete messages
    processIncomingData();
    
    // Continue reading
    startRead();
}

void Connection::processIncomingData() {
    std::cout << "[DEBUG] processIncomingData: buffer size = " << incomingBuffer_.size() << std::endl;

    while (incomingBuffer_.size() >= sizeof(ProtocolHeader)) {
        // Parse message header (using ProtocolHeader - 3 bytes: type + length)
        ProtocolHeader header;
        std::memcpy(&header, incomingBuffer_.data(), sizeof(ProtocolHeader));

        // Convert from network byte order
        uint16_t rawLength = header.length;
        header.length = networkToHost16(header.length);

        std::cout << "[DEBUG] Header parsed: type=" << static_cast<int>(header.type)
                  << " rawLength=0x" << std::hex << rawLength
                  << " convertedLength=" << std::dec << header.length << std::endl;

        // Validate header
        if (!validateMessageHeader(header)) {
            std::cout << "[DEBUG] Header validation FAILED!" << std::endl;
            disconnect();
            return;
        }
        std::cout << "[DEBUG] Header validation OK" << std::endl;
        
        // Check if we have the complete message
        if (incomingBuffer_.size() < header.length) {
            break; // Wait for more data
        }
        
        // Extract complete message
        std::vector<uint8_t> message(incomingBuffer_.begin(), 
                                   incomingBuffer_.begin() + header.length);
        
        // Remove processed message from buffer
        incomingBuffer_.erase(incomingBuffer_.begin(), 
                            incomingBuffer_.begin() + header.length);
        
        // Handle the message
        if (messageHandler_) {
            messageHandler_(shared_from_this(), message);
        }
    }
}

void Connection::startWrite() {
    std::lock_guard<std::mutex> lock(queueMutex_);
    
    if (outgoingQueue_.empty()) {
        writing_ = false;
        return;
    }
    
    // Get next message to send
    currentOutgoing_ = std::move(outgoingQueue_.front().data);
    outgoingQueue_.pop();
    
    auto self = shared_from_this();
    boost::asio::async_write(
        socket_,
        boost::asio::buffer(currentOutgoing_),
        [this, self](const boost::system::error_code& error, size_t bytesTransferred) {
            handleWrite(error, bytesTransferred);
        }
    );
}

void Connection::handleWrite(const boost::system::error_code& error, size_t bytesTransferred) {
    if (error) {
        handleError(error);
        return;
    }
    
    // Continue with next message if available
    startWrite();
}

void Connection::handleError(const boost::system::error_code& error) {
    if (error == boost::asio::error::eof || 
        error == boost::asio::error::connection_reset ||
        error == boost::asio::error::connection_aborted) {
        // Normal disconnection
        disconnect();
    } else {
        // Unexpected error
        std::cerr << "Connection error: " << error.message() << std::endl;
        disconnect();
    }
}

bool Connection::checkRateLimit() {
    updateRateLimitCounters();
    
    // Check burst tokens first
    if (burstTokens_ > 0) {
        burstTokens_--;
        return true;
    }
    
    // Check per-second limits
    if (messagesThisSecond_ >= rateLimitConfig_.maxMessagesPerSecond ||
        bytesThisSecond_ >= rateLimitConfig_.maxBytesPerSecond) {
        return false;
    }
    
    messagesThisSecond_++;
    return true;
}

void Connection::updateRateLimitCounters() {
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - lastRateLimitReset_);
    
    if (elapsed.count() >= 1) {
        // Reset counters every second
        lastRateLimitReset_ = now;
        messagesThisSecond_ = 0;
        bytesThisSecond_ = 0;
        burstTokens_ = std::min(burstTokens_ + rateLimitConfig_.burstAllowance, 
                               rateLimitConfig_.burstAllowance);
    }
}

// TcpServer Implementation

TcpServer::TcpServer(boost::asio::io_context& ioContext, const Config& config)
    : ioContext_(ioContext)
    , acceptor_(ioContext)
    , config_(config)
    , running_(false)
    , stopping_(false)
{
    stats_.startTime = std::chrono::steady_clock::now();
}

TcpServer::~TcpServer() {
    stop();
}

bool TcpServer::start() {
    if (running_) {
        return true;
    }
    
    try {
        // Create endpoint
        boost::asio::ip::tcp::endpoint endpoint(
            boost::asio::ip::address::from_string(config_.bindAddress),
            config_.port
        );
        
        // Open and configure acceptor
        acceptor_.open(endpoint.protocol());
        
        if (config_.reuseAddress) {
            acceptor_.set_option(boost::asio::ip::tcp::acceptor::reuse_address(true));
        }
        
        acceptor_.bind(endpoint);
        acceptor_.listen();
        
        running_ = true;
        stopping_ = false;
        
        std::cout << "TCP Server started on " << config_.bindAddress 
                  << ":" << config_.port << std::endl;
        
        // Start accepting connections
        startAccept();
        
        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "Failed to start TCP server: " << e.what() << std::endl;
        return false;
    }
}

void TcpServer::stop() {
    if (!running_ || stopping_.exchange(true)) {
        return;
    }
    
    std::cout << "Stopping TCP server..." << std::endl;
    
    // Close acceptor
    boost::system::error_code ec;
    acceptor_.close(ec);
    
    // Disconnect all clients
    std::vector<std::shared_ptr<Connection>> connectionsToClose;
    {
        std::lock_guard<std::mutex> lock(connectionsMutex_);
        for (const auto& pair : connections_) {
            connectionsToClose.push_back(pair.second);
        }
        connections_.clear();
    }
    
    for (auto& connection : connectionsToClose) {
        connection->disconnect();
    }
    
    running_ = false;
    std::cout << "TCP server stopped" << std::endl;
}

std::vector<std::shared_ptr<Connection>> TcpServer::getConnections() const {
    std::lock_guard<std::mutex> lock(connectionsMutex_);
    std::vector<std::shared_ptr<Connection>> result;
    result.reserve(connections_.size());
    
    for (const auto& pair : connections_) {
        result.push_back(pair.second);
    }
    
    return result;
}

std::shared_ptr<Connection> TcpServer::getConnection(uint32_t playerId) const {
    std::lock_guard<std::mutex> lock(connectionsMutex_);
    auto it = connections_.find(playerId);
    return (it != connections_.end()) ? it->second : nullptr;
}

void TcpServer::disconnectClient(uint32_t playerId) {
    auto connection = getConnection(playerId);
    if (connection) {
        connection->disconnect();
    }
}

void TcpServer::broadcastMessage(const std::vector<uint8_t>& message) {
    auto connections = getConnections();
    for (auto& connection : connections) {
        connection->sendMessage(message);
    }
}

bool TcpServer::sendToClient(uint32_t playerId, const std::vector<uint8_t>& message) {
    auto connection = getConnection(playerId);
    if (connection) {
        connection->sendMessage(message);
        return true;
    }
    return false;
}

void TcpServer::registerAuthenticatedConnection(uint32_t playerId, std::shared_ptr<Connection> connection) {
    std::lock_guard<std::mutex> lock(connectionsMutex_);
    connections_[playerId] = connection;
    std::cout << "Registered authenticated connection for Player " << playerId << std::endl;
}

TcpServer::Stats TcpServer::getStats() const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    Stats result = stats_;
    
    // Update active connections count
    {
        std::lock_guard<std::mutex> connLock(connectionsMutex_);
        result.activeConnections = static_cast<uint32_t>(connections_.size());
    }
    
    return result;
}

void TcpServer::startAccept() {
    if (!running_ || stopping_) {
        return;
    }
    
    auto newConnection = std::make_shared<Connection>(
        boost::asio::ip::tcp::socket(ioContext_),
        messageHandler_,
        [this](std::shared_ptr<Connection> conn) { handleConnectionDisconnect(conn); },
        config_.rateLimitConfig
    );
    
    acceptor_.async_accept(
        newConnection->getSocket(),
        [this, newConnection](const boost::system::error_code& error) {
            handleAccept(newConnection, error);
        }
    );
}

void TcpServer::handleAccept(std::shared_ptr<Connection> newConnection, 
                            const boost::system::error_code& error) {
    if (error) {
        if (error != boost::asio::error::operation_aborted) {
            std::cerr << "Accept error: " << error.message() << std::endl;
        }
        return;
    }
    
    // Check connection limit
    {
        std::lock_guard<std::mutex> lock(connectionsMutex_);
        if (connections_.size() >= config_.maxConnections) {
            std::cout << "Connection limit reached, rejecting new connection" << std::endl;
            newConnection->disconnect();
            startAccept(); // Continue accepting
            return;
        }
    }
    
    std::cout << "New connection from " << newConnection->getRemoteAddress() << std::endl;
    
    // Add to connections list
    {
        std::lock_guard<std::mutex> lock(connectionsMutex_);
        allConnections_.push_back(newConnection);
        
        // Update statistics
        std::lock_guard<std::mutex> statsLock(statsMutex_);
        stats_.totalConnections++;
    }
    
    // Start the connection
    newConnection->start();
    
    // Notify handler
    if (connectionHandler_) {
        connectionHandler_(newConnection);
    }
    
    // Continue accepting new connections
    startAccept();
}

void TcpServer::handleConnectionDisconnect(std::shared_ptr<Connection> connection) {
    uint32_t playerId = connection->getPlayerId();
    
    std::cout << "Connection disconnected: " << connection->getRemoteAddress();
    if (playerId != 0) {
        std::cout << " (Player " << playerId << ")";
    }
    std::cout << std::endl;
    
    // Remove from connections map
    {
        std::lock_guard<std::mutex> lock(connectionsMutex_);
        if (playerId != 0) {
            connections_.erase(playerId);
        }
    }
    
    // Clean up weak references periodically
    cleanupConnections();
}

void TcpServer::cleanupConnections() {
    std::lock_guard<std::mutex> lock(connectionsMutex_);
    
    // Remove expired weak pointers
    allConnections_.erase(
        std::remove_if(allConnections_.begin(), allConnections_.end(),
                      [](const std::weak_ptr<Connection>& weak) {
                          return weak.expired();
                      }),
        allConnections_.end()
    );
}
// NetworkManager Implementation

NetworkManager::NetworkManager(boost::asio::io_context& ioContext, 
                              const TcpServer::Config& serverConfig)
    : ioContext_(ioContext)
    , server_(std::make_unique<TcpServer>(ioContext, serverConfig))
    , nextPlayerId_(1)
{
    // Set up server handlers
    server_->setConnectionHandler(
        [this](std::shared_ptr<Connection> conn) { handleNewConnection(conn); }
    );
    
    server_->setMessageHandler(
        [this](std::shared_ptr<Connection> conn, const std::vector<uint8_t>& msg) {
            handleMessage(conn, msg);
        }
    );
}

NetworkManager::~NetworkManager() {
    stop();
}

bool NetworkManager::start() {
    return server_->start();
}

void NetworkManager::stop() {
    if (server_) {
        server_->stop();
    }
}

bool NetworkManager::sendJoinAccept(uint32_t playerId, uint16_t worldWidth, uint16_t worldHeight) {
    JoinAccept accept = createJoinAccept(playerId, worldWidth, worldHeight);
    
    std::vector<uint8_t> buffer(sizeof(JoinAccept));
    size_t bytesWritten = serializeJoinAccept(accept, buffer.data(), buffer.size());
    
    if (bytesWritten == 0) {
        return false;
    }
    
    return server_->sendToClient(playerId, buffer);
}

bool NetworkManager::sendSnapshotDelta(uint32_t playerId, const SnapshotDelta& delta,
                                      const std::vector<EntityData>& addedEntities,
                                      const std::vector<uint32_t>& removedIds,
                                      const std::vector<EntityData>& updatedEntities) {
    // Calculate total message size
    size_t totalSize = sizeof(SnapshotDelta) + 
                      (addedEntities.size() * sizeof(EntityData)) +
                      (removedIds.size() * sizeof(uint32_t)) +
                      (updatedEntities.size() * sizeof(EntityData));
    
    if (totalSize > MAX_MESSAGE_SIZE) {
        return false;
    }
    
    std::vector<uint8_t> buffer(totalSize);
    size_t bytesWritten = serializeSnapshotDelta(delta, addedEntities, removedIds, 
                                                updatedEntities, buffer.data(), buffer.size());
    
    if (bytesWritten == 0) {
        return false;
    }
    
    return server_->sendToClient(playerId, buffer);
}

void NetworkManager::broadcastSnapshotDelta(const SnapshotDelta& delta,
                                           const std::vector<EntityData>& addedEntities,
                                           const std::vector<uint32_t>& removedIds,
                                           const std::vector<EntityData>& updatedEntities) {
    // Calculate total message size
    size_t totalSize = sizeof(SnapshotDelta) + 
                      (addedEntities.size() * sizeof(EntityData)) +
                      (removedIds.size() * sizeof(uint32_t)) +
                      (updatedEntities.size() * sizeof(EntityData));
    
    if (totalSize > MAX_MESSAGE_SIZE) {
        return;
    }
    
    std::vector<uint8_t> buffer(totalSize);
    size_t bytesWritten = serializeSnapshotDelta(delta, addedEntities, removedIds, 
                                                updatedEntities, buffer.data(), buffer.size());
    
    if (bytesWritten > 0) {
        server_->broadcastMessage(buffer);
    }
}

void NetworkManager::disconnectClient(uint32_t playerId) {
    server_->disconnectClient(playerId);
}

void NetworkManager::disconnectClientWithReason(uint32_t playerId, const std::string& reason) {
    std::cout << "Disconnecting Player " << playerId << ": " << reason << std::endl;
    server_->disconnectClient(playerId);
}

std::vector<uint32_t> NetworkManager::getConnectedPlayers() const {
    std::vector<uint32_t> playerIds;
    auto connections = server_->getConnections();
    
    for (const auto& connection : connections) {
        uint32_t playerId = connection->getPlayerId();
        if (playerId != 0) {
            playerIds.push_back(playerId);
        }
    }
    
    return playerIds;
}

TcpServer::Stats NetworkManager::getStats() const {
    return server_->getStats();
}

void NetworkManager::handleNewConnection(std::shared_ptr<Connection> connection) {
    std::cout << "New client connected: " << connection->getRemoteAddress() << std::endl;
    // Connection will be authenticated when join request is received
}

void NetworkManager::handleMessage(std::shared_ptr<Connection> connection,
                                  const std::vector<uint8_t>& message) {
    if (message.size() < sizeof(ProtocolHeader)) {
        return;
    }

    // Parse message header (ProtocolHeader - 3 bytes: type + length)
    ProtocolHeader header;
    std::memcpy(&header, message.data(), sizeof(ProtocolHeader));
    header.length = networkToHost16(header.length);

    // Validate message size
    if (header.length != message.size()) {
        connection->disconnect();
        return;
    }

    // Handle different message types
    switch (header.type) {
        case ProtocolMessageType::JOIN_REQUEST: {
            if (message.size() == sizeof(JoinRequest)) {
                JoinRequest request;
                if (deserializeJoinRequest(message.data(), message.size(), request) > 0) {
                    processJoinRequest(connection, request);
                }
            }
            break;
        }

        case ProtocolMessageType::INPUT: {
            if (message.size() == sizeof(Input)) {
                Input input;
                if (deserializeInput(message.data(), message.size(), input) > 0) {
                    processInput(connection, input);
                }
            }
            break;
        }

        default:
            // Unknown message type, disconnect client
            connection->disconnect();
            break;
    }
}

void NetworkManager::handleDisconnection(std::shared_ptr<Connection> connection) {
    uint32_t playerId = connection->getPlayerId();
    std::string remoteAddress = connection->getRemoteAddress();
    
    std::cout << "Handling disconnection for " << remoteAddress;
    if (playerId != 0) {
        std::cout << " (Player " << playerId << ")";
    }
    std::cout << std::endl;
    
    if (playerId != 0) {
        // Remove from player mapping
        {
            std::lock_guard<std::mutex> lock(playerMutex_);
            connectionToPlayer_.erase(connection);
        }
        
        // Notify game logic before final cleanup
        if (disconnectHandler_) {
            disconnectHandler_(playerId);
        }
        
        std::cout << "Player " << playerId << " disconnected gracefully" << std::endl;
    }
    
    // Reset connection state
    connection->setState(ConnectionState::DISCONNECTED);
}

void NetworkManager::processJoinRequest(std::shared_ptr<Connection> connection, 
                                       const JoinRequest& request) {
    // Validate player name
    if (!validateString(request.playerName, 32)) {
        std::cout << "Invalid player name from " << connection->getRemoteAddress() << std::endl;
        connection->disconnect();
        return;
    }
    
    // Check if connection is already authenticated
    if (connection->getState() == ConnectionState::AUTHENTICATED) {
        std::cout << "Duplicate join request from " << connection->getRemoteAddress() << std::endl;
        connection->disconnect();
        return;
    }
    
    // Assign player ID
    uint32_t playerId = nextPlayerId_.fetch_add(1);
    connection->setPlayerId(playerId);
    connection->setState(ConnectionState::AUTHENTICATED);
    
    // Add to server connections map
    if (server_) {
        server_->registerAuthenticatedConnection(playerId, connection);
    }
    
    // Add to player mapping
    {
        std::lock_guard<std::mutex> lock(playerMutex_);
        connectionToPlayer_[connection] = playerId;
    }
    
    std::cout << "Player " << playerId << " joined: \"" << request.playerName 
              << "\" from " << connection->getRemoteAddress() << std::endl;
    
    // Notify game logic
    if (joinRequestHandler_) {
        joinRequestHandler_(playerId, std::string(request.playerName));
    }
}

void NetworkManager::processInput(std::shared_ptr<Connection> connection, const Input& input) {
    uint32_t playerId = connection->getPlayerId();
    
    if (playerId == 0 || connection->getState() != ConnectionState::AUTHENTICATED) {
        std::cout << "Input from unauthenticated connection: " << connection->getRemoteAddress() << std::endl;
        connection->disconnect();
        return;
    }
    
    // Additional input validation
    if (!validateInput(input)) {
        std::cout << "Invalid input from Player " << playerId << std::endl;
        connection->disconnect();
        return;
    }
    
    // Notify game logic
    if (inputHandler_) {
        inputHandler_(playerId, input);
    }
}

} // namespace agar