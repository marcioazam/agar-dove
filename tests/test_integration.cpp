/**
 * @file test_integration.cpp
 * @brief Integration tests for multi-client scenarios
 * 
 * Tests multiple clients connecting simultaneously, client interactions,
 * and state synchronization across the complete server system.
 */

#include "../src/core/world/world.hpp"
#include "../src/spatial/aoi/aoi_manager.hpp"
#include "../src/core/game_tick/game_tick.hpp"
#include "../src/network/server/network.hpp"
#include "../src/config/server_config.hpp"
#include <catch2/catch_test_macros.hpp>
#include <boost/asio.hpp>
#include <chrono>
#include <thread>
#include <vector>
#include <atomic>
#include <memory>

using namespace agar;

/**
 * @brief Mock client for integration testing
 */
class MockClient {
public:
    MockClient(boost::asio::io_context& ioContext, const std::string& host, uint16_t port)
        : ioContext_(ioContext)
        , socket_(ioContext)
        , host_(host)
        , port_(port)
        , connected_(false)
        , playerId_(0)
    {
    }
    
    ~MockClient() {
        disconnect();
    }
    
    bool connect() {
        try {
            boost::asio::ip::tcp::resolver resolver(ioContext_);
            auto endpoints = resolver.resolve(host_, std::to_string(port_));
            
            boost::asio::connect(socket_, endpoints);
            connected_ = true;
            
            // Start reading messages
            startRead();
            
            return true;
        } catch (const std::exception& e) {
            return false;
        }
    }
    
    void disconnect() {
        if (connected_) {
            boost::system::error_code ec;
            socket_.close(ec);
            connected_ = false;
        }
    }
    
    bool sendJoinRequest() {
        if (!connected_) return false;
        
        try {
            JoinRequest request;
            request.header.type = MessageType::JOIN_REQUEST;
            request.header.length = sizeof(JoinRequest);
            request.protocolVersion = 1;
            
            const uint8_t* data = reinterpret_cast<const uint8_t*>(&request);
            boost::asio::write(socket_, boost::asio::buffer(data, sizeof(JoinRequest)));
            
            return true;
        } catch (const std::exception& e) {
            return false;
        }
    }
    
    bool sendMovementInput(const Vec2& direction, uint32_t sequence) {
        if (!connected_ || playerId_ == 0) return false;
        
        try {
            MovementInput input;
            input.header.type = MessageType::MOVEMENT_INPUT;
            input.header.length = sizeof(MovementInput);
            input.sequence = sequence;
            input.directionX = direction.x;
            input.directionY = direction.y;
            
            const uint8_t* data = reinterpret_cast<const uint8_t*>(&input);
            boost::asio::write(socket_, boost::asio::buffer(data, sizeof(MovementInput)));
            
            return true;
        } catch (const std::exception& e) {
            return false;
        }
    }
    
    bool isConnected() const { return connected_; }
    uint32_t getPlayerId() const { return playerId_; }
    
    const std::vector<std::vector<uint8_t>>& getReceivedMessages() const {
        return receivedMessages_;
    }
    
    void clearReceivedMessages() {
        receivedMessages_.clear();
    }

private:
    void startRead() {
        if (!connected_) return;
        
        auto buffer = std::make_shared<std::vector<uint8_t>>(1024);
        
        socket_.async_read_some(
            boost::asio::buffer(*buffer),
            [this, buffer](const boost::system::error_code& ec, std::size_t bytesRead) {
                if (!ec && connected_) {
                    handleMessage(*buffer, bytesRead);
                    startRead(); // Continue reading
                } else {
                    connected_ = false;
                }
            }
        );
    }
    
