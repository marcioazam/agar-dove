#include <iostream>
#include <cassert>
#include <random>
#include <chrono>
#include <vector>
#include <string>

#include "../shared/protocol.hpp"

using namespace agar::protocol;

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

// Random number generator for property tests
class RandomGenerator {
private:
    std::mt19937 gen;
    std::uniform_real_distribution<float> float_dist;
    std::uniform_int_distribution<uint32_t> uint32_dist;
    std::uniform_int_distribution<uint16_t> uint16_dist;
    std::uniform_int_distribution<int> uint8_dist;

public:
    RandomGenerator() : gen(std::chrono::steady_clock::now().time_since_epoch().count()),
                       float_dist(-1000.0f, 1000.0f),
                       uint32_dist(1, UINT32_MAX),
                       uint16_dist(0, UINT16_MAX),
                       uint8_dist(0, 255) {}
    
    float randomFloat() { return float_dist(gen); }
    uint32_t randomUint32() { return uint32_dist(gen); }
    uint16_t randomUint16() { return uint16_dist(gen); }
    uint8_t randomUint8() { return static_cast<uint8_t>(uint8_dist(gen)); }
    
    std::string randomString(size_t maxLen) {
        size_t len = gen() % maxLen + 1;
        std::string result;
        for (size_t i = 0; i < len; ++i) {
            result += static_cast<char>('A' + (gen() % 26));
        }
        return result;
    }
    
    EntityData randomEntity() {
        return EntityData(
            randomUint32(),
            static_cast<EntityType>(1 + (gen() % 2)), // Pellet or Player
            randomFloat(),
            randomFloat(),
            std::abs(randomFloat()),
            std::abs(randomFloat())
        );
    }
};

// Property Test: Message serialization round-trip
// **Property 8: Message serialization round-trip**
// **Validates: Requirements 3.9**
void test_message_serialization_roundtrip() {
    TestFramework::start_test("Property 8: Message serialization round-trip");
    
    RandomGenerator rng;
    const int iterations = 100;
    
    for (int i = 0; i < iterations; ++i) {
        // Test JoinRequest
        {
            JoinRequest original(rng.randomString(20));
            auto serialized = MessageSerializer::serialize(original);
            JoinRequest deserialized;
            
            bool success = MessageSerializer::deserialize(serialized, deserialized);
            TestFramework::assert_true(success, "JoinRequest deserialization failed");
            TestFramework::assert_true(original.type == deserialized.type, "JoinRequest type mismatch");
            TestFramework::assert_true(original.getPlayerName() == deserialized.getPlayerName(), 
                                     "JoinRequest player name mismatch");
        }
        
        // Test JoinAccept
        {
            JoinAccept original(rng.randomUint32(), rng.randomFloat(), rng.randomFloat(), 
                              rng.randomFloat(), rng.randomFloat());
            auto serialized = MessageSerializer::serialize(original);
            JoinAccept deserialized;
            
            bool success = MessageSerializer::deserialize(serialized, deserialized);
            TestFramework::assert_true(success, "JoinAccept deserialization failed");
            TestFramework::assert_true(original.type == deserialized.type, "JoinAccept type mismatch");
            TestFramework::assert_true(original.playerId == deserialized.playerId, "JoinAccept playerId mismatch");
            TestFramework::assert_true(std::abs(original.worldMinX - deserialized.worldMinX) < 1e-6f, 
                                     "JoinAccept worldMinX mismatch");
        }
        
        // Test InputMessage
        {
            InputMessage original(rng.randomUint32(), rng.randomFloat(), rng.randomFloat());
            original.normalize(); // Ensure valid direction vector
            
            auto serialized = MessageSerializer::serialize(original);
            InputMessage deserialized;
            
            bool success = MessageSerializer::deserialize(serialized, deserialized);
            TestFramework::assert_true(success, "InputMessage deserialization failed");
            TestFramework::assert_true(original.type == deserialized.type, "InputMessage type mismatch");
            TestFramework::assert_true(original.sequenceNumber == deserialized.sequenceNumber, 
                                     "InputMessage sequence number mismatch");
            TestFramework::assert_true(std::abs(original.directionX - deserialized.directionX) < 1e-6f, 
                                     "InputMessage directionX mismatch");
            TestFramework::assert_true(std::abs(original.directionY - deserialized.directionY) < 1e-6f, 
                                     "InputMessage directionY mismatch");
        }
        
        // Test SnapshotDelta (simplified - without variable arrays for now)
        {
            SnapshotDelta original;
            original.serverTick = rng.randomUint32();
            original.yourState = rng.randomEntity();
            original.updateCounts();
            
            auto serialized = MessageSerializer::serialize(original);
            SnapshotDelta deserialized;
            
            bool success = MessageSerializer::deserialize(serialized, deserialized);
            TestFramework::assert_true(success, "SnapshotDelta deserialization failed");
            TestFramework::assert_true(original.type == deserialized.type, "SnapshotDelta type mismatch");
            TestFramework::assert_true(original.serverTick == deserialized.serverTick, 
                                     "SnapshotDelta serverTick mismatch");
        }
    }
    
    TestFramework::pass_test();
}

