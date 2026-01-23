#include <iostream>
#include <cassert>
#include <random>
#include <chrono>
#include <vector>
#include <string>
#include <cmath>

#include "../client/input.hpp"
#include "../shared/math.hpp"

using namespace agar;
using namespace agar::math;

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
    std::uniform_int_distribution<int> coord_dist;
    std::uniform_real_distribution<float> angle_dist;
    std::uniform_real_distribution<float> unit_dist;

public:
    RandomGenerator() : gen(std::chrono::steady_clock::now().time_since_epoch().count()),
                       coord_dist(0, 1279), // Window width range
                       angle_dist(-PI, PI),
                       unit_dist(0.0f, 1.0f) {}
    
    int randomCoordX() { return coord_dist(gen); }
    int randomCoordY() { 
        std::uniform_int_distribution<int> y_dist(0, 719); // Window height range
        return y_dist(gen); 
    }
    float randomAngle() { return angle_dist(gen); }
    float randomUnit() { return unit_dist(gen); }
};

// Mock InputManager for testing internal calculations
class TestableInputManager : public InputManager {
public:
    TestableInputManager() : InputManager() {
        Initialize();
    }
    
    // Expose protected methods for testing
    void testCalculateDirection(int mouseX, int mouseY) {
        CalculateDirection(mouseX, mouseY);
    }
    
    float testCalculateAngleDifference(float angle1, float angle2) const {
        return CalculateAngleDifference(angle1, angle2);
    }
    
    void testNormalizeDirection(float& dx, float& dy) const {
        NormalizeDirection(dx, dy);
    }
    
    // Access current input for verification
    const InputState& getCurrentInput() const {
        return GetInputState();
    }
};

// Property Test: Direction vector calculation
// **Property 14: Direction vector calculation**
// **Validates: Requirements 5.2, 5.3**
void test_direction_vector_calculation() {
    TestFramework::start_test("Property 14: Direction vector calculation");
    
    RandomGenerator rng;
    const int iterations = 100;
    
    for (int i = 0; i < iterations; ++i) {
        TestableInputManager inputManager;
        
        // Generate random mouse position within window bounds
        int mouseX = rng.randomCoordX();
        int mouseY = rng.randomCoordY();
        
        // Calculate direction
        inputManager.testCalculateDirection(mouseX, mouseY);
        InputState state = inputManager.getCurrentInput();
        
        // Verify direction vector is normalized (unit length or zero)
        float length = std::sqrt(state.directionX * state.directionX + 
                                state.directionY * state.directionY);
        
        TestFramework::assert_true(
            approximately(length, 1.0f, 1e-5f) || approximately(length, 0.0f, 1e-5f),
            "Direction vector should have unit length or be zero"
        );
        
        // Verify direction points from screen center to mouse position
        float expectedDx = static_cast<float>(mouseX - 640); // SCREEN_CENTER_X
        float expectedDy = static_cast<float>(mouseY - 360); // SCREEN_CENTER_Y
        
        // Normalize expected direction
        float expectedLength = std::sqrt(expectedDx * expectedDx + expectedDy * expectedDy);
        if (expectedLength > 1e-5f) {
            expectedDx /= expectedLength;
            expectedDy /= expectedLength;
            
            TestFramework::assert_true(
                approximately(state.directionX, expectedDx, 1e-5f) &&
                approximately(state.directionY, expectedDy, 1e-5f),
                "Direction should point from screen center to mouse position"
            );
        } else {
            // Mouse is at screen center, direction should be zero
            TestFramework::assert_true(
                approximately(state.directionX, 0.0f, 1e-5f) &&
                approximately(state.directionY, 0.0f, 1e-5f),
                "Direction should be zero when mouse is at screen center"
            );
        }
    }
    
    // Test edge cases
    {
        TestableInputManager inputManager;
        
        // Test screen center (should produce zero direction)
        inputManager.testCalculateDirection(640, 360);
        InputState centerState = inputManager.getCurrentInput();
        TestFramework::assert_true(
            approximately(centerState.directionX, 0.0f, 1e-5f) &&
            approximately(centerState.directionY, 0.0f, 1e-5f),
            "Mouse at screen center should produce zero direction"
        );
        
        // Test corners
        inputManager.testCalculateDirection(0, 0);
        InputState cornerState = inputManager.getCurrentInput();
        float cornerLength = std::sqrt(cornerState.directionX * cornerState.directionX + 
                                     cornerState.directionY * cornerState.directionY);
        TestFramework::assert_true(
            approximately(cornerLength, 1.0f, 1e-5f),
            "Corner position should produce unit direction vector"
        );
    }
    
    TestFramework::pass_test();
}

