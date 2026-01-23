#include <iostream>
#include <cassert>
#include <random>
#include <chrono>
#include <vector>
#include <string>
#include <cmath>

#include "../shared/math.hpp"

using namespace agar::math;

// Simple test framework (reused from protocol tests)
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
    std::uniform_real_distribution<float> angle_dist;
    std::uniform_real_distribution<float> unit_dist;

public:
    RandomGenerator() : gen(std::chrono::steady_clock::now().time_since_epoch().count()),
                       float_dist(-1000.0f, 1000.0f),
                       angle_dist(-PI, PI),
                       unit_dist(0.0f, 1.0f) {}
    
    float randomFloat() { return float_dist(gen); }
    float randomAngle() { return angle_dist(gen); }
    float randomUnit() { return unit_dist(gen); }
    
    Vec2 randomVec2() {
        return Vec2(randomFloat(), randomFloat());
    }
    
    Vec2 randomUnitVec2() {
        float angle = randomAngle();
        return Vec2(std::cos(angle), std::sin(angle));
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
        // Test normalize function
        float dx = rng.randomFloat();
        float dy = rng.randomFloat();
        
        // Skip zero vectors
        if (std::abs(dx) < EPSILON && std::abs(dy) < EPSILON) {
            continue;
        }
        
        Vec2 normalized = normalize(dx, dy);
        
        // Check that normalized vector has unit length (or is zero)
        float length = normalized.length();
        TestFramework::assert_true(
            approximately(length, 1.0f) || approximately(length, 0.0f),
            "Normalized vector should have unit length"
        );
        
        // Test Vec2 normalization
        Vec2 vec(dx, dy);
        Vec2 vecNormalized = vec.normalized();
        float vecLength = vecNormalized.length();
        
        TestFramework::assert_true(
            approximately(vecLength, 1.0f) || approximately(vecLength, 0.0f),
            "Vec2 normalized should have unit length"
        );
        
        // Test that direction is preserved (same angle)
        if (length > EPSILON && vecLength > EPSILON) {
            float originalAngle = std::atan2(dy, dx);
            float normalizedAngle = std::atan2(normalized.y, normalized.x);
            float vecNormalizedAngle = std::atan2(vecNormalized.y, vecNormalized.x);
            
            TestFramework::assert_true(
                approximately(originalAngle, normalizedAngle, 1e-5f),
                "Normalize function should preserve direction"
            );
            
            TestFramework::assert_true(
                approximately(originalAngle, vecNormalizedAngle, 1e-5f),
                "Vec2::normalized should preserve direction"
            );
        }
    }
    
    // Test edge cases
    {
        // Zero vector
        Vec2 zero = normalize(0.0f, 0.0f);
        TestFramework::assert_true(zero.isZero(), "Normalizing zero vector should return zero");
        
        // Very small vector
        Vec2 tiny = normalize(1e-10f, 1e-10f);
        TestFramework::assert_true(tiny.isZero(), "Normalizing tiny vector should return zero");
        
        // Unit vectors
        Vec2 unitX = normalize(1.0f, 0.0f);
        TestFramework::assert_true(approximately(unitX.x, 1.0f) && approximately(unitX.y, 0.0f),
                                 "Normalizing unit X should return unit X");
        
        Vec2 unitY = normalize(0.0f, 1.0f);
        TestFramework::assert_true(approximately(unitY.x, 0.0f) && approximately(unitY.y, 1.0f),
                                 "Normalizing unit Y should return unit Y");
    }
    
    TestFramework::pass_test();
}