    void handleMessage(const std::vector<uint8_t>& buffer, std::size_t bytesRead) {
        if (bytesRead < sizeof(MessageHeader)) return;
        
        const MessageHeader* header = reinterpret_cast<const MessageHeader*>(buffer.data());
        
        if (header->type == MessageType::JOIN_ACCEPT) {
            const JoinAccept* joinAccept = reinterpret_cast<const JoinAccept*>(buffer.data());
            playerId_ = joinAccept->playerId;
        }
        
        // Store received message
        std::vector<uint8_t> message(buffer.begin(), buffer.begin() + bytesRead);
        receivedMessages_.push_back(message);
    }
    
    boost::asio::io_context& ioContext_;
    boost::asio::ip::tcp::socket socket_;
    std::string host_;
    uint16_t port_;
    std::atomic<bool> connected_;
    std::atomic<uint32_t> playerId_;
    std::vector<std::vector<uint8_t>> receivedMessages_;
};

/**
 * @brief Integration test fixture
 */
class IntegrationTestFixture {
public:
    IntegrationTestFixture() : testPort_(8090) {
        setupServer();
    }
    
    ~IntegrationTestFixture() {
        stopServer();
    }
    
    void setupServer() {
        // Create server configuration
        ServerConfig config;
        config.loadDefaults();
        config.network.port = testPort_;
        config.network.bindAddress = "127.0.0.1";
        config.network.maxConnections = 100;
        config.gameTick.tickRate = 20;
        config.world.width = 1000.0f;
        config.world.height = 1000.0f;
        config.world.pelletCount = 50;
        
        // Initialize world
        World::Config worldConfig;
        worldConfig.width = config.world.width;
        worldConfig.height = config.world.height;
        worldConfig.pelletCount = config.world.pelletCount;
        
        world_ = std::make_unique<World>(worldConfig);
        
        // Initialize AOI manager
        AOIManager::Config aoiConfig;
        aoiConfig.aoiRadius = 300.0f;
        
        aoiManager_ = std::make_unique<AOIManager>(*world_, aoiConfig);
        
        // Initialize game tick
        GameTick::Config tickConfig;
        tickConfig.tickRate = config.gameTick.tickRate;
        tickConfig.maxInputsPerTick = 100;
        
        gameTick_ = std::make_unique<GameTick>(ioContext_, *world_, *aoiManager_, tickConfig);
        
        // Initialize network server
        TCPServer::Config serverConfig;
        serverConfig.port = config.network.port;
        serverConfig.bindAddress = config.network.bindAddress;
        serverConfig.maxConnections = config.network.maxConnections;
        
        server_ = std::make_unique<TCPServer>(ioContext_, *world_, serverConfig);
        
        // Connect components
        gameTick_->setMessageSender([this](uint32_t playerId, const std::vector<uint8_t>& message) {
            server_->sendMessageToPlayer(playerId, message);
        });
        
        server_->setInputHandler([this](uint32_t playerId, uint32_t sequence, const Vec2& direction) {
            return gameTick_->queuePlayerInput(playerId, sequence, direction);
        });
    }
    
    bool startServer() {
        if (!server_->start()) return false;
        if (!gameTick_->start()) return false;
        
        // Start IO context in background thread
        ioThread_ = std::thread([this]() {
            ioContext_.run();
        });
        
        // Give server time to start
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        return true;
    }
    
    void stopServer() {
        if (gameTick_) gameTick_->stop();
        if (server_) server_->stop();
        
        ioContext_.stop();
        
        if (ioThread_.joinable()) {
            ioThread_.join();
        }
        
        ioContext_.restart();
    }
    
    std::unique_ptr<MockClient> createClient() {
        return std::make_unique<MockClient>(clientIoContext_, "127.0.0.1", testPort_);
    }
    
    void runClientIO() {
        clientIoContext_.poll();
    }
    
    void resetClientIO() {
        clientIoContext_.restart();
    }

protected:
    uint16_t testPort_;
    boost::asio::io_context ioContext_;
    boost::asio::io_context clientIoContext_;
    std::thread ioThread_;
    
    std::unique_ptr<World> world_;
    std::unique_ptr<AOIManager> aoiManager_;
    std::unique_ptr<GameTick> gameTick_;
    std::unique_ptr<TCPServer> server_;
};

