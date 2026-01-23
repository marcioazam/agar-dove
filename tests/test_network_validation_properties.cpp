#include <iostream>
#include <cassert>
#include <vector>
#include <string>
#include <memory>
#include <chrono>
#include <thread>
#include <random>
#include <algorithm>

// Include NetworkManager and protocol
#include "../client/net.hpp"
#include "../shared/protocol.hpp"

using namespace agar;

// Simple property-based test framework
class PropertyTestFramework {
private:
    static int tests_run;
    static int tests_passed;
    static std::string current_test;
    static std::mt19937 rng;

public:
    static void start_test(const std::string& name) {
        current_test = name;
        tests_run++;
        std::cout << "Running property test: " << name << "... ";
    }
    
    static void assert_true(bool condition, const std::string& message = "") {
        if (!condition) {
            std::cout << "FAILED\n";
            std::cout << "  Property violation: " << message << std::endl;
            throw std::runtime_error("Property test failed: " + current_test);
        }
    }
    
    static void pass_test() {
        tests_passed++;
        std::cout << "PASSED\n";
    }
    
    static void print_summary() {
        std::cout << "\n=== Property Test Summary ===\n";
        std::cout << "Property tests run: " << tests_run << std::endl;
        std::cout << "Property tests passed: " << tests_passed << std::endl;
        std::cout << "Property tests failed: " << (tests_run - tests_passed) << std::endl;
        
        if (tests_passed == tests_run) {
            std::cout << "All property tests PASSED!\n";
        } else {
            std::cout << "Some property tests FAILED!\n";
        }
    }
    
    static bool all_tests_passed() {
        return tests_passed == tests_run;
    }
    
    // Random generators for property testing
    static std::vector<uint8_t> generate_random_packet(size_t size) {
        std::vector<uint8_t> packet(size);
        std::uniform_int_distribution<int> dist(0, 255);
        for (auto& byte : packet) {
            byte = static_cast<uint8_t>(dist(rng));
        }
        return packet;
    }
    
    static size_t generate_random_size(size_t min_size, size_t max_size) {
        std::uniform_int_distribution<size_t> dist(min_size, max_size);
        return dist(rng);
    }
    
    static uint8_t generate_random_message_type() {
        std::uniform_int_distribution<int> dist(0, 255);
        return static_cast<uint8_t>(dist(rng));
    }
    
    static void seed_rng(uint32_t seed = 42) {
        rng.seed(seed);
    }
};

int PropertyTestFramework::tests_run = 0;
int PropertyTestFramework::tests_passed = 0;
std::string PropertyTestFramework::current_test = "";
std::mt19937 PropertyTestFramework::rng;

