#include <iostream>
#include <cassert>
#include <random>
#include <chrono>
#include <vector>
#include <string>
#include <cmath>

#include "../shared/protocol.hpp"
#include "../client/input.hpp"

using namespace agar;
using namespace agar::protocol;

// Simple test framework (reused from other tests)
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
    std::uniform_real_distribution<float> unit_dist;
    std::uniform_int_distribution<uint32_t> uint32_dist;

public:
    RandomGenerator() : gen(std::chrono::steady_clock::now().time_since_epoch().count()),
                       float_dist(-2.0f, 2.0f), // Range for direction components
                       unit_dist(-1.0f, 1.0f),  // Unit range
                       uint32_dist(1, UINT32_MAX) {}
    
    float randomFloat() { return float_dist(gen); }
    float randomUnit() { return unit_dist(gen); }
    uint32_t randomUint32() { return uint32_dist(gen); }
    
    // Generate normalized direction vector
    std::pair<float, float> randomNormalizedDirection() {
        float angle = unit_dist(gen) * 3.14159265f; // -π to π
        return {std::cos(angle), std::sin(angle)};
    }
};

// Property Test: Input message format and sequencing
// **Property 5: Input message format and sequencing**
// **Validates: Requirements 2.6, 5.6**
void test_input_message_format_and_sequencing() {
    TestFramework::start_test("Property 5: Input message format and sequencing");
    
    RandomGenerator rng;
    const int iterations = 100;
    
    for (int i = 0; i < iterations; ++i) {
        // Generate random but valid input message data
        uint32_t sequenceNumber = rng.randomUint32();
        auto [directionX, directionY] = rng.randomNormalizedDirection();
        
        // Create InputMessage
        InputMessage inputMsg(sequenceNumber, directionX, directionY);
        
        // Verify message type is correct
        TestFramework::assert_true(
            inputMsg.type == MessageType::Input,
            "InputMessage should have correct message type"
        );
        
        // Verify sequence number is preserved
        TestFramework::assert_true(
            inputMsg.sequenceNumber == sequenceNumber,
            "InputMessage should preserve sequence number"
        );
        
        // Verify direction vector is normalized (magnitude ≤ 1.0)
        float magnitude = std::sqrt(inputMsg.directionX * inputMsg.directionX + 
                                   inputMsg.directionY * inputMsg.directionY);
        TestFramework::assert_true(
            magnitude <= 1.01f, // Allow small floating-point error
            "InputMessage direction vector should have magnitude ≤ 1.0"
        );
        
        // Verify message is valid
        TestFramework::assert_true(
            inputMsg.isValid(),
            "InputMessage should be valid"
        );
        
        // Verify serialized size is correct
        TestFramework::assert_true(
            InputMessage::getSize() == sizeof(MessageType) + sizeof(uint32_t) + 2 * sizeof(float),
            "InputMessage serialized size should be correct"
        );
        
        // Test serialization round-trip
        auto serialized = MessageSerializer::serialize(inputMsg);
        InputMessage deserialized;
        bool deserializeSuccess = MessageSerializer::deserialize(serialized, deserialized);
        
        TestFramework::assert_true(
            deserializeSuccess,
            "InputMessage serialization should succeed"
        );
        
        TestFramework::assert_true(
            deserialized.type == inputMsg.type &&
            deserialized.sequenceNumber == inputMsg.sequenceNumber &&
            std::abs(deserialized.directionX - inputMsg.directionX) < 1e-6f &&
            std::abs(deserialized.directionY - inputMsg.directionY) < 1e-6f,
            "InputMessage round-trip serialization should preserve all fields"
        );
    }
    
    // Test edge cases
    {
        // Test zero direction
        InputMessage zeroMsg(1, 0.0f, 0.0f);
        TestFramework::assert_true(
            zeroMsg.isValid(),
            "InputMessage with zero direction should be valid"
        );
        
        // Test maximum sequence number
        InputMessage maxSeqMsg(UINT32_MAX, 1.0f, 0.0f);
        TestFramework::assert_true(
            maxSeqMsg.isValid(),
            "InputMessage with maximum sequence number should be valid"
        );
        
        // Test unit vectors
        InputMessage unitXMsg(1, 1.0f, 0.0f);
        TestFramework::assert_true(
            unitXMsg.isValid(),
            "InputMessage with unit X direction should be valid"
        );
        
        InputMessage unitYMsg(1, 0.0f, 1.0f);
        TestFramework::assert_true(
            unitYMsg.isValid(),
            "InputMessage with unit Y direction should be valid"
        );
    }
    
    TestFramework::pass_test();
}