// Property Test: Input threshold detection
// **Property 15: Input threshold detection**
// **Validates: Requirements 5.4, 5.5**
void test_input_threshold_detection() {
    TestFramework::start_test("Property 15: Input threshold detection");
    
    RandomGenerator rng;
    const int iterations = 100;
    const float THRESHOLD = 0.1f; // 0.1 radians from requirements
    
    for (int i = 0; i < iterations; ++i) {
        TestableInputManager inputManager;
        
        // Set initial direction
        int initialX = rng.randomCoordX();
        int initialY = rng.randomCoordY();
        inputManager.testCalculateDirection(initialX, initialY);
        InputState initialState = inputManager.getCurrentInput();
        
        // Calculate a new position with known angle difference
        float initialAngle = std::atan2(initialState.directionY, initialState.directionX);
        
        // Test small change (below threshold)
        float smallAngleChange = THRESHOLD * 0.5f; // Half the threshold
        float newAngle = initialAngle + smallAngleChange;
        
        // Convert back to screen coordinates
        float radius = 200.0f; // Distance from center
        int newX = 640 + static_cast<int>(radius * std::cos(newAngle));
        int newY = 360 + static_cast<int>(radius * std::sin(newAngle));
        
        // Clamp to window bounds
        newX = std::clamp(newX, 0, 1279);
        newY = std::clamp(newY, 0, 719);
        
        inputManager.testCalculateDirection(newX, newY);
        InputState smallChangeState = inputManager.getCurrentInput();
        
        // Verify angle difference calculation
        float calculatedDiff = inputManager.testCalculateAngleDifference(initialAngle, newAngle);
        TestFramework::assert_true(
            calculatedDiff >= 0.0f && calculatedDiff <= PI,
            "Angle difference should be in [0, PI] range"
        );
        
        // Test large change (above threshold)
        float largeAngleChange = THRESHOLD * 2.0f; // Double the threshold
        float largeNewAngle = initialAngle + largeAngleChange;
        
        int largeNewX = 640 + static_cast<int>(radius * std::cos(largeNewAngle));
        int largeNewY = 360 + static_cast<int>(radius * std::sin(largeNewAngle));
        
        // Clamp to window bounds
        largeNewX = std::clamp(largeNewX, 0, 1279);
        largeNewY = std::clamp(largeNewY, 0, 719);
        
        inputManager.testCalculateDirection(largeNewX, largeNewY);
        InputState largeChangeState = inputManager.getCurrentInput();
        
        float largeDiff = inputManager.testCalculateAngleDifference(initialAngle, largeNewAngle);
        TestFramework::assert_true(
            largeDiff >= THRESHOLD,
            "Large angle change should exceed threshold"
        );
    }
    
    // Test angle wrap-around cases
    {
        TestableInputManager inputManager;
        
        // Test angles near PI boundary
        float angle1 = PI - 0.05f;
        float angle2 = -PI + 0.05f;
        float diff = inputManager.testCalculateAngleDifference(angle1, angle2);
        
        TestFramework::assert_true(
            diff < 0.2f, // Should be small difference due to wrap-around
            "Angle difference should handle wrap-around correctly"
        );
        
        // Test opposite directions
        float oppositeDiff = inputManager.testCalculateAngleDifference(0.0f, PI);
        TestFramework::assert_true(
            approximately(oppositeDiff, PI, 1e-5f),
            "Opposite directions should have PI difference"
        );
    }
    
    TestFramework::pass_test();
}

// Property Test: Mouse coordinate clamping
// **Property 16: Mouse coordinate clamping**
// **Validates: Requirements 5.9**
void test_mouse_coordinate_clamping() {
    TestFramework::start_test("Property 16: Mouse coordinate clamping");
    
    RandomGenerator rng;
    const int iterations = 100;
    
    for (int i = 0; i < iterations; ++i) {
        TestableInputManager inputManager;
        
        // Generate coordinates that may be outside window bounds
        int rawX = static_cast<int>(rng.randomUnit() * 2000 - 500); // -500 to 1500
        int rawY = static_cast<int>(rng.randomUnit() * 1000 - 200); // -200 to 800
        
        // The InputManager should clamp these internally
        // We can't directly test the clamping since it's internal,
        // but we can verify the resulting direction is valid
        inputManager.testCalculateDirection(rawX, rawY);
        InputState state = inputManager.getCurrentInput();
        
        // Verify the direction vector is valid (normalized)
        float length = std::sqrt(state.directionX * state.directionX + 
                                state.directionY * state.directionY);
        
        TestFramework::assert_true(
            approximately(length, 1.0f, 1e-5f) || approximately(length, 0.0f, 1e-5f),
            "Direction should be valid even with out-of-bounds input"
        );
        
        // Verify direction components are finite
        TestFramework::assert_true(
            std::isfinite(state.directionX) && std::isfinite(state.directionY),
            "Direction components should be finite"
        );
    }
    
    // Test specific boundary cases
    {
        TestableInputManager inputManager;
        
        // Test coordinates at exact boundaries
        inputManager.testCalculateDirection(0, 0);
        InputState corner1 = inputManager.getCurrentInput();
        TestFramework::assert_true(
            std::isfinite(corner1.directionX) && std::isfinite(corner1.directionY),
            "Top-left corner should produce valid direction"
        );
        
        inputManager.testCalculateDirection(1279, 719);
        InputState corner2 = inputManager.getCurrentInput();
        TestFramework::assert_true(
            std::isfinite(corner2.directionX) && std::isfinite(corner2.directionY),
            "Bottom-right corner should produce valid direction"
        );
        
        // Test coordinates outside boundaries
        inputManager.testCalculateDirection(-100, -100);
        InputState outside1 = inputManager.getCurrentInput();
        TestFramework::assert_true(
            std::isfinite(outside1.directionX) && std::isfinite(outside1.directionY),
            "Negative coordinates should be handled gracefully"
        );
        
        inputManager.testCalculateDirection(2000, 1000);
        InputState outside2 = inputManager.getCurrentInput();
        TestFramework::assert_true(
            std::isfinite(outside2.directionX) && std::isfinite(outside2.directionY),
            "Large coordinates should be handled gracefully"
        );
    }
    
    TestFramework::pass_test();
}