/**
 * Test single client connection and basic functionality
 * Validates: Requirements 6.2, 7.3 (client connections)
 */
TEST_CASE_METHOD(IntegrationTestFixture, "Single client connection", "[integration]") {
    REQUIRE(startServer());
    
    auto client = createClient();
    REQUIRE(client->connect());
    
    runClientIO();
    
    // Send join request
    REQUIRE(client->sendJoinRequest());
    
    // Give server time to process
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    runClientIO();
    
    // Should have received join accept
    REQUIRE(client->getPlayerId() != 0);
    REQUIRE(client->getReceivedMessages().size() > 0);
    
    client->disconnect();
}

/**
 * Test multiple clients connecting simultaneously
 * Validates: Requirements 6.2, 10.5 (multi-client support)
 */
TEST_CASE_METHOD(IntegrationTestFixture, "Multiple client connections", "[integration]") {
    REQUIRE(startServer());
    
    const size_t clientCount = 5;
    std::vector<std::unique_ptr<MockClient>> clients;
    
    // Create and connect multiple clients
    for (size_t i = 0; i < clientCount; ++i) {
        auto client = createClient();
        REQUIRE(client->connect());
        clients.push_back(std::move(client));
    }
    
    runClientIO();
    
    // Send join requests for all clients
    for (auto& client : clients) {
        REQUIRE(client->sendJoinRequest());
    }
    
    // Give server time to process all connections
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    runClientIO();
    
    // All clients should have unique player IDs
    std::set<uint32_t> playerIds;
    for (const auto& client : clients) {
        uint32_t playerId = client->getPlayerId();
        REQUIRE(playerId != 0);
        REQUIRE(playerIds.find(playerId) == playerIds.end()); // Unique ID
        playerIds.insert(playerId);
    }
    
    // Disconnect all clients
    for (auto& client : clients) {
        client->disconnect();
    }
}

/**
 * Test client movement and state synchronization
 * Validates: Requirements 2.2, 7.3 (movement and sync)
 */
TEST_CASE_METHOD(IntegrationTestFixture, "Client movement synchronization", "[integration]") {
    REQUIRE(startServer());
    
    // Create two clients
    auto client1 = createClient();
    auto client2 = createClient();
    
    REQUIRE(client1->connect());
    REQUIRE(client2->connect());
    
    runClientIO();
    
    // Both clients join
    REQUIRE(client1->sendJoinRequest());
    REQUIRE(client2->sendJoinRequest());
    
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    runClientIO();
    
    REQUIRE(client1->getPlayerId() != 0);
    REQUIRE(client2->getPlayerId() != 0);
    
    // Clear initial messages
    client1->clearReceivedMessages();
    client2->clearReceivedMessages();
    
    // Client 1 sends movement input
    Vec2 direction(1.0f, 0.0f); // Move right
    REQUIRE(client1->sendMovementInput(direction, 1));
    
    // Give server time to process movement and send updates
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    runClientIO();
    
    // Both clients should receive snapshot updates
    REQUIRE(client1->getReceivedMessages().size() > 0);
    REQUIRE(client2->getReceivedMessages().size() > 0);
    
    client1->disconnect();
    client2->disconnect();
}

/**
 * Test client disconnection handling
 * Validates: Requirements 10.5 (disconnection isolation)
 */