// Property Test: World-to-screen coordinate transformation
// **Property 17: World-to-screen coordinate transformation**
// **Validates: Requirements 6.1**
void test_world_to_screen_transformation() {
    TestFramework::start_test("Property 17: World-to-screen coordinate transformation");
    
    RandomGenerator rng;
    const int iterations = 100;
    
    for (int i = 0; i < iterations; ++i) {
        // Create random transform
        float cameraX = rng.randomFloat();
        float cameraY = rng.randomFloat();
        float zoom = 0.1f + rng.randomUnit() * 5.0f; // Positive zoom
        
        WorldTransform transform(cameraX, cameraY, zoom);
        
        // Test round-trip conversion
        Vec2 worldPos = rng.randomVec2();
        Vec2 screenPos = transform.worldToScreen(worldPos);
        Vec2 backToWorld = transform.screenToWorld(screenPos);
        
        TestFramework::assert_true(
            approximately(worldPos.x, backToWorld.x, 1e-3f) && 
            approximately(worldPos.y, backToWorld.y, 1e-3f),
            "World->Screen->World conversion should be identity"
        );
        
        // Test scale conversion
        float worldSize = std::abs(rng.randomFloat());
        float screenSize = transform.worldToScreenScale(worldSize);
        float backToWorldSize = transform.screenToWorldScale(screenSize);
        
        TestFramework::assert_true(
            approximately(worldSize, backToWorldSize, 1e-3f),
            "World->Screen->World scale conversion should be identity"
        );
        
        // Test that zoom affects scale correctly
        TestFramework::assert_true(
            approximately(screenSize, worldSize * zoom, 1e-3f),
            "Screen size should equal world size * zoom"
        );
    }
    
    // Test specific cases
    {
        WorldTransform identity;
        
        // Center of world should map to center of screen
        Vec2 center = identity.worldToScreen(0.0f, 0.0f);
        TestFramework::assert_true(
            approximately(center.x, WorldTransform::SCREEN_CENTER_X) &&
            approximately(center.y, WorldTransform::SCREEN_CENTER_Y),
            "World origin should map to screen center"
        );
        
        // Screen center should map to camera position
        Vec2 worldCenter = identity.screenToWorld(WorldTransform::SCREEN_CENTER_X, 
                                                 WorldTransform::SCREEN_CENTER_Y);
        TestFramework::assert_true(
            approximately(worldCenter.x, 0.0f) && approximately(worldCenter.y, 0.0f),
            "Screen center should map to world origin"
        );
    }
    
    TestFramework::pass_test();
}

// Test Vec2 operations
void test_vec2_operations() {
    TestFramework::start_test("Vec2 operations");
    
    RandomGenerator rng;
    const int iterations = 50;
    
    for (int i = 0; i < iterations; ++i) {
        Vec2 a = rng.randomVec2();
        Vec2 b = rng.randomVec2();
        float scalar = rng.randomFloat();
        
        // Test addition
        Vec2 sum = a + b;
        TestFramework::assert_true(
            approximately(sum.x, a.x + b.x) && approximately(sum.y, a.y + b.y),
            "Vector addition should work correctly"
        );
        
        // Test subtraction
        Vec2 diff = a - b;
        TestFramework::assert_true(
            approximately(diff.x, a.x - b.x) && approximately(diff.y, a.y - b.y),
            "Vector subtraction should work correctly"
        );
        
        // Test scalar multiplication
        Vec2 scaled = a * scalar;
        TestFramework::assert_true(
            approximately(scaled.x, a.x * scalar) && approximately(scaled.y, a.y * scalar),
            "Vector scalar multiplication should work correctly"
        );
        
        // Test dot product
        float dot = a.dot(b);
        float expectedDot = a.x * b.x + a.y * b.y;
        TestFramework::assert_true(
            approximately(dot, expectedDot),
            "Dot product should be calculated correctly"
        );
        
        // Test cross product (2D)
        float cross = a.cross(b);
        float expectedCross = a.x * b.y - a.y * b.x;
        TestFramework::assert_true(
            approximately(cross, expectedCross),
            "Cross product should be calculated correctly"
        );
        
        // Test length squared
        float lengthSq = a.lengthSquared();
        float expectedLengthSq = a.x * a.x + a.y * a.y;
        TestFramework::assert_true(
            approximately(lengthSq, expectedLengthSq),
            "Length squared should be calculated correctly"
        );
        
        // Test length
        float length = a.length();
        float expectedLength = std::sqrt(expectedLengthSq);
        TestFramework::assert_true(
            approximately(length, expectedLength),
            "Length should be calculated correctly"
        );
    }
    
    TestFramework::pass_test();
}

// Test interpolation functions
void test_interpolation() {
    TestFramework::start_test("Interpolation functions");
    
    RandomGenerator rng;
    const int iterations = 50;
    
    for (int i = 0; i < iterations; ++i) {
        float a = rng.randomFloat();
        float b = rng.randomFloat();
        float t = rng.randomUnit();
        
        // Test lerp
        float result = lerp(a, b, t);
        
        // At t=0, should return a
        TestFramework::assert_true(
            approximately(lerp(a, b, 0.0f), a, std::max(1e-5f, std::abs(a) * 1e-6f)),
            "lerp(a, b, 0) should return a"
        );
        
        // At t=1, should return b
        float lerp_result = lerp(a, b, 1.0f);
        TestFramework::assert_true(
            approximately(lerp_result, b, std::max(1e-5f, std::abs(b) * 1e-6f)),
            "lerp(a, b, 1) should return b"
        );
        
        // Result should be between a and b (if t is in [0,1])
        if (t >= 0.0f && t <= 1.0f) {
            float minVal = std::min(a, b);
            float maxVal = std::max(a, b);
            TestFramework::assert_true(
                result >= minVal - EPSILON && result <= maxVal + EPSILON,
                "lerp result should be between a and b"
            );
        }
        
        // Test Vec2 lerp
        Vec2 vecA = rng.randomVec2();
        Vec2 vecB = rng.randomVec2();
        Vec2 vecResult = lerp(vecA, vecB, t);
        
        TestFramework::assert_true(
            approximately(vecResult.x, lerp(vecA.x, vecB.x, t)) &&
            approximately(vecResult.y, lerp(vecA.y, vecB.y, t)),
            "Vec2 lerp should interpolate components correctly"
        );
    }
    
    TestFramework::pass_test();
}

