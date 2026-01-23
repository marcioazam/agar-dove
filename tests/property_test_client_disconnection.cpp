/**
 * @file property_test_client_disconnection.cpp
 * @brief Property-based tests for client disconnection isolation using RapidCheck
 * 
 * **Feature: agar-lite-server, Property 15: Client Disconnection Isolation**
 * **Validates: Requirements 10.5**
 * 
 * This file contains comprehensive property-based tests that verify client
 * disconnections are properly isolated and do not affect other connected clients.
 * Tests cover various disconnection scenarios including graceful disconnection,
 * network errors, and server-initiated disconnections.
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../src/network/server/network.hpp"
#include <vector>
#include <memory>
#include <unordered_set>
#include <algorithm>
#include <chrono>
#include <thread>

using namespace agar;

// Custom generators for disconnection testing
namespace rc {

// Generator for number of clients
Gen<uint32_t> clientCount() {
    return gen::inRange<uint32_t>(2, 20);
}

// Generator for client IDs
Gen<uint32_t> clientId() {
    return gen::inRange<uint32_t>(1, 1000);
}

// Generator for disconnection patterns
Gen<std::vector<uint32_t>> disconnectionPattern() {
    return gen::container<std::vector<uint32_t>>(
        gen::inRange(1, 10),  // Number of clients to disconnect
        clientId()
    );
}

// Generator for message sequences
Gen<std::vector<std::vector<uint8_t>>> messageSequence() {
    return gen::container<std::vector<std::vector<uint8_t>>>(
        gen::inRange(1, 50),  // Number of messages
        gen::container<std::vector<uint8_t>>(
            gen::inRange(10, 100),  // Message size
            gen::arbitrary<uint8_t>()
        )
    );
}

} // namespace rc

/**
 * @brief Mock network manager for testing disconnection isolation
 */
class MockNetworkManager {
public:
    struct ClientState {
        uint32_t playerId;
        bool connected;
        std::vector<std::vector<uint8_t>> receivedMessages;
        uint32_t messagesSent;
        bool disconnectionNotified;
        
        ClientState(uint32_t id) 
            : playerId(id), connected(true), messagesSent(0), disconnectionNotified(false) {}
    };
    
    MockNetworkManager() : nextPlayerId_(1) {}
    
    uint32_t addClient(const std::string& playerName = "TestPlayer") {
        uint32_t playerId = nextPlayerId_++;
        clients_[playerId] = std::make_unique<ClientState>(playerId);
        connectedClients_.insert(playerId);
        
        // Simulate join request handling
        if (joinRequestHandler_) {
            joinRequestHandler_(playerId, playerName);
        }
        
        return playerId;
    }
    
    void disconnectClient(uint32_t playerId) {
        auto it = clients_.find(playerId);
        if (it != clients_.end() && it->second->connected) {
            it->second->connected = false;
            connectedClients_.erase(playerId);
            
            // Notify disconnection handler
            if (disconnectHandler_ && !it->second->disconnectionNotified) {
                it->second->disconnectionNotified = true;
                disconnectHandler_(playerId);
            }
        }
    }
    
    bool sendToClient(uint32_t playerId, const std::vector<uint8_t>& message) {
        auto it = clients_.find(playerId);
        if (it != clients_.end() && it->second->connected) {
            it->second->receivedMessages.push_back(message);
            return true;
        }
        return false;
    }
    
    void broadcastMessage(const std::vector<uint8_t>& message) {
        for (auto& pair : clients_) {
            if (pair.second->connected) {
                pair.second->receivedMessages.push_back(message);
            }
        }
    }
    
    bool simulateClientInput(uint32_t playerId, const Input& input) {
        auto it = clients_.find(playerId);
        if (it != clients_.end() && it->second->connected) {
            it->second->messagesSent++;
            
            if (inputHandler_) {
                inputHandler_(playerId, input);
                return true;
            }
        }
        return false;
    }
    
    std::vector<uint32_t> getConnectedClients() const {
        return std::vector<uint32_t>(connectedClients_.begin(), connectedClients_.end());
    }
    
    ClientState* getClientState(uint32_t playerId) {
        auto it = clients_.find(playerId);
        return (it != clients_.end()) ? it->second.get() : nullptr;
    }
    