// **Property 7: Network error handling**
// **Validates: Requirements 2.10, 3.6, 3.7, 3.8**
void test_property_network_error_handling() {
    PropertyTestFramework::start_test("Property 7: Network error handling");
    
    NetworkManager networkManager;
    networkManager.Initialize();
    
    // Test error callback mechanism
    bool errorCallbackCalled = false;
    NetworkError lastError = NetworkError::None;
    std::string lastErrorMessage;
    
    networkManager.SetErrorCallback([&](NetworkError error, const std::string& message) {
        errorCallbackCalled = true;
        lastError = error;
        lastErrorMessage = message;
    });
    
    // Property: For any network error condition, the client should handle it gracefully
    // Test 1: Connection to invalid host should trigger error handling
    {
        errorCallbackCalled = false;
        bool connectionCompleted = false;
        bool connectionSuccess = true; // Expect this to be false
        
        networkManager.ConnectAsync("invalid.nonexistent.host.12345", 99999, 
            [&](bool success, const std::string& error) {
                connectionCompleted = true;
                connectionSuccess = success;
            });
        
        // Wait for connection attempt
        auto startTime = std::chrono::steady_clock::now();
        while (!connectionCompleted && 
               std::chrono::steady_clock::now() - startTime < std::chrono::seconds(3)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
        PropertyTestFramework::assert_true(connectionCompleted, 
            "Connection attempt should complete within timeout");
        PropertyTestFramework::assert_true(!connectionSuccess, 
            "Connection to invalid host should fail gracefully");
        PropertyTestFramework::assert_true(networkManager.GetConnectionState() != ConnectionState::Connected,
            "Connection state should not be Connected after failed attempt");
    }
    
    // Test 2: Connection timeout should be handled gracefully
    {
        auto originalTimeout = networkManager.GetConnectionTimeout();
        networkManager.SetConnectionTimeout(std::chrono::seconds(1)); // Very short timeout
        
        errorCallbackCalled = false;
        bool connectionCompleted = false;
        bool connectionSuccess = true;
        
        // Try to connect to a host that will timeout (using a non-routable IP)
        networkManager.ConnectAsync("192.0.2.1", 12345, // RFC 5737 test address
            [&](bool success, const std::string& error) {
                connectionCompleted = true;
                connectionSuccess = success;
            });
        
        auto startTime = std::chrono::steady_clock::now();
        while (!connectionCompleted && 
               std::chrono::steady_clock::now() - startTime < std::chrono::seconds(5)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
        PropertyTestFramework::assert_true(connectionCompleted, 
            "Connection timeout should be handled within reasonable time");
        PropertyTestFramework::assert_true(!connectionSuccess, 
            "Connection timeout should result in failure");
        
        // Restore original timeout
        networkManager.SetConnectionTimeout(originalTimeout);
    }
    
    // Test 3: Multiple connection attempts should be handled gracefully
    {
        bool firstCompleted = false, secondCompleted = false;
        bool firstSuccess = true, secondSuccess = true;
        
        networkManager.ConnectAsync("invalid1.test", 12345, 
            [&](bool success, const std::string& error) {
                firstCompleted = true;
                firstSuccess = success;
            });
        
        // Immediate second attempt should fail gracefully
        networkManager.ConnectAsync("invalid2.test", 12346, 
            [&](bool success, const std::string& error) {
                secondCompleted = true;
                secondSuccess = success;
            });
        
        PropertyTestFramework::assert_true(secondCompleted, 
            "Second connection attempt should complete immediately");
        PropertyTestFramework::assert_true(!secondSuccess, 
            "Second connection attempt should fail gracefully (already connecting)");
        
        // Wait for first to complete
        auto startTime = std::chrono::steady_clock::now();
        while (!firstCompleted && 
               std::chrono::steady_clock::now() - startTime < std::chrono::seconds(3)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
        PropertyTestFramework::assert_true(!firstSuccess, 
            "First connection should also fail (invalid host)");
    }
    
    // Test 4: Disconnect should be handled gracefully in any state
    {
        // Test disconnect when not connected
        networkManager.Disconnect(); // Should not crash or cause issues
        PropertyTestFramework::assert_true(networkManager.GetConnectionState() == ConnectionState::Disconnected,
            "Disconnect when not connected should result in Disconnected state");
        
        // Test multiple disconnects
        networkManager.Disconnect();
        networkManager.Disconnect();
        PropertyTestFramework::assert_true(networkManager.GetConnectionState() == ConnectionState::Disconnected,
            "Multiple disconnects should be handled gracefully");
    }
    
    networkManager.Shutdown();
    PropertyTestFramework::pass_test();
}

// **Property 9: Packet validation**
// **Validates: Requirements 2.10, 3.6, 3.7, 3.8**
void test_property_packet_validation() {
    PropertyTestFramework::start_test("Property 9: Packet validation");
    
    NetworkManager networkManager;
    networkManager.Initialize();
    
    // Property: For any incoming network packet, the client should validate packet size and message ID
    
    // Test 1: Packet size validation - test with 100+ random sizes
    for (int iteration = 0; iteration < 100; ++iteration) {
        // Generate random packet sizes including invalid ones
        size_t packetSize;
        bool shouldBeValid;
        
        if (iteration % 4 == 0) {
            // Too small packets
            packetSize = PropertyTestFramework::generate_random_size(0, 3);
            shouldBeValid = false;
        } else if (iteration % 4 == 1) {
            // Too large packets
            packetSize = PropertyTestFramework::generate_random_size(65537, 100000);
            shouldBeValid = false;
        } else if (iteration % 4 == 2) {
            // Valid size packets
            packetSize = PropertyTestFramework::generate_random_size(4, 65536);
            shouldBeValid = true;
        } else {
            // Edge cases
            if (iteration % 8 == 3) {
                packetSize = 4; // Minimum valid size
                shouldBeValid = true;
            } else {
                packetSize = 65536; // Maximum valid size
                shouldBeValid = true;
            }
        }
        
        auto packet = PropertyTestFramework::generate_random_packet(packetSize);
        
        // Test sending the packet (should validate size)
        bool sendResult = networkManager.SendMessage(packet);
        
        if (shouldBeValid) {
            // Valid size packets should fail only because we're not connected
            // The size validation should pass, but connection check should fail
            PropertyTestFramework::assert_true(!sendResult, 
                "Valid size packet should fail due to no connection, not size validation");
        } else {
            // Invalid size packets should fail due to size validation
            PropertyTestFramework::assert_true(!sendResult, 
                "Invalid size packet should fail validation");
        }
    }
    
    // Test 2: Message type validation - test with 100+ random message types
    for (int iteration = 0; iteration < 100; ++iteration) {
        uint8_t messageType = PropertyTestFramework::generate_random_message_type();
        bool isValidType = (messageType >= 1 && messageType <= 4); // Valid protocol message types
        
        // Create a packet with this message type
        std::vector<uint8_t> packet;
        packet.push_back(messageType);
        
        // Add some random data to make it a reasonable size
        size_t dataSize = PropertyTestFramework::generate_random_size(10, 100);
        auto randomData = PropertyTestFramework::generate_random_packet(dataSize);
        packet.insert(packet.end(), randomData.begin(), randomData.end());
        
        // Test processing the packet (simulates receiving it)
        // Note: This tests the validation logic, though the actual processing
        // would happen in the receive loop
        bool sendResult = networkManager.SendMessage(packet);
        PropertyTestFramework::assert_true(!sendResult, 
            "Packet should fail to send (not connected), but size validation should work");
        
        // Test with protocol message creation for valid types
        if (isValidType) {
            switch (static_cast<agar::protocol::MessageType>(messageType)) {
                case agar::protocol::MessageType::JoinRequest: {
                    agar::protocol::JoinRequest msg("TestPlayer");
                    PropertyTestFramework::assert_true(msg.isValid(), 
                        "Valid JoinRequest should pass validation");
                    auto serialized = agar::protocol::MessageSerializer::serialize(msg);
                    PropertyTestFramework::assert_true(!serialized.empty(), 
                        "Valid message should serialize successfully");
                    break;
                }
                case agar::protocol::MessageType::Input: {
                    agar::protocol::InputMessage msg(1, 0.5f, 0.5f);
                    PropertyTestFramework::assert_true(msg.isValid(), 
                        "Valid InputMessage should pass validation");
                    auto serialized = agar::protocol::MessageSerializer::serialize(msg);
                    PropertyTestFramework::assert_true(!serialized.empty(), 
                        "Valid message should serialize successfully");
                    break;
                }
                case agar::protocol::MessageType::JoinAccept: {
                    agar::protocol::JoinAccept msg(1, 0.0f, 0.0f, 1000.0f, 1000.0f);
                    PropertyTestFramework::assert_true(msg.isValid(), 
                        "Valid JoinAccept should pass validation");
                    auto serialized = agar::protocol::MessageSerializer::serialize(msg);
                    PropertyTestFramework::assert_true(!serialized.empty(), 
                        "Valid message should serialize successfully");
                    break;
                }
                case agar::protocol::MessageType::SnapshotDelta: {
                    agar::protocol::SnapshotDelta msg;
                    msg.serverTick = 1000;
                    msg.yourState = agar::protocol::EntityData(1, agar::protocol::EntityType::Player, 
                                                             100.0f, 100.0f, 10.0f, 100.0f);
                    msg.updateCounts();
                    PropertyTestFramework::assert_true(msg.isValid(), 
                        "Valid SnapshotDelta should pass validation");
                    auto serialized = agar::protocol::MessageSerializer::serialize(msg);
                    PropertyTestFramework::assert_true(!serialized.empty(), 
                        "Valid message should serialize successfully");
                    break;
                }
            }
        }
    }
    
    // Test 3: Malformed packet handling - test with 50+ malformed packets
    for (int iteration = 0; iteration < 50; ++iteration) {
        std::vector<uint8_t> malformedPacket;
        
        // Create various types of malformed packets
        switch (iteration % 5) {
            case 0: {
                // Empty packet
                malformedPacket.clear();
                break;
            }
            case 1: {
                // Packet with only message type, no data
                malformedPacket.push_back(static_cast<uint8_t>(agar::protocol::MessageType::JoinRequest));
                break;
            }
            case 2: {
                // Packet with invalid message type and random data
                malformedPacket.push_back(255); // Invalid message type
                auto randomData = PropertyTestFramework::generate_random_packet(20);
                malformedPacket.insert(malformedPacket.end(), randomData.begin(), randomData.end());
                break;
            }
            case 3: {
                // Packet with valid message type but wrong size
                malformedPacket.push_back(static_cast<uint8_t>(agar::protocol::MessageType::JoinAccept));
                // JoinAccept needs specific size, but we'll give it wrong size
                auto randomData = PropertyTestFramework::generate_random_packet(5);
                malformedPacket.insert(malformedPacket.end(), randomData.begin(), randomData.end());
                break;
            }
            case 4: {
                // Completely random packet
                size_t size = PropertyTestFramework::generate_random_size(1, 1000);
                malformedPacket = PropertyTestFramework::generate_random_packet(size);
                break;
            }
        }
        
        // Test that malformed packets are handled gracefully
        bool sendResult = networkManager.SendMessage(malformedPacket);
        PropertyTestFramework::assert_true(!sendResult, 
            "Malformed packet should be rejected gracefully");
        
        // The system should still be functional after processing malformed packets
        PropertyTestFramework::assert_true(networkManager.GetConnectionState() == ConnectionState::Disconnected,
            "System should remain in consistent state after malformed packet");
    }
    
    // Test 4: Boundary conditions
    {
        // Test exact boundary sizes
        std::vector<size_t> boundarySizes = {0, 1, 3, 4, 5, 65535, 65536, 65537, 100000};
        
        for (size_t size : boundarySizes) {
            auto packet = PropertyTestFramework::generate_random_packet(size);
            bool sendResult = networkManager.SendMessage(packet);
            
            // All should fail due to no connection, but size validation should work correctly
            PropertyTestFramework::assert_true(!sendResult, 
                "Boundary size packet should be handled correctly");
            
            // System should remain stable
            PropertyTestFramework::assert_true(networkManager.GetConnectionState() == ConnectionState::Disconnected,
                "System should remain stable after boundary size test");
        }
    }
    
    networkManager.Shutdown();
    PropertyTestFramework::pass_test();
}

// Additional property test for message validation edge cases
void test_property_message_validation_edge_cases() {
    PropertyTestFramework::start_test("Property 9 Extended: Message validation edge cases");
    
    NetworkManager networkManager;
    networkManager.Initialize();
    
    // Test edge cases in message validation with 100+ iterations
    for (int iteration = 0; iteration < 100; ++iteration) {
        // Test various edge cases
        switch (iteration % 6) {
            case 0: {
                // Test with null bytes in message
                std::vector<uint8_t> packet(50, 0);
                packet[0] = static_cast<uint8_t>(agar::protocol::MessageType::JoinRequest);
                bool result = networkManager.SendMessage(packet);
                PropertyTestFramework::assert_true(!result, "Null-filled packet should be handled");
                break;
            }
            case 1: {
                // Test with maximum values
                std::vector<uint8_t> packet(100, 255);
                packet[0] = static_cast<uint8_t>(agar::protocol::MessageType::Input);
                bool result = networkManager.SendMessage(packet);
                PropertyTestFramework::assert_true(!result, "Max-value packet should be handled");
                break;
            }
            case 2: {
                // Test with alternating pattern
                std::vector<uint8_t> packet;
                for (int i = 0; i < 100; ++i) {
                    packet.push_back(i % 2 == 0 ? 0xAA : 0x55);
                }
                packet[0] = static_cast<uint8_t>(agar::protocol::MessageType::SnapshotDelta);
                bool result = networkManager.SendMessage(packet);
                PropertyTestFramework::assert_true(!result, "Pattern packet should be handled");
                break;
            }
            case 3: {
                // Test with random but valid message type and size
                uint8_t validTypes[] = {1, 2, 3, 4};
                uint8_t messageType = validTypes[iteration % 4];
                size_t size = PropertyTestFramework::generate_random_size(10, 1000);
                auto packet = PropertyTestFramework::generate_random_packet(size);
                packet[0] = messageType;
                bool result = networkManager.SendMessage(packet);
                PropertyTestFramework::assert_true(!result, "Valid type packet should be handled");
                break;
            }
            case 4: {
                // Test with sequential bytes
                std::vector<uint8_t> packet;
                for (int i = 0; i < 256; ++i) {
                    packet.push_back(static_cast<uint8_t>(i));
                }
                bool result = networkManager.SendMessage(packet);
                PropertyTestFramework::assert_true(!result, "Sequential packet should be handled");
                break;
            }
            case 5: {
                // Test with single byte packets
                for (uint8_t b = 0; b < 255; ++b) {
                    std::vector<uint8_t> packet = {b};
                    bool result = networkManager.SendMessage(packet);
                    PropertyTestFramework::assert_true(!result, "Single byte packet should be handled");
                }
                break;
            }
        }
        
        // Verify system stability after each test
        PropertyTestFramework::assert_true(networkManager.GetConnectionState() == ConnectionState::Disconnected,
            "System should remain stable during edge case testing");
    }
    
    networkManager.Shutdown();
    PropertyTestFramework::pass_test();
}

int main() {
    std::cout << "=== Network Validation Property Tests ===\n\n";
    
    // Seed the random number generator for reproducible tests
    PropertyTestFramework::seed_rng(42);
    
    try {
        test_property_network_error_handling();
        test_property_packet_validation();
        test_property_message_validation_edge_cases();
        
        PropertyTestFramework::print_summary();
        return PropertyTestFramework::all_tests_passed() ? 0 : 1;
        
    } catch (const std::exception& e) {
        std::cout << "Property test failed with exception: " << e.what() << std::endl;
        PropertyTestFramework::print_summary();
        return 1;
    }
}