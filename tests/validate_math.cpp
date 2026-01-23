/**
 * @file validate_math.cpp
 * @brief Validation tests for math utilities (syntax and logic check)
 * 
 * This file contains validation tests that can be used to verify
 * the mathematical correctness of the Vec2 implementation.
 */

#include "../include/agar_server/math_utils.hpp"
#include <iostream>
#include <cassert>
#include <cmath>

using namespace agar;

// Test helper function
bool floatEqual(float a, float b, float epsilon = 1e-6f) {
    return std::abs(a - b) < epsilon;
}

void validateVec2Construction() {
    // Test default constructor
    Vec2 v1;
    assert(v1.x == 0.0f && v1.y == 0.0f);
    
    // Test parameterized constructor
    Vec2 v2(3.0f, 4.0f);
    assert(v2.x == 3.0f && v2.y == 4.0f);
    
    std::cout << "✓ Vec2 construction validation passed" << std::endl;
}

void validateVec2Arithmetic() {
    Vec2 a(2.0f, 3.0f);
    Vec2 b(1.0f, 2.0f);
    
    // Addition
    Vec2 sum = a + b;
    assert(sum.x == 3.0f && sum.y == 5.0f);
    
    // Subtraction
    Vec2 diff = a - b;
    assert(diff.x == 1.0f && diff.y == 1.0f);
    
    // Scalar multiplication
    Vec2 scaled = a * 2.0f;
    assert(scaled.x == 4.0f && scaled.y == 6.0f);
    
    // Scalar division
    Vec2 divided = a / 2.0f;
    assert(divided.x == 1.0f && divided.y == 1.5f);
    
    // Division by zero protection
    Vec2 divByZero = a / 0.0f;
    assert(divByZero.x == 0.0f && divByZero.y == 0.0f);
    
    std::cout << "✓ Vec2 arithmetic validation passed" << std::endl;
}

void validateVec2Length() {
    // Test Pythagorean theorem: 3-4-5 triangle
    Vec2 v(3.0f, 4.0f);
    assert(floatEqual(v.length(), 5.0f));
    assert(floatEqual(v.lengthSquared(), 25.0f));
    
    // Test zero vector
    Vec2 zero(0.0f, 0.0f);
    assert(zero.length() == 0.0f);
    assert(zero.lengthSquared() == 0.0f);
    
    std::cout << "✓ Vec2 length validation passed" << std::endl;
}

void validateVec2Normalization() {
    Vec2 v(3.0f, 4.0f);
    Vec2 normalized = v.normalized();
    
    // Normalized vector should have length 1
    assert(floatEqual(normalized.length(), 1.0f));
    
    // Direction should be preserved (proportional)
    assert(floatEqual(normalized.x, 0.6f));
    assert(floatEqual(normalized.y, 0.8f));
    
    // Zero vector normalization
    Vec2 zero(0.0f, 0.0f);
    Vec2 zeroNorm = zero.normalized();
    assert(zeroNorm.x == 0.0f && zeroNorm.y == 0.0f);
    
    std::cout << "✓ Vec2 normalization validation passed" << std::endl;
}

void validateCollisionDetection() {
    // Test overlapping circles
    Vec2 pos1(0.0f, 0.0f);
    Vec2 pos2(3.0f, 0.0f);
    assert(circleCollision(pos1, 2.0f, pos2, 2.0f)); // Distance = 3, radii sum = 4
    
    // Test non-overlapping circles
    Vec2 pos3(0.0f, 0.0f);
    Vec2 pos4(5.0f, 0.0f);
    assert(!circleCollision(pos3, 2.0f, pos4, 2.0f)); // Distance = 5, radii sum = 4
    
    // Test touching circles (edge case)
    Vec2 pos5(0.0f, 0.0f);
    Vec2 pos6(4.0f, 0.0f);
    assert(circleCollision(pos5, 2.0f, pos6, 2.0f)); // Distance = 4, radii sum = 4
    
    std::cout << "✓ Collision detection validation passed" << std::endl;
}

void validateBoundaryUtilities() {
    Vec2 minBounds(0.0f, 0.0f);
    Vec2 maxBounds(100.0f, 100.0f);
    
    // Test circle completely within bounds
    Vec2 center1(50.0f, 50.0f);
    assert(circleInBounds(center1, 10.0f, minBounds, maxBounds));
    
    // Test circle partially outside bounds
    Vec2 center2(5.0f, 5.0f);
    assert(!circleInBounds(center2, 10.0f, minBounds, maxBounds));
    
    // Test clamping
    Vec2 outsidePos(-10.0f, 110.0f);
    Vec2 clamped = clampCircleToBounds(outsidePos, 5.0f, minBounds, maxBounds);
    assert(clamped.x == 5.0f && clamped.y == 95.0f);
    
    std::cout << "✓ Boundary utilities validation passed" << std::endl;
}

void validateGameMath() {
    // Test radius calculation from mass
    float mass = 10.0f;
    float radius = calculateRadiusFromMass(mass);
    
    // Radius should be positive and reasonable
    assert(radius > 0.0f);
    
    // Test that larger mass gives larger radius
    float largerMass = 40.0f;
    float largerRadius = calculateRadiusFromMass(largerMass);
    assert(largerRadius > radius);
    
    // Test speed calculation
    float speed = calculateSpeedFromMass(mass, 200.0f);
    assert(speed > 0.0f);
    
    // Larger mass should give slower speed
    float slowerSpeed = calculateSpeedFromMass(largerMass, 200.0f);
    assert(slowerSpeed < speed);
    
    std::cout << "✓ Game math validation passed" << std::endl;
}

void validateInputSafety() {
    // Test NaN detection
    Vec2 nanVec(std::numeric_limits<float>::quiet_NaN(), 2.0f);
    assert(!nanVec.isValid());
    
    // Test infinity detection
    Vec2 infVec(std::numeric_limits<float>::infinity(), 2.0f);
    assert(!infVec.isValid());
    
    // Test valid vector
    Vec2 validVec(1.0f, 2.0f);
    assert(validVec.isValid());
    
    // Test safe normalization with invalid input
    Vec2 safeNorm = safeNormalize(nanVec);
    assert(safeNorm.x == 0.0f && safeNorm.y == 0.0f);
    
    std::cout << "✓ Input safety validation passed" << std::endl;
}

int main() {
    std::cout << "=== Math Utilities Validation ===" << std::endl;
    
    try {
        validateVec2Construction();
        validateVec2Arithmetic();
        validateVec2Length();
        validateVec2Normalization();
        validateCollisionDetection();
        validateBoundaryUtilities();
        validateGameMath();
        validateInputSafety();
        
        std::cout << "\n🎉 All validations PASSED!" << std::endl;
        std::cout << "The math utilities implementation appears correct." << std::endl;
        
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "❌ Validation failed: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "❌ Validation failed with unknown error" << std::endl;
        return 1;
    }
}