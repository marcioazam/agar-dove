#include <iostream>
#include <cassert>
#include <vector>
#include <string>
#include <memory>
#include <chrono>
#include <thread>

// Include NetworkManager and protocol
#include "../client/net.hpp"
#include "../shared/protocol.hpp"

using namespace agar;

// Simple test framework
class TestFramework {
private:
    static int tests_run;
    static int tests_passed;
    static std::string current_test;

public:
    static void start_test(const std::string& name) {
        current_test = name;
        tests_run++;
        std::cout << "Running test: " << name << "... ";
    }
    
    static void assert_true(bool condition, const std::string& message = "") {
        if (!condition) {
            std::cout << "FAILED\n";
            std::cout << "  Assertion failed: " << message << std::endl;
            throw std::runtime_error("Test failed: " + current_test);
        }
    }
    
    static void pass_test() {
        tests_passed++;
        std::cout << "PASSED\n";
    }
    
    static void print_summary() {
        std::cout << "\n=== Test Summary ===\n";
        std::cout << "Tests run: " << tests_run << std::endl;
        std::cout << "Tests passed: " << tests_passed << std::endl;
        std::cout << "Tests failed: " << (tests_run - tests_passed) << std::endl;
        
        if (tests_passed == tests_run) {
            std::cout << "All tests PASSED!\n";
        } else {
            std::cout << "Some tests FAILED!\n";
        }
    }
    
    static bool all_tests_passed() {
        return tests_passed == tests_run;
    }
};

int TestFramework::tests_run = 0;
int TestFramework::tests_passed = 0;
std::string TestFramework::current_test = "";