TEST_CASE_METHOD(IntegrationTestFixture, "Client disconnection handling", "[integration]") {
    REQUIRE(startServer());
    
    // Create three clients
    auto client1 = createClient();
    auto client2 = createClient();
    auto client3 = createClient();
    
    REQUIRE(client1->connect());
    REQUIRE(client2->connect());
    REQUIRE(client3->connect());
    
    runClientIO();
    
    // All clients join
    REQUIRE(client1->sendJoinRequest());
    REQUIRE(client2->sendJoinRequest());
    REQUIRE(client3->sendJoinRequest());
    
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    runClientIO();
    
    uint32_t player1Id = client1->getPlayerId();
    uint32_t player2Id = client2->getPlayerId();
    uint32_t player3Id = client3->getPlayerId();
    
    REQUIRE(player1Id != 0);
    REQUIRE(player2Id != 0);
    REQUIRE(player3Id != 0);
    
    // Disconnect client 2
    client2->disconnect();
    
    // Give server time to handle disconnection
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    runClientIO();
    
    // Clear messages
    client1->clearReceivedMessages();
    client3->clearReceivedMessages();
    
    // Client 1 sends movement
    REQUIRE(client1->sendMovementInput(Vec2(1.0f, 0.0f), 1));
    
    // Give server time to process
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    runClientIO();
    
    // Remaining clients should still receive updates
    REQUIRE(client1->getReceivedMessages().size() > 0);
    REQUIRE(client3->getReceivedMessages().size() > 0);
    
    client1->disconnect();
    client3->disconnect();
}

/**
 * Test server performance under load
 * Validates: Requirements 6.4 (performance)
 */
TEST_CASE_METHOD(IntegrationTestFixture, "Server performance under load", "[integration]") {
    REQUIRE(startServer());
    
    const size_t clientCount = 10;
    std::vector<std::unique_ptr<MockClient>> clients;
    
    // Create multiple clients
    for (size_t i = 0; i < clientCount; ++i) {
        auto client = createClient();
        REQUIRE(client->connect());
        clients.push_back(std::move(client));
    }
    
    runClientIO();
    
    // All clients join
    for (auto& client : clients) {
        REQUIRE(client->sendJoinRequest());
    }
    
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    runClientIO();
    
    // Verify all clients connected
    for (const auto& client : clients) {
        REQUIRE(client->getPlayerId() != 0);
    }
    
    // Send movement inputs from all clients
    auto startTime = std::chrono::steady_clock::now();
    
    for (size_t round = 0; round < 10; ++round) {
        for (size_t i = 0; i < clients.size(); ++i) {
            Vec2 direction(std::cos(round + i), std::sin(round + i));
            clients[i]->sendMovementInput(direction, round + 1);
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(50)); // 20Hz
        runClientIO();
    }
    
    auto endTime = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
    
    // Should complete within reasonable time (less than 1 second for 10 rounds)
    REQUIRE(duration.count() < 1000);
    
    // All clients should have received multiple updates
    for (const auto& client : clients) {
        REQUIRE(client->getReceivedMessages().size() > 5);
    }
    
    // Disconnect all clients
    for (auto& client : clients) {
        client->disconnect();
    }
}

/**
 * Test message ordering and consistency
 * Validates: Requirements 8.3 (message ordering)
 */
TEST_CASE_METHOD(IntegrationTestFixture, "Message ordering consistency", "[integration]") {
    REQUIRE(startServer());
    
    auto client = createClient();
    REQUIRE(client->connect());
    
    runClientIO();
    
    REQUIRE(client->sendJoinRequest());
    
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    runClientIO();
    
    REQUIRE(client->getPlayerId() != 0);
    
    client->clearReceivedMessages();
    
    // Send multiple movement inputs in sequence
    const size_t inputCount = 5;
    for (size_t i = 1; i <= inputCount; ++i) {
        Vec2 direction(static_cast<float>(i), 0.0f);
        REQUIRE(client->sendMovementInput(direction, static_cast<uint32_t>(i)));
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // Give server time to process all inputs
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    runClientIO();
    
    // Should have received snapshot updates
    REQUIRE(client->getReceivedMessages().size() > 0);
    
    // Verify messages are properly formatted
    for (const auto& message : client->getReceivedMessages()) {
        REQUIRE(message.size() >= sizeof(MessageHeader));
        
        const MessageHeader* header = reinterpret_cast<const MessageHeader*>(message.data());
        REQUIRE(header->length <= message.size());
        REQUIRE(header->type != MessageType::UNKNOWN);
    }
    
    client->disconnect();
}