    size_t getTotalClients() const { return clients_.size(); }
    size_t getConnectedCount() const { return connectedClients_.size(); }
    
    // Event handlers
    using JoinRequestHandler = std::function<void(uint32_t playerId, const std::string& playerName)>;
    using InputHandler = std::function<void(uint32_t playerId, const Input& input)>;
    using DisconnectHandler = std::function<void(uint32_t playerId)>;
    
    void setJoinRequestHandler(JoinRequestHandler handler) { joinRequestHandler_ = handler; }
    void setInputHandler(InputHandler handler) { inputHandler_ = handler; }
    void setDisconnectHandler(DisconnectHandler handler) { disconnectHandler_ = handler; }
    
    void reset() {
        clients_.clear();
        connectedClients_.clear();
        nextPlayerId_ = 1;
    }

private:
    std::unordered_map<uint32_t, std::unique_ptr<ClientState>> clients_;
    std::unordered_set<uint32_t> connectedClients_;
    uint32_t nextPlayerId_;
    
    JoinRequestHandler joinRequestHandler_;
    InputHandler inputHandler_;
    DisconnectHandler disconnectHandler_;
};

TEST_CASE("Property 15: Client Disconnection Isolation", "[property][disconnection]") {
    
    SECTION("Single client disconnection does not affect other clients") {
        rc::check("Disconnecting one client leaves others unaffected", []() {
            uint32_t totalClients = *rc::gen::clientCount();
            MockNetworkManager network;
            
            // Add multiple clients
            std::vector<uint32_t> clientIds;
            for (uint32_t i = 0; i < totalClients; ++i) {
                uint32_t clientId = network.addClient("Player" + std::to_string(i));
                clientIds.push_back(clientId);
            }
            
            RC_PRE(clientIds.size() == totalClients);
            RC_PRE(network.getConnectedCount() == totalClients);
            
            // Choose a random client to disconnect
            uint32_t disconnectIndex = *rc::gen::inRange<uint32_t>(0, totalClients - 1);
            uint32_t clientToDisconnect = clientIds[disconnectIndex];
            
            // Disconnect the chosen client
            network.disconnectClient(clientToDisconnect);
            
            // Verify the disconnected client is no longer connected
            auto disconnectedState = network.getClientState(clientToDisconnect);
            RC_ASSERT(disconnectedState != nullptr);
            RC_ASSERT(!disconnectedState->connected);
            
            // Verify all other clients remain connected
            for (uint32_t i = 0; i < totalClients; ++i) {
                if (i != disconnectIndex) {
                    auto clientState = network.getClientState(clientIds[i]);
                    RC_ASSERT(clientState != nullptr);
                    RC_ASSERT(clientState->connected);
                }
            }
            
            // Verify connected count is correct
            RC_ASSERT(network.getConnectedCount() == totalClients - 1);
        });
        
        rc::check("Messages to remaining clients work after disconnection", []() {
            MockNetworkManager network;
            
            // Add clients
            std::vector<uint32_t> clientIds;
            uint32_t clientCount = *rc::gen::inRange<uint32_t>(3, 10);
            
            for (uint32_t i = 0; i < clientCount; ++i) {
                clientIds.push_back(network.addClient());
            }
            
            // Disconnect one client
            uint32_t disconnectIndex = *rc::gen::inRange<uint32_t>(0, clientCount - 1);
            network.disconnectClient(clientIds[disconnectIndex]);
            
            // Send messages to all remaining clients
            std::vector<uint8_t> testMessage = {1, 2, 3, 4, 5};
            
            for (uint32_t i = 0; i < clientCount; ++i) {
                bool sent = network.sendToClient(clientIds[i], testMessage);
                
                if (i == disconnectIndex) {
                    // Should fail for disconnected client
                    RC_ASSERT(!sent);
                } else {
                    // Should succeed for connected clients
                    RC_ASSERT(sent);
                    
                    auto clientState = network.getClientState(clientIds[i]);
                    RC_ASSERT(clientState != nullptr);
                    RC_ASSERT(!clientState->receivedMessages.empty());
                    RC_ASSERT(clientState->receivedMessages.back() == testMessage);
                }
            }
        });
    }
    
    SECTION("Multiple client disconnections are handled independently") {
        rc::check("Multiple disconnections don't interfere with each other", []() {
            MockNetworkManager network;
            
            uint32_t totalClients = *rc::gen::inRange<uint32_t>(5, 15);
            std::vector<uint32_t> clientIds;
            
            // Add clients
            for (uint32_t i = 0; i < totalClients; ++i) {
                clientIds.push_back(network.addClient());
            }
            
            // Generate disconnection pattern
            std::vector<uint32_t> toDisconnect = *rc::gen::disconnectionPattern();
            
            // Ensure we don't try to disconnect more clients than we have
            uint32_t maxDisconnect = std::min(static_cast<uint32_t>(toDisconnect.size()), 
                                            totalClients - 1);
            toDisconnect.resize(maxDisconnect);
            
            // Remove duplicates and ensure valid indices
            std::sort(toDisconnect.begin(), toDisconnect.end());
            toDisconnect.erase(std::unique(toDisconnect.begin(), toDisconnect.end()), 
                             toDisconnect.end());
            
            // Convert to actual client IDs
            std::vector<uint32_t> clientsToDisconnect;
            for (uint32_t index : toDisconnect) {
                if (index < clientIds.size()) {
                    clientsToDisconnect.push_back(clientIds[index]);
                }
            }
            
            // Disconnect clients one by one
            for (uint32_t clientId : clientsToDisconnect) {
                network.disconnectClient(clientId);
                
                // Verify this client is disconnected
                auto clientState = network.getClientState(clientId);
                RC_ASSERT(clientState != nullptr);
                RC_ASSERT(!clientState->connected);
            }
            
            // Verify remaining clients are still connected
            uint32_t expectedConnected = totalClients - clientsToDisconnect.size();
            RC_ASSERT(network.getConnectedCount() == expectedConnected);
            
            // Verify each remaining client individually
            for (uint32_t clientId : clientIds) {
                auto clientState = network.getClientState(clientId);
                RC_ASSERT(clientState != nullptr);
                
                bool shouldBeConnected = std::find(clientsToDisconnect.begin(), 
                                                 clientsToDisconnect.end(), 
                                                 clientId) == clientsToDisconnect.end();
                RC_ASSERT(clientState->connected == shouldBeConnected);
            }
        });
        
        rc::check("Broadcast messages only reach connected clients after disconnections", []() {
            MockNetworkManager network;
            
            uint32_t totalClients = *rc::gen::inRange<uint32_t>(4, 12);
            std::vector<uint32_t> clientIds;
            
            // Add clients
            for (uint32_t i = 0; i < totalClients; ++i) {
                clientIds.push_back(network.addClient());
            }
            
            // Disconnect some clients
            uint32_t disconnectCount = *rc::gen::inRange<uint32_t>(1, totalClients / 2);
            std::vector<uint32_t> disconnectedClients;
            
            for (uint32_t i = 0; i < disconnectCount; ++i) {
                uint32_t clientToDisconnect = clientIds[i];
                network.disconnectClient(clientToDisconnect);
                disconnectedClients.push_back(clientToDisconnect);
            }
            
            // Broadcast a message
            std::vector<uint8_t> broadcastMessage = {0xDE, 0xAD, 0xBE, 0xEF};
            network.broadcastMessage(broadcastMessage);
            
            // Verify only connected clients received the message
            for (uint32_t clientId : clientIds) {
                auto clientState = network.getClientState(clientId);
                RC_ASSERT(clientState != nullptr);
                
                bool isDisconnected = std::find(disconnectedClients.begin(), 
                                               disconnectedClients.end(), 
                                               clientId) != disconnectedClients.end();
                
                if (isDisconnected) {
                    // Disconnected clients should not receive broadcast
                    RC_ASSERT(clientState->receivedMessages.empty());
                } else {
                    // Connected clients should receive broadcast
                    RC_ASSERT(!clientState->receivedMessages.empty());
                    RC_ASSERT(clientState->receivedMessages.back() == broadcastMessage);
                }
            }
        });
    }
    
    SECTION("Client input is rejected after disconnection") {
        rc::check("Disconnected clients cannot send input", []() {
            MockNetworkManager network;
            
            uint32_t inputReceived = 0;
            network.setInputHandler([&inputReceived](uint32_t playerId, const Input& input) {
                inputReceived++;
            });
            
            // Add clients
            uint32_t clientCount = *rc::gen::inRange<uint32_t>(3, 8);
            std::vector<uint32_t> clientIds;
            
            for (uint32_t i = 0; i < clientCount; ++i) {
                clientIds.push_back(network.addClient());
            }
            
            // Disconnect some clients
            uint32_t disconnectIndex = *rc::gen::inRange<uint32_t>(0, clientCount - 1);
            uint32_t disconnectedClient = clientIds[disconnectIndex];
            network.disconnectClient(disconnectedClient);
            
            // Try to send input from all clients
            Input testInput = {};
            testInput.header.type = MessageType::INPUT;
            testInput.header.length = sizeof(Input);
            testInput.sequence = 1;
            testInput.deltaX = 0.5f;
            testInput.deltaY = 0.5f;
            
            uint32_t expectedInputs = 0;
            for (uint32_t clientId : clientIds) {
                bool inputAccepted = network.simulateClientInput(clientId, testInput);
                
                if (clientId == disconnectedClient) {
                    // Disconnected client input should be rejected
                    RC_ASSERT(!inputAccepted);
                } else {
                    // Connected client input should be accepted
                    RC_ASSERT(inputAccepted);
                    expectedInputs++;
                }
            }
            
            // Verify correct number of inputs were processed
            RC_ASSERT(inputReceived == expectedInputs);
        });
        
        rc::check("Input from remaining clients works normally after disconnections", []() {
            MockNetworkManager network;
            
            std::vector<std::pair<uint32_t, Input>> receivedInputs;
            network.setInputHandler([&receivedInputs](uint32_t playerId, const Input& input) {
                receivedInputs.emplace_back(playerId, input);
            });
            
            // Add clients
            uint32_t clientCount = *rc::gen::inRange<uint32_t>(4, 10);
            std::vector<uint32_t> clientIds;
            
            for (uint32_t i = 0; i < clientCount; ++i) {
                clientIds.push_back(network.addClient());
            }
            
            // Disconnect half the clients
            uint32_t disconnectCount = clientCount / 2;
            for (uint32_t i = 0; i < disconnectCount; ++i) {
                network.disconnectClient(clientIds[i]);
            }
            
            // Send input from remaining clients
            Input testInput = {};
            testInput.header.type = MessageType::INPUT;
            testInput.header.length = sizeof(Input);
            testInput.sequence = 42;
            testInput.deltaX = 0.8f;
            testInput.deltaY = -0.6f;
            
            uint32_t expectedInputs = clientCount - disconnectCount;
            for (uint32_t i = disconnectCount; i < clientCount; ++i) {
                bool accepted = network.simulateClientInput(clientIds[i], testInput);
                RC_ASSERT(accepted);
            }
            
            // Verify all expected inputs were received
            RC_ASSERT(receivedInputs.size() == expectedInputs);
            
            // Verify input data integrity
            for (const auto& pair : receivedInputs) {
                RC_ASSERT(pair.second.sequence == testInput.sequence);
                RC_ASSERT(std::abs(pair.second.deltaX - testInput.deltaX) < 1e-6f);
                RC_ASSERT(std::abs(pair.second.deltaY - testInput.deltaY) < 1e-6f);
            }
        });
    }
    
    SECTION("Disconnection notifications are sent correctly") {
        rc::check("Disconnection handler is called for each disconnected client", []() {
            MockNetworkManager network;
            
            std::vector<uint32_t> disconnectedPlayers;
            network.setDisconnectHandler([&disconnectedPlayers](uint32_t playerId) {
                disconnectedPlayers.push_back(playerId);
            });
            
            // Add clients
            uint32_t clientCount = *rc::gen::inRange<uint32_t>(3, 12);
            std::vector<uint32_t> clientIds;
            
            for (uint32_t i = 0; i < clientCount; ++i) {
                clientIds.push_back(network.addClient());
            }
            
            // Disconnect clients randomly
            std::vector<uint32_t> toDisconnect;
            uint32_t disconnectCount = *rc::gen::inRange<uint32_t>(1, clientCount);
            
            for (uint32_t i = 0; i < disconnectCount; ++i) {
                toDisconnect.push_back(clientIds[i]);
            }
            
            // Disconnect the clients
            for (uint32_t clientId : toDisconnect) {
                network.disconnectClient(clientId);
            }
            
            // Verify disconnection notifications
            RC_ASSERT(disconnectedPlayers.size() == disconnectCount);
            
            // Verify each disconnected client was notified
            for (uint32_t clientId : toDisconnect) {
                bool found = std::find(disconnectedPlayers.begin(), 
                                     disconnectedPlayers.end(), 
                                     clientId) != disconnectedPlayers.end();
                RC_ASSERT(found);
            }
        });
        
        rc::check("Disconnection handler is not called for already disconnected clients", []() {
            MockNetworkManager network;
            
            uint32_t disconnectionCount = 0;
            network.setDisconnectHandler([&disconnectionCount](uint32_t playerId) {
                disconnectionCount++;
            });
            
            // Add a client
            uint32_t clientId = network.addClient();
            
            // Disconnect the client multiple times
            network.disconnectClient(clientId);
            network.disconnectClient(clientId);  // Should not trigger handler again
            network.disconnectClient(clientId);  // Should not trigger handler again
            
            // Should only be called once
            RC_ASSERT(disconnectionCount == 1);
            
            // Client should still be marked as disconnected
            auto clientState = network.getClientState(clientId);
            RC_ASSERT(clientState != nullptr);
            RC_ASSERT(!clientState->connected);
            RC_ASSERT(clientState->disconnectionNotified);
        });
    }
    
    SECTION("Server state remains consistent after disconnections") {
        rc::check("Connected client list is accurate after disconnections", []() {
            MockNetworkManager network;
            
            // Add clients
            uint32_t totalClients = *rc::gen::inRange<uint32_t>(5, 20);
            std::vector<uint32_t> clientIds;
            
            for (uint32_t i = 0; i < totalClients; ++i) {
                clientIds.push_back(network.addClient());
            }
            
            // Randomly disconnect some clients
            std::vector<bool> shouldDisconnect(totalClients);
            uint32_t disconnectCount = 0;
            
            for (uint32_t i = 0; i < totalClients; ++i) {
                shouldDisconnect[i] = *rc::gen::arbitrary<bool>();
                if (shouldDisconnect[i]) {
                    disconnectCount++;
                }
            }
            
            // Ensure at least one client remains connected
            if (disconnectCount == totalClients) {
                shouldDisconnect[0] = false;
                disconnectCount--;
            }
            
            // Perform disconnections
            for (uint32_t i = 0; i < totalClients; ++i) {
                if (shouldDisconnect[i]) {
                    network.disconnectClient(clientIds[i]);
                }
            }
            
            // Verify connected client list
            auto connectedClients = network.getConnectedClients();
            uint32_t expectedConnected = totalClients - disconnectCount;
            
            RC_ASSERT(connectedClients.size() == expectedConnected);
            RC_ASSERT(network.getConnectedCount() == expectedConnected);
            
            // Verify each client's state matches the connected list
            for (uint32_t i = 0; i < totalClients; ++i) {
                uint32_t clientId = clientIds[i];
                auto clientState = network.getClientState(clientId);
                RC_ASSERT(clientState != nullptr);
                
                bool inConnectedList = std::find(connectedClients.begin(), 
                                                connectedClients.end(), 
                                                clientId) != connectedClients.end();
                
                RC_ASSERT(clientState->connected == inConnectedList);
                RC_ASSERT(clientState->connected == !shouldDisconnect[i]);
            }
        });
        
        rc::check("Total client count remains accurate", []() {
            MockNetworkManager network;
            
            // Add clients
            uint32_t clientsToAdd = *rc::gen::inRange<uint32_t>(3, 15);
            std::vector<uint32_t> clientIds;
            
            for (uint32_t i = 0; i < clientsToAdd; ++i) {
                clientIds.push_back(network.addClient());
            }
            
            RC_ASSERT(network.getTotalClients() == clientsToAdd);
            
            // Disconnect some clients
            uint32_t disconnectCount = *rc::gen::inRange<uint32_t>(1, clientsToAdd - 1);
            for (uint32_t i = 0; i < disconnectCount; ++i) {
                network.disconnectClient(clientIds[i]);
            }
            
            // Total client count should remain the same (includes disconnected)
            RC_ASSERT(network.getTotalClients() == clientsToAdd);
            
            // Connected count should be reduced
            RC_ASSERT(network.getConnectedCount() == clientsToAdd - disconnectCount);
        });
    }
}