// Test angle functions
void test_angle_functions() {
    TestFramework::start_test("Angle functions");
    
    RandomGenerator rng;
    const int iterations = 50;
    
    for (int i = 0; i < iterations; ++i) {
        float angle1 = rng.randomAngle();
        float angle2 = rng.randomAngle();
        
        // Test angle normalization
        float normalized = normalizeAngle(angle1);
        TestFramework::assert_true(
            normalized >= -PI && normalized <= PI,
            "Normalized angle should be in [-PI, PI] range"
        );
        
        // Test angle difference
        float diff = angleDifference(angle1, angle2);
        TestFramework::assert_true(
            diff >= 0.0f && diff <= PI,
            "Angle difference should be in [0, PI] range"
        );
        
        // Test degree/radian conversion
        float degrees = toDegrees(angle1);
        float backToRadians = toRadians(degrees);
        TestFramework::assert_true(
            approximately(angle1, backToRadians, 1e-5f),
            "Radian->Degree->Radian conversion should be identity"
        );
    }
    
    // Test specific angle cases
    {
        TestFramework::assert_true(
            approximately(toDegrees(PI), 180.0f),
            "PI radians should be 180 degrees"
        );
        
        TestFramework::assert_true(
            approximately(toRadians(90.0f), PI / 2.0f),
            "90 degrees should be PI/2 radians"
        );
        
        TestFramework::assert_true(
            approximately(angleDifference(0.0f, PI), PI),
            "Angle difference between 0 and PI should be PI"
        );
        
        TestFramework::assert_true(
            approximately(angleDifference(-PI/2, PI/2), PI),
            "Angle difference between -PI/2 and PI/2 should be PI"
        );
    }
    
    TestFramework::pass_test();
}

// Test utility functions
void test_utility_functions() {
    TestFramework::start_test("Utility functions");
    
    RandomGenerator rng;
    
    // Test clamp
    for (int i = 0; i < 50; ++i) {
        float value = rng.randomFloat();
        float minVal = rng.randomFloat();
        float maxVal = minVal + std::abs(rng.randomFloat());
        
        float clamped = clamp(value, minVal, maxVal);
        TestFramework::assert_true(
            clamped >= minVal && clamped <= maxVal,
            "Clamped value should be within bounds"
        );
        
        if (value >= minVal && value <= maxVal) {
            TestFramework::assert_true(
                approximately(clamped, value),
                "Value within bounds should not be changed by clamp"
            );
        }
    }
    
    // Test distance functions
    for (int i = 0; i < 50; ++i) {
        Vec2 a = rng.randomVec2();
        Vec2 b = rng.randomVec2();
        
        float dist = distance(a, b);
        float distSq = distanceSquared(a, b);
        
        TestFramework::assert_true(
            approximately(dist * dist, distSq, std::max(1e-4f, distSq * 1e-6f)),
            "Distance squared should equal distance^2"
        );
        
        TestFramework::assert_true(
            dist >= 0.0f,
            "Distance should be non-negative"
        );
        
        // Distance should be symmetric
        TestFramework::assert_true(
            approximately(distance(a, b), distance(b, a)),
            "Distance should be symmetric"
        );
        
        // Distance to self should be zero
        TestFramework::assert_true(
            approximately(distance(a, a), 0.0f),
            "Distance to self should be zero"
        );
    }
    
    TestFramework::pass_test();
}

int main() {
    std::cout << "=== Math Property Tests ===\n\n";
    
    try {
        test_direction_vector_calculation();
        test_world_to_screen_transformation();
        test_vec2_operations();
        test_interpolation();
        test_angle_functions();
        test_utility_functions();
        
        TestFramework::print_summary();
        return TestFramework::all_tests_passed() ? 0 : 1;
        
    } catch (const std::exception& e) {
        std::cout << "Test failed with exception: " << e.what() << std::endl;
        TestFramework::print_summary();
        return 1;
    }
}