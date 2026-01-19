/**
 * @file test_math.cpp
 * @brief Unit tests for math utilities
 */

#include "../shared/math.hpp"
#include <cassert>
#include <iostream>
#include <cmath>

using namespace agar;

void testVec2BasicOperations() {
    std::cout << "Testing Vec2 basic operations..." << std::endl;
    
    // Test constructors
    Vec2 v1;
    assert(v1.x == 0.0f && v1.y == 0.0f);
    
    Vec2 v2(3.0f, 4.0f);
    assert(v2.x == 3.0f && v2.y == 4.0f);
    
    // Test arithmetic operations
    Vec2 v3 = v2 + Vec2(1.0f, 2.0f);
    assert(v3.x == 4.0f && v3.y == 6.0f);
    
    Vec2 v4 = v2 - Vec2(1.0f, 1.0f);
    assert(v4.x == 2.0f && v4.y == 3.0f);
    
    Vec2 v5 = v2 * 2.0f;
    assert(v5.x == 6.0f && v5.y == 8.0f);
    
    Vec2 v6 = v2 / 2.0f;
    assert(v6.x == 1.5f && v6.y == 2.0f);
    
    // Test length calculation
    Vec2 v7(3.0f, 4.0f);
    assert(std::abs(v7.length() - 5.0f) < 1e-6f);
    assert(v7.lengthSquared() == 25.0f);
    
    std::cout << "Vec2 basic operations: PASSED" << std::endl;
}

void testVec2Normalization() {
    std::cout << "Testing Vec2 normalization..." << std::endl;
    
    Vec2 v1(3.0f, 4.0f);
    Vec2 normalized = v1.normalized();
    
    // Check that normalized vector has length 1
    assert(std::abs(normalized.length() - 1.0f) < 1e-6f);
    
    // Check that direction is preserved
    assert(std::abs(normalized.x - 0.6f) < 1e-6f);
    assert(std::abs(normalized.y - 0.8f) < 1e-6f);
    
    // Test zero vector normalization
    Vec2 zero(0.0f, 0.0f);
    Vec2 zeroNorm = zero.normalized();
    assert(zeroNorm.x == 0.0f && zeroNorm.y == 0.0f);
    
    std::cout << "Vec2 normalization: PASSED" << std::endl;
}

void testCollisionDetection() {
    std::cout << "Testing collision detection..." << std::endl;
    
    // Test circle collision - overlapping circles
    Vec2 pos1(0.0f, 0.0f);
    Vec2 pos2(3.0f, 0.0f);
    assert(circleCollision(pos1, 2.0f, pos2, 2.0f)); // Should collide
    
    // Test circle collision - non-overlapping circles
    Vec2 pos3(0.0f, 0.0f);
    Vec2 pos4(5.0f, 0.0f);
    assert(!circleCollision(pos3, 2.0f, pos4, 2.0f)); // Should not collide
    
    // Test point in circle
    Vec2 center(0.0f, 0.0f);
    Vec2 point1(1.0f, 1.0f);
    Vec2 point2(3.0f, 3.0f);
    assert(pointInCircle(point1, center, 2.0f)); // Should be inside
    assert(!pointInCircle(point2, center, 2.0f)); // Should be outside
    
    std::cout << "Collision detection: PASSED" << std::endl;
}

void testBoundaryUtilities() {
    std::cout << "Testing boundary utilities..." << std::endl;
    
    Vec2 minBounds(0.0f, 0.0f);
    Vec2 maxBounds(100.0f, 100.0f);
    
    // Test circle in bounds
    Vec2 center1(50.0f, 50.0f);
    assert(circleInBounds(center1, 10.0f, minBounds, maxBounds));
    
    Vec2 center2(5.0f, 5.0f);
    assert(!circleInBounds(center2, 10.0f, minBounds, maxBounds)); // Too close to edge
    
    // Test clamping
    Vec2 outsidePos(-10.0f, 110.0f);
    Vec2 clamped = clampCircleToBounds(outsidePos, 5.0f, minBounds, maxBounds);
    assert(clamped.x == 5.0f && clamped.y == 95.0f);
    
    std::cout << "Boundary utilities: PASSED" << std::endl;
}

void testGameSpecificMath() {
    std::cout << "Testing game-specific math..." << std::endl;
    
    // Test radius calculation from mass
    float mass = 10.0f;
    float radius = calculateRadiusFromMass(mass);
    assert(radius > 0.0f);
    
    // Test speed calculation from mass
    float speed = calculateSpeedFromMass(mass, 200.0f);
    assert(speed > 0.0f);
    assert(speed < 200.0f); // Should be less than base speed for mass > 1
    
    // Test input validation
    Vec2 validVec(1.0f, 2.0f);
    assert(validVec.isValid());
    
    Vec2 invalidVec(std::numeric_limits<float>::quiet_NaN(), 2.0f);
    assert(!invalidVec.isValid());
    
    std::cout << "Game-specific math: PASSED" << std::endl;
}

int main() {
    std::cout << "Running math utilities tests..." << std::endl;
    
    try {
        testVec2BasicOperations();
        testVec2Normalization();
        testCollisionDetection();
        testBoundaryUtilities();
        testGameSpecificMath();
        
        std::cout << "\nAll tests PASSED!" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "Test failed with unknown exception" << std::endl;
        return 1;
    }
}