// Test message validation
void test_message_validation() {
    TestFramework::start_test("Message validation");
    
    // Test valid messages
    {
        JoinRequest validJoin("TestPlayer");
        TestFramework::assert_true(validJoin.isValid(), "Valid JoinRequest should pass validation");
        
        JoinAccept validAccept(123, -100.0f, -100.0f, 100.0f, 100.0f);
        TestFramework::assert_true(validAccept.isValid(), "Valid JoinAccept should pass validation");
        
        InputMessage validInput(1, 0.5f, 0.5f);
        TestFramework::assert_true(validInput.isValid(), "Valid InputMessage should pass validation");
    }
    
    // Test invalid messages
    {
        JoinAccept invalidAccept(0, 0.0f, 0.0f, 0.0f, 0.0f); // Invalid player ID
        TestFramework::assert_true(!invalidAccept.isValid(), "Invalid JoinAccept should fail validation");
        
        InputMessage invalidInput(1, std::numeric_limits<float>::quiet_NaN(), 0.0f);
        TestFramework::assert_true(!invalidInput.isValid(), "InputMessage with NaN should fail validation");
    }
    
    TestFramework::pass_test();
}

// Test entity validation
void test_entity_validation() {
    TestFramework::start_test("Entity validation");
    
    // Valid entity
    EntityData validEntity(123, EntityType::Player, 10.0f, 20.0f, 5.0f, 100.0f);
    TestFramework::assert_true(validEntity.isValid(), "Valid entity should pass validation");
    
    // Invalid entities
    EntityData invalidId(0, EntityType::Player, 10.0f, 20.0f, 5.0f, 100.0f);
    TestFramework::assert_true(!invalidId.isValid(), "Entity with ID 0 should fail validation");
    
    EntityData invalidCoord(123, EntityType::Player, std::numeric_limits<float>::quiet_NaN(), 
                           20.0f, 5.0f, 100.0f);
    TestFramework::assert_true(!invalidCoord.isValid(), "Entity with NaN coordinate should fail validation");
    
    EntityData invalidRadius(123, EntityType::Player, 10.0f, 20.0f, -5.0f, 100.0f);
    TestFramework::assert_true(!invalidRadius.isValid(), "Entity with negative radius should fail validation");
    
    TestFramework::pass_test();
}

// Test message size validation
void test_message_size_validation() {
    TestFramework::start_test("Message size validation");
    
    TestFramework::assert_true(MessageValidator::validateMessageSize(
        JoinRequest::getSize(), MessageType::JoinRequest), 
        "JoinRequest size should be valid");
    
    TestFramework::assert_true(MessageValidator::validateMessageSize(
        JoinAccept::getSize(), MessageType::JoinAccept), 
        "JoinAccept size should be valid");
    
    TestFramework::assert_true(MessageValidator::validateMessageSize(
        InputMessage::getSize(), MessageType::Input), 
        "InputMessage size should be valid");
    
    // Test invalid sizes
    TestFramework::assert_true(!MessageValidator::validateMessageSize(
        1, MessageType::JoinRequest), 
        "Too small message should fail validation");
    
    TestFramework::assert_true(!MessageValidator::validateMessageSize(
        MAX_MESSAGE_SIZE + 1, MessageType::JoinRequest), 
        "Too large message should fail validation");
    
    TestFramework::pass_test();
}

int main() {
    std::cout << "=== Protocol Property Tests ===\n\n";
    
    try {
        test_message_serialization_roundtrip();
        test_message_validation();
        test_entity_validation();
        test_message_size_validation();
        
        TestFramework::print_summary();
        return TestFramework::all_tests_passed() ? 0 : 1;
        
    } catch (const std::exception& e) {
        std::cout << "Test failed with exception: " << e.what() << std::endl;
        TestFramework::print_summary();
        return 1;
    }
}