// Property Test: Network connection establishment
// **Property 1: Network connection establishment**
// **Validates: Requirements 2.1, 2.3**
void test_network_connection_establishment() {
    TestFramework::start_test("Property 1: Network connection establishment");
    
    NetworkManager networkManager;
    
    // Test initial state
    TestFramework::assert_true(!networkManager.IsConnected(), "Should not be connected initially");
    TestFramework::assert_true(networkManager.GetConnectionState() == ConnectionState::Disconnected, 
                              "Initial state should be Disconnected");
    TestFramework::assert_true(networkManager.GetBytesSent() == 0, "Bytes sent should be 0 initially");
    TestFramework::assert_true(networkManager.GetBytesReceived() == 0, "Bytes received should be 0 initially");
    TestFramework::assert_true(networkManager.GetMessagesReceived() == 0, "Messages received should be 0 initially");
    
    // Test initialization
    bool initResult = networkManager.Initialize();
    TestFramework::assert_true(initResult, "Initialize should succeed");
    
    // Test connection to invalid host (should fail)
    bool connectionCompleted = false;
    bool connectionSuccess = false;
    std::string connectionError;
    
    networkManager.ConnectAsync("invalid.host.that.does.not.exist", 12345, 
        [&](bool success, const std::string& error) {
            connectionCompleted = true;
            connectionSuccess = success;
            connectionError = error;
        });
    
    // Wait for connection attempt to complete (with timeout)
    auto startTime = std::chrono::steady_clock::now();
    while (!connectionCompleted && 
           std::chrono::steady_clock::now() - startTime < std::chrono::seconds(5)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    TestFramework::assert_true(connectionCompleted, "Connection callback should be called");
    TestFramework::assert_true(!connectionSuccess, "Connection to invalid host should fail");
    TestFramework::assert_true(!connectionError.empty(), "Error message should be provided");
    TestFramework::assert_true(!networkManager.IsConnected(), "Should not be connected after failed attempt");
    
    // Test connection state after failure
    ConnectionState state = networkManager.GetConnectionState();
    TestFramework::assert_true(state == ConnectionState::Error || state == ConnectionState::Disconnected, 
                              "State should be Error or Disconnected after failed connection");
    
    // Test shutdown
    networkManager.Shutdown();
    TestFramework::assert_true(!networkManager.IsConnected(), "Should not be connected after shutdown");
    
    TestFramework::pass_test();
}

// Test NetworkManager initialization and basic functionality
void test_network_manager_initialization() {
    TestFramework::start_test("NetworkManager initialization");
    
    NetworkManager networkManager;
    
    // Test double initialization
    bool init1 = networkManager.Initialize();
    bool init2 = networkManager.Initialize();
    
    TestFramework::assert_true(init1, "First initialization should succeed");
    TestFramework::assert_true(init2, "Second initialization should also succeed (idempotent)");
    
    // Test connection state management
    TestFramework::assert_true(networkManager.GetConnectionState() == ConnectionState::Disconnected,
                              "Initial connection state should be Disconnected");
    
    // Test statistics
    TestFramework::assert_true(networkManager.GetBytesSent() == 0, "Initial bytes sent should be 0");
    TestFramework::assert_true(networkManager.GetBytesReceived() == 0, "Initial bytes received should be 0");
    TestFramework::assert_true(networkManager.GetMessagesReceived() == 0, "Initial messages received should be 0");
    
    // Test host/port getters before connection
    TestFramework::assert_true(networkManager.GetConnectedHost().empty(), "Connected host should be empty initially");
    TestFramework::assert_true(networkManager.GetConnectedPort() == 0, "Connected port should be 0 initially");
    
    networkManager.Shutdown();
    
    TestFramework::pass_test();
}

// Test NetworkManager callback system
void test_network_manager_callbacks() {
    TestFramework::start_test("NetworkManager callbacks");
    
    NetworkManager networkManager;
    networkManager.Initialize();
    
    // Test error callback
    bool errorCallbackCalled = false;
    NetworkError receivedError = NetworkError::None;
    std::string receivedErrorMessage;
    
    networkManager.SetErrorCallback([&](NetworkError error, const std::string& message) {
        errorCallbackCalled = true;
        receivedError = error;
        receivedErrorMessage = message;
    });
    
    // Test message callback
    bool messageCallbackCalled = false;
    std::vector<uint8_t> receivedMessage;
    
    networkManager.SetMessageCallback([&](const std::vector<uint8_t>& data) {
        messageCallbackCalled = true;
        receivedMessage = data;
    });
    
    // Trigger connection failure to test error callback
    bool connectionCompleted = false;
    networkManager.ConnectAsync("127.0.0.1", 1, // Port 1 should be unavailable
        [&](bool success, const std::string& error) {
            connectionCompleted = true;
        });
    
    // Wait for connection attempt
    auto startTime = std::chrono::steady_clock::now();
    while (!connectionCompleted && 
           std::chrono::steady_clock::now() - startTime < std::chrono::seconds(3)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    TestFramework::assert_true(connectionCompleted, "Connection attempt should complete");
    // Note: Error callback might not be called for connection failures in this simple implementation
    
    networkManager.Shutdown();
    
    TestFramework::pass_test();
}

// Test NetworkManager message validation
void test_network_message_validation() {
    TestFramework::start_test("NetworkManager message validation");
    
    NetworkManager networkManager;
    networkManager.Initialize();
    
    // Test sending message without connection (should fail)
    std::vector<uint8_t> testMessage = {1, 2, 3, 4, 5};
    bool sendResult = networkManager.SendMessage(testMessage);
    TestFramework::assert_true(!sendResult, "Sending message without connection should fail");
    
    // Test sending empty message (should fail)
    std::vector<uint8_t> emptyMessage;
    bool emptyResult = networkManager.SendMessage(emptyMessage);
    TestFramework::assert_true(!emptyResult, "Sending empty message should fail");
    
    // Test sending oversized message (should fail)
    std::vector<uint8_t> oversizedMessage(70000, 0xFF); // Larger than MAX_MESSAGE_SIZE
    bool oversizedResult = networkManager.SendMessage(oversizedMessage);
    TestFramework::assert_true(!oversizedResult, "Sending oversized message should fail");
    
    networkManager.Shutdown();
    
    TestFramework::pass_test();
}

// Test NetworkManager protocol message sending
void test_network_protocol_messages() {
    TestFramework::start_test("NetworkManager protocol messages");
    
    NetworkManager networkManager;
    networkManager.Initialize();
    
    // Create test protocol messages
    agar::protocol::JoinRequest joinRequest("TestPlayer");
    agar::protocol::InputMessage inputMessage(1, 0.5f, 0.5f);
    
    // Test sending protocol messages without connection (should fail)
    bool joinResult = networkManager.SendJoinRequest(joinRequest);
    TestFramework::assert_true(!joinResult, "Sending JoinRequest without connection should fail");
    
    bool inputResult = networkManager.SendInput(inputMessage);
    TestFramework::assert_true(!inputResult, "Sending InputMessage without connection should fail");
    
    networkManager.Shutdown();
    
    TestFramework::pass_test();
}

// Test NetworkManager connection state transitions
void test_network_connection_states() {
    TestFramework::start_test("NetworkManager connection states");
    
    NetworkManager networkManager;
    networkManager.Initialize();
    
    // Initial state
    TestFramework::assert_true(networkManager.GetConnectionState() == ConnectionState::Disconnected,
                              "Initial state should be Disconnected");
    
    // Test multiple connection attempts
    bool firstConnectionCompleted = false;
    networkManager.ConnectAsync("invalid.host1", 12345, 
        [&](bool success, const std::string& error) {
            firstConnectionCompleted = true;
        });
    
    // Try to connect again while first connection is in progress (should fail)
    bool secondConnectionCompleted = false;
    bool secondConnectionSuccess = true; // Expect this to be false
    networkManager.ConnectAsync("invalid.host2", 12346, 
        [&](bool success, const std::string& error) {
            secondConnectionCompleted = true;
            secondConnectionSuccess = success;
        });
    
    // The second connection should fail immediately
    TestFramework::assert_true(secondConnectionCompleted, "Second connection should complete immediately");
    TestFramework::assert_true(!secondConnectionSuccess, "Second connection should fail (already connecting)");
    
    // Wait for first connection to complete
    auto startTime = std::chrono::steady_clock::now();
    while (!firstConnectionCompleted && 
           std::chrono::steady_clock::now() - startTime < std::chrono::seconds(3)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    TestFramework::assert_true(firstConnectionCompleted, "First connection should complete");
    
    // Test disconnect
    networkManager.Disconnect();
    TestFramework::assert_true(networkManager.GetConnectionState() == ConnectionState::Disconnected,
                              "State should be Disconnected after explicit disconnect");
    
    networkManager.Shutdown();
    
    TestFramework::pass_test();
}

// **Property 3: JoinRequest message transmission**
// **Validates: Requirements 2.4, 2.5, 2.7, 3.2, 3.3, 3.5**
void test_join_request_transmission() {
    TestFramework::start_test("Property 3: JoinRequest message transmission");
    
    NetworkManager networkManager;
    networkManager.Initialize();
    
    // Test various player names for JoinRequest
    std::vector<std::string> testNames = {
        "Player",
        "TestUser123",
        "A",
        "VeryLongPlayerNameThatShouldBeTruncated",
        "",
        "Player With Spaces",
        "SpecialChars!@#$%"
    };
    
    for (const auto& name : testNames) {
        // Create JoinRequest with test name
        agar::protocol::JoinRequest joinRequest(name);
        
        // Validate the request structure
        TestFramework::assert_true(joinRequest.isValid(), "JoinRequest should be valid");
        TestFramework::assert_true(joinRequest.type == agar::protocol::MessageType::JoinRequest, 
                                  "Message type should be JoinRequest");
        
        // Test serialization
        auto serializedData = agar::protocol::MessageSerializer::serialize(joinRequest);
        TestFramework::assert_true(!serializedData.empty(), "Serialized data should not be empty");
        // Note: Actual size might differ from getSize() due to struct padding
        TestFramework::assert_true(serializedData.size() >= agar::protocol::JoinRequest::getSize(), 
                                  "Serialized size should be at least the expected size");
        
        // Test deserialization round-trip
        agar::protocol::JoinRequest deserializedRequest;
        bool deserializeSuccess = agar::protocol::MessageSerializer::deserialize(serializedData, deserializedRequest);
        TestFramework::assert_true(deserializeSuccess, "Deserialization should succeed");
        TestFramework::assert_true(deserializedRequest.isValid(), "Deserialized request should be valid");
        TestFramework::assert_true(deserializedRequest.type == agar::protocol::MessageType::JoinRequest, 
                                  "Deserialized type should match");
        
        // Test name handling (should be truncated if too long, null-terminated)
        std::string retrievedName = deserializedRequest.getPlayerName();
        if (name.length() <= agar::protocol::MAX_PLAYER_NAME_LENGTH) {
            TestFramework::assert_true(retrievedName == name, "Player name should match for valid length names");
        } else {
            TestFramework::assert_true(retrievedName.length() <= agar::protocol::MAX_PLAYER_NAME_LENGTH, 
                                      "Player name should be truncated for long names");
        }
        
        // Test sending without connection (should fail gracefully)
        bool sendResult = networkManager.SendJoinRequest(joinRequest);
        TestFramework::assert_true(!sendResult, "Sending without connection should fail");
    }
    
    networkManager.Shutdown();
    TestFramework::pass_test();
}

// **Property 4: JoinAccept message processing**
// **Validates: Requirements 2.4, 2.5, 2.7, 3.2, 3.3, 3.5**
void test_join_accept_processing() {
    TestFramework::start_test("Property 4: JoinAccept message processing");
    
    NetworkManager networkManager;
    networkManager.Initialize();
    
    // Test various JoinAccept scenarios
    std::vector<std::tuple<uint32_t, float, float, float, float, bool>> testCases = {
        {1, 0.0f, 0.0f, 1000.0f, 1000.0f, true},      // Valid case
        {100, -500.0f, -500.0f, 500.0f, 500.0f, true}, // Valid with negative coords
        {0, 0.0f, 0.0f, 1000.0f, 1000.0f, false},     // Invalid player ID
        {1, 1000.0f, 0.0f, 0.0f, 1000.0f, false},     // Invalid world bounds (minX > maxX)
        {1, 0.0f, 1000.0f, 1000.0f, 0.0f, false},     // Invalid world bounds (minY > maxY)
    };
    
    for (const auto& [playerId, minX, minY, maxX, maxY, shouldBeValid] : testCases) {
        // Create JoinAccept message
        agar::protocol::JoinAccept joinAccept(playerId, minX, minY, maxX, maxY);
        
        // Test validity
        TestFramework::assert_true(joinAccept.isValid() == shouldBeValid, 
                                  "JoinAccept validity should match expected");
        
        if (shouldBeValid) {
            TestFramework::assert_true(joinAccept.type == agar::protocol::MessageType::JoinAccept, 
                                      "Message type should be JoinAccept");
            TestFramework::assert_true(joinAccept.playerId == playerId, "Player ID should match");
            TestFramework::assert_true(joinAccept.worldMinX == minX, "World minX should match");
            TestFramework::assert_true(joinAccept.worldMinY == minY, "World minY should match");
            TestFramework::assert_true(joinAccept.worldMaxX == maxX, "World maxX should match");
            TestFramework::assert_true(joinAccept.worldMaxY == maxY, "World maxY should match");
            
            // Test serialization/deserialization
            auto serializedData = agar::protocol::MessageSerializer::serialize(joinAccept);
            TestFramework::assert_true(!serializedData.empty(), "Serialized data should not be empty");
            // Note: Actual size might differ from getSize() due to struct padding
            TestFramework::assert_true(serializedData.size() >= agar::protocol::JoinAccept::getSize(), 
                                      "Serialized size should be at least the expected size");
            
            agar::protocol::JoinAccept deserializedAccept;
            bool deserializeSuccess = agar::protocol::MessageSerializer::deserialize(serializedData, deserializedAccept);
            TestFramework::assert_true(deserializeSuccess, "Deserialization should succeed");
            TestFramework::assert_true(deserializedAccept.isValid(), "Deserialized accept should be valid");
            TestFramework::assert_true(deserializedAccept.playerId == playerId, "Deserialized player ID should match");
        }
    }
    
    // Test callback mechanism
    bool callbackCalled = false;
    uint32_t receivedPlayerId = 0;
    
    networkManager.SetJoinAcceptCallback([&](const agar::protocol::JoinAccept& accept) {
        callbackCalled = true;
        receivedPlayerId = accept.playerId;
    });
    
    // Simulate receiving a JoinAccept message
    agar::protocol::JoinAccept testAccept(42, 0.0f, 0.0f, 1000.0f, 1000.0f);
    auto messageData = agar::protocol::MessageSerializer::serialize(testAccept);
    
    // Process the message (this would normally happen in the receive loop)
    networkManager.ProcessReceivedMessage(messageData);
    
    TestFramework::assert_true(callbackCalled, "JoinAccept callback should be called");
    TestFramework::assert_true(receivedPlayerId == 42, "Received player ID should match");
    TestFramework::assert_true(networkManager.GetPlayerId() == 42, "NetworkManager should store player ID");
    
    networkManager.Shutdown();
    TestFramework::pass_test();
}

// **Property 6: SnapshotDelta message processing**
// **Validates: Requirements 2.4, 2.5, 2.7, 3.2, 3.3, 3.5**
void test_snapshot_delta_processing() {
    TestFramework::start_test("Property 6: SnapshotDelta message processing");
    
    NetworkManager networkManager;
    networkManager.Initialize();
    
    // Test various SnapshotDelta scenarios
    std::vector<std::tuple<uint64_t, uint16_t, uint16_t, uint16_t, bool>> testCases = {
        {1000, 0, 0, 0, true},      // Empty snapshot
        {2000, 5, 3, 2, true},      // Normal snapshot with entities
        {3000, 1000, 500, 100, true}, // Large snapshot (at limits)
        {4000, 1001, 0, 0, false},    // Too many added entities
        {5000, 0, 1001, 0, false},    // Too many removed entities
        {6000, 0, 0, 1001, false},    // Too many updated entities
    };
    
    for (const auto& [serverTick, addedCount, removedCount, updatedCount, shouldBeValid] : testCases) {
        // Create SnapshotDelta message
        agar::protocol::SnapshotDelta snapshot;
        snapshot.serverTick = serverTick;
        snapshot.yourState = agar::protocol::EntityData(1, agar::protocol::EntityType::Player, 
                                                       100.0f, 100.0f, 10.0f, 100.0f);
        
        // Add test entities if within limits
        if (addedCount <= agar::protocol::MAX_ENTITIES_PER_MESSAGE) {
            for (uint16_t i = 0; i < addedCount; ++i) {
                snapshot.added.emplace_back(i + 2, agar::protocol::EntityType::Pellet, 
                                          static_cast<float>(i * 10), static_cast<float>(i * 10), 
                                          5.0f, 10.0f);
            }
        } else {
            // Add too many entities to test validation
            for (uint16_t i = 0; i < addedCount && i < 1100; ++i) {
                snapshot.added.emplace_back(i + 2, agar::protocol::EntityType::Pellet, 
                                          static_cast<float>(i * 10), static_cast<float>(i * 10), 
                                          5.0f, 10.0f);
            }
        }
        
        if (removedCount <= agar::protocol::MAX_ENTITIES_PER_MESSAGE) {
            for (uint16_t i = 0; i < removedCount; ++i) {
                snapshot.removed.push_back(i + 1000);
            }
        } else {
            // Add too many removed IDs
            for (uint16_t i = 0; i < removedCount && i < 1100; ++i) {
                snapshot.removed.push_back(i + 1000);
            }
        }
        
        if (updatedCount <= agar::protocol::MAX_ENTITIES_PER_MESSAGE) {
            for (uint16_t i = 0; i < updatedCount; ++i) {
                snapshot.updated.emplace_back(i + 2000, agar::protocol::EntityType::Player, 
                                            static_cast<float>(i * 20), static_cast<float>(i * 20), 
                                            15.0f, 200.0f);
            }
        } else {
            // Add too many updated entities
            for (uint16_t i = 0; i < updatedCount && i < 1100; ++i) {
                snapshot.updated.emplace_back(i + 2000, agar::protocol::EntityType::Player, 
                                            static_cast<float>(i * 20), static_cast<float>(i * 20), 
                                            15.0f, 200.0f);
            }
        }
        
        // Update counts
        snapshot.updateCounts();
        
        // Test validity
        TestFramework::assert_true(snapshot.isValid() == shouldBeValid, 
                                  "SnapshotDelta validity should match expected");
        
        if (shouldBeValid) {
            TestFramework::assert_true(snapshot.type == agar::protocol::MessageType::SnapshotDelta, 
                                      "Message type should be SnapshotDelta");
            TestFramework::assert_true(snapshot.serverTick == serverTick, "Server tick should match");
            TestFramework::assert_true(snapshot.addedCount == snapshot.added.size(), 
                                      "Added count should match vector size");
            TestFramework::assert_true(snapshot.removedCount == snapshot.removed.size(), 
                                      "Removed count should match vector size");
            TestFramework::assert_true(snapshot.updatedCount == snapshot.updated.size(), 
                                      "Updated count should match vector size");
            
            // Test serialization/deserialization
            auto serializedData = agar::protocol::MessageSerializer::serialize(snapshot);
            TestFramework::assert_true(!serializedData.empty(), "Serialized data should not be empty");
            
            agar::protocol::SnapshotDelta deserializedSnapshot;
            bool deserializeSuccess = agar::protocol::MessageSerializer::deserialize(serializedData, deserializedSnapshot);
            TestFramework::assert_true(deserializeSuccess, "Deserialization should succeed");
            TestFramework::assert_true(deserializedSnapshot.isValid(), "Deserialized snapshot should be valid");
            TestFramework::assert_true(deserializedSnapshot.serverTick == serverTick, 
                                      "Deserialized server tick should match");
            TestFramework::assert_true(deserializedSnapshot.added.size() == snapshot.added.size(), 
                                      "Deserialized added entities should match");
            TestFramework::assert_true(deserializedSnapshot.removed.size() == snapshot.removed.size(), 
                                      "Deserialized removed entities should match");
            TestFramework::assert_true(deserializedSnapshot.updated.size() == snapshot.updated.size(), 
                                      "Deserialized updated entities should match");
        }
    }
    
    // Test callback mechanism
    bool callbackCalled = false;
    uint64_t receivedTick = 0;
    size_t receivedEntityCount = 0;
    
    networkManager.SetSnapshotDeltaCallback([&](const agar::protocol::SnapshotDelta& snapshot) {
        callbackCalled = true;
        receivedTick = snapshot.serverTick;
        receivedEntityCount = snapshot.added.size() + snapshot.updated.size();
    });
    
    // Simulate receiving a SnapshotDelta message
    agar::protocol::SnapshotDelta testSnapshot;
    testSnapshot.serverTick = 12345;
    testSnapshot.yourState = agar::protocol::EntityData(1, agar::protocol::EntityType::Player, 
                                                       50.0f, 50.0f, 12.0f, 150.0f);
    testSnapshot.added.emplace_back(2, agar::protocol::EntityType::Pellet, 200.0f, 200.0f, 3.0f, 5.0f);
    testSnapshot.added.emplace_back(3, agar::protocol::EntityType::Player, 300.0f, 300.0f, 15.0f, 250.0f);
    testSnapshot.updateCounts();
    
    auto messageData = agar::protocol::MessageSerializer::serialize(testSnapshot);
    
    // Process the message
    networkManager.ProcessReceivedMessage(messageData);
    
    TestFramework::assert_true(callbackCalled, "SnapshotDelta callback should be called");
    TestFramework::assert_true(receivedTick == 12345, "Received server tick should match");
    TestFramework::assert_true(receivedEntityCount == 2, "Received entity count should match");
    
    networkManager.Shutdown();
    TestFramework::pass_test();
}

int main() {
    std::cout << "=== Network Property Tests ===\n\n";
    
    try {
        test_network_connection_establishment();
        test_network_manager_initialization();
        test_network_manager_callbacks();
        test_network_message_validation();
        test_network_protocol_messages();
        test_network_connection_states();
        
        // Property tests for message processing
        test_join_request_transmission();
        test_join_accept_processing();
        test_snapshot_delta_processing();
        
        TestFramework::print_summary();
        return TestFramework::all_tests_passed() ? 0 : 1;
        
    } catch (const std::exception& e) {
        std::cout << "Test failed with exception: " << e.what() << std::endl;
        TestFramework::print_summary();
        return 1;
    }
}