// Test sequence number incrementing behavior
void test_sequence_number_incrementing() {
    TestFramework::start_test("Sequence number incrementing behavior");
    
    InputManager inputManager;
    inputManager.Initialize();
    
    // Test initial sequence number
    InputState initialState = inputManager.GetInputState();
    TestFramework::assert_true(
        initialState.sequenceNumber == 0,
        "Initial sequence number should be 0"
    );
    
    // Test sequence number increments
    for (uint32_t expected = 1; expected <= 100; ++expected) {
        inputManager.MarkInputSent();
        InputState state = inputManager.GetInputState();
        
        TestFramework::assert_true(
            state.sequenceNumber == expected,
            "Sequence number should increment correctly"
        );
        
        // Create InputMessage with current state
        InputMessage msg(state.sequenceNumber, state.directionX, state.directionY);
        
        TestFramework::assert_true(
            msg.sequenceNumber == expected,
            "InputMessage should use correct sequence number"
        );
        
        TestFramework::assert_true(
            msg.isValid(),
            "InputMessage with incremented sequence should be valid"
        );
    }
    
    TestFramework::pass_test();
}

// Test direction vector validation
void test_direction_vector_validation() {
    TestFramework::start_test("Direction vector validation");
    
    RandomGenerator rng;
    const int iterations = 50;
    
    for (int i = 0; i < iterations; ++i) {
        uint32_t seqNum = rng.randomUint32();
        
        // Test valid normalized directions
        auto [validX, validY] = rng.randomNormalizedDirection();
        InputMessage validMsg(seqNum, validX, validY);
        
        TestFramework::assert_true(
            validMsg.isValid(),
            "InputMessage with normalized direction should be valid"
        );
        
        // Test invalid directions (too large magnitude)
        float largeX = rng.randomFloat() * 10.0f; // Much larger than 1
        float largeY = rng.randomFloat() * 10.0f;
        InputMessage invalidMsg(seqNum, largeX, largeY);
        
        // The message should be invalid due to large magnitude
        float magnitude = std::sqrt(largeX * largeX + largeY * largeY);
        if (magnitude > 1.01f) {
            TestFramework::assert_true(
                !invalidMsg.isValid(),
                "InputMessage with large direction magnitude should be invalid"
            );
        }
        
        // Test normalization
        invalidMsg.normalize();
        TestFramework::assert_true(
            invalidMsg.isValid(),
            "InputMessage should be valid after normalization"
        );
        
        float normalizedMagnitude = std::sqrt(invalidMsg.directionX * invalidMsg.directionX + 
                                            invalidMsg.directionY * invalidMsg.directionY);
        TestFramework::assert_true(
            normalizedMagnitude <= 1.01f,
            "Normalized direction should have magnitude ≤ 1.0"
        );
    }
    
    // Test NaN and infinity handling
    {
        InputMessage nanMsg(1, std::numeric_limits<float>::quiet_NaN(), 0.0f);
        TestFramework::assert_true(
            !nanMsg.isValid(),
            "InputMessage with NaN direction should be invalid"
        );
        
        InputMessage infMsg(1, std::numeric_limits<float>::infinity(), 0.0f);
        TestFramework::assert_true(
            !infMsg.isValid(),
            "InputMessage with infinity direction should be invalid"
        );
    }
    
    TestFramework::pass_test();
}