// Test normalization function directly
void test_normalization_function() {
    TestFramework::start_test("Direction normalization function");
    
    RandomGenerator rng;
    const int iterations = 100;
    
    for (int i = 0; i < iterations; ++i) {
        TestableInputManager inputManager;
        
        // Generate random direction components
        float dx = (rng.randomUnit() - 0.5f) * 2000.0f; // -1000 to 1000
        float dy = (rng.randomUnit() - 0.5f) * 2000.0f; // -1000 to 1000
        
        float originalDx = dx;
        float originalDy = dy;
        
        inputManager.testNormalizeDirection(dx, dy);
        
        // Check normalization result
        float length = std::sqrt(dx * dx + dy * dy);
        
        if (std::abs(originalDx) > 1e-4f || std::abs(originalDy) > 1e-4f) {
            // Non-zero input should produce unit vector
            TestFramework::assert_true(
                approximately(length, 1.0f, 1e-5f),
                "Non-zero input should produce unit vector"
            );
            
            // Direction should be preserved
            float originalAngle = std::atan2(originalDy, originalDx);
            float normalizedAngle = std::atan2(dy, dx);
            TestFramework::assert_true(
                approximately(originalAngle, normalizedAngle, 1e-5f),
                "Normalization should preserve direction"
            );
        } else {
            // Very small input should produce zero vector
            TestFramework::assert_true(
                approximately(dx, 0.0f, 1e-5f) && approximately(dy, 0.0f, 1e-5f),
                "Very small input should produce zero vector"
            );
        }
    }
    
    // Test edge cases
    {
        TestableInputManager inputManager;
        
        // Test zero vector
        float dx = 0.0f, dy = 0.0f;
        inputManager.testNormalizeDirection(dx, dy);
        TestFramework::assert_true(
            dx == 0.0f && dy == 0.0f,
            "Zero vector should remain zero"
        );
        
        // Test unit vectors
        dx = 1.0f; dy = 0.0f;
        inputManager.testNormalizeDirection(dx, dy);
        TestFramework::assert_true(
            approximately(dx, 1.0f, 1e-5f) && approximately(dy, 0.0f, 1e-5f),
            "Unit X vector should remain unchanged"
        );
        
        dx = 0.0f; dy = 1.0f;
        inputManager.testNormalizeDirection(dx, dy);
        TestFramework::assert_true(
            approximately(dx, 0.0f, 1e-5f) && approximately(dy, 1.0f, 1e-5f),
            "Unit Y vector should remain unchanged"
        );
    }
    
    TestFramework::pass_test();
}

// Test input state management
void test_input_state_management() {
    TestFramework::start_test("Input state management");
    
    InputManager inputManager;
    inputManager.Initialize();
    
    // Test initial state
    InputState initialState = inputManager.GetInputState();
    TestFramework::assert_true(
        initialState.directionX == 0.0f && initialState.directionY == 0.0f,
        "Initial direction should be zero"
    );
    TestFramework::assert_true(
        initialState.sequenceNumber == 0,
        "Initial sequence number should be zero"
    );
    TestFramework::assert_true(
        !initialState.hasChanged,
        "Initial state should not be marked as changed"
    );
    
    // Test sequence number increment
    inputManager.MarkInputSent();
    InputState afterSent = inputManager.GetInputState();
    TestFramework::assert_true(
        afterSent.sequenceNumber == 1,
        "Sequence number should increment after marking sent"
    );
    TestFramework::assert_true(
        !afterSent.hasChanged,
        "hasChanged should be reset after marking sent"
    );
    
    // Test multiple increments
    for (uint32_t i = 2; i <= 10; ++i) {
        inputManager.MarkInputSent();
        InputState state = inputManager.GetInputState();
        TestFramework::assert_true(
            state.sequenceNumber == i,
            "Sequence number should increment correctly"
        );
    }
    
    TestFramework::pass_test();
}

int main() {
    std::cout << "=== Input Property Tests ===\n\n";
    
    try {
        test_direction_vector_calculation();
        test_input_threshold_detection();
        test_mouse_coordinate_clamping();
        test_normalization_function();
        test_input_state_management();
        
        TestFramework::print_summary();
        return TestFramework::all_tests_passed() ? 0 : 1;
        
    } catch (const std::exception& e) {
        std::cout << "Test failed with exception: " << e.what() << std::endl;
        TestFramework::print_summary();
        return 1;
    }
}