// Test message size validation
void test_message_size_validation() {
    TestFramework::start_test("Message size validation");
    
    // Test InputMessage size
    size_t expectedSize = sizeof(MessageType) + sizeof(uint32_t) + 2 * sizeof(float);
    TestFramework::assert_true(
        InputMessage::getSize() == expectedSize,
        "InputMessage::getSize() should return correct size"
    );
    
    // Test MessageValidator
    TestFramework::assert_true(
        MessageValidator::validateMessageSize(InputMessage::getSize(), MessageType::Input),
        "MessageValidator should accept correct InputMessage size"
    );
    
    TestFramework::assert_true(
        !MessageValidator::validateMessageSize(InputMessage::getSize() - 1, MessageType::Input),
        "MessageValidator should reject incorrect InputMessage size"
    );
    
    TestFramework::assert_true(
        !MessageValidator::validateMessageSize(InputMessage::getSize() + 1, MessageType::Input),
        "MessageValidator should reject incorrect InputMessage size"
    );
    
    // Test message type validation
    TestFramework::assert_true(
        MessageValidator::validateMessageType(static_cast<uint8_t>(MessageType::Input)),
        "MessageValidator should accept valid message type"
    );
    
    TestFramework::assert_true(
        !MessageValidator::validateMessageType(0),
        "MessageValidator should reject invalid message type 0"
    );
    
    TestFramework::assert_true(
        !MessageValidator::validateMessageType(255),
        "MessageValidator should reject invalid message type 255"
    );
    
    TestFramework::pass_test();
}

// Test serialization consistency
void test_serialization_consistency() {
    TestFramework::start_test("Serialization consistency");
    
    RandomGenerator rng;
    const int iterations = 50;
    
    for (int i = 0; i < iterations; ++i) {
        // Create random valid InputMessage
        uint32_t seqNum = rng.randomUint32();
        auto [dirX, dirY] = rng.randomNormalizedDirection();
        
        InputMessage original(seqNum, dirX, dirY);
        
        // Serialize and deserialize multiple times
        InputMessage current = original;
        for (int round = 0; round < 5; ++round) {
            auto serialized = MessageSerializer::serialize(current);
            InputMessage deserialized;
            
            bool success = MessageSerializer::deserialize(serialized, deserialized);
            TestFramework::assert_true(
                success,
                "Serialization should succeed in round " + std::to_string(round)
            );
            
            // Verify all fields match
            TestFramework::assert_true(
                deserialized.type == current.type &&
                deserialized.sequenceNumber == current.sequenceNumber &&
                std::abs(deserialized.directionX - current.directionX) < 1e-6f &&
                std::abs(deserialized.directionY - current.directionY) < 1e-6f,
                "Deserialized message should match original in round " + std::to_string(round)
            );
            
            current = deserialized;
        }
        
        // Final verification against original
        TestFramework::assert_true(
            current.type == original.type &&
            current.sequenceNumber == original.sequenceNumber &&
            std::abs(current.directionX - original.directionX) < 1e-5f &&
            std::abs(current.directionY - original.directionY) < 1e-5f,
            "Multiple serialization rounds should preserve message integrity"
        );
    }
    
    TestFramework::pass_test();
}

int main() {
    std::cout << "=== Input Message Property Tests ===\n\n";
    
    try {
        test_input_message_format_and_sequencing();
        test_sequence_number_incrementing();
        test_direction_vector_validation();
        test_message_size_validation();
        test_serialization_consistency();
        
        TestFramework::print_summary();
        return TestFramework::all_tests_passed() ? 0 : 1;
        
    } catch (const std::exception& e) {
        std::cout << "Test failed with exception: " << e.what() << std::endl;
        TestFramework::print_summary();
        return 1;
    }
}