/**
 * @file manual_vec2_property_check.cpp
 * @brief Manual verification of Vec2 property tests
 * 
 * This file provides a simple way to manually verify that the Vec2
 * implementation satisfies key mathematical properties without requiring
 * the full RapidCheck framework.
 */

#include "../include/agar_server/math_utils.hpp"
#include <iostream>
#include <cassert>
#include <random>
#include <cmath>
#include <limits>

using namespace agar;

// Simple random number generation for manual testing
class SimpleRandom {
private:
    std::mt19937 gen;
    std::uniform_real_distribution<float> floatDist;
    
public:
    SimpleRandom() : gen(std::random_device{}()), floatDist(-100.0f, 100.0f) {}
    
    float randomFloat() { return floatDist(gen); }
    float randomPositiveFloat() { 
        std::uniform_real_distribution<float> posDist(0.1f, 100.0f);
        return posDist(gen); 
    }
    Vec2 randomVec2() { return Vec2(randomFloat(), randomFloat()); }
    Vec2 randomNonZeroVec2() {
        Vec2 v;
        do {
            v = randomVec2();
        } while (v.lengthSquared() < 1e-6f);
        return v;
    }
};

static SimpleRandom rng;

// Test helper
bool floatEqual(float a, float b, float epsilon = 1e-5f) {
    return std::abs(a - b) < epsilon;
}

// Property test functions
bool testAdditionCommutative(int iterations = 100) {
    std::cout << "Testing addition commutativity..." << std::endl;
    
    for (int i = 0; i < iterations; ++i) {
        Vec2 a = rng.randomVec2();
        Vec2 b = rng.randomVec2();
        
        Vec2 result1 = a + b;
        Vec2 result2 = b + a;
        
        if (!floatEqual(result1.x, result2.x) || !floatEqual(result1.y, result2.y)) {
            std::cout << "FAILED: a + b != b + a for a=(" << a.x << "," << a.y 
                      << "), b=(" << b.x << "," << b.y << ")" << std::endl;
            return false;
        }
    }
    
    std::cout << "PASSED: Addition is commutative (" << iterations << " tests)" << std::endl;
    return true;
}

bool testNormalizationLength(int iterations = 100) {
    std::cout << "Testing normalization produces unit length..." << std::endl;
    
    for (int i = 0; i < iterations; ++i) {
        Vec2 v = rng.randomNonZeroVec2();
        Vec2 normalized = v.normalized();
        
        float length = normalized.length();
        if (!floatEqual(length, 1.0f)) {
            std::cout << "FAILED: normalized vector length = " << length 
                      << " for v=(" << v.x << "," << v.y << ")" << std::endl;
            return false;
        }
    }
    
    std::cout << "PASSED: Normalization produces unit length (" << iterations << " tests)" << std::endl;
    return true;
}

bool testCollisionSymmetry(int iterations = 100) {
    std::cout << "Testing collision detection symmetry..." << std::endl;
    
    for (int i = 0; i < iterations; ++i) {
        Vec2 pos1 = rng.randomVec2();
        Vec2 pos2 = rng.randomVec2();
        float r1 = rng.randomPositiveFloat();
        float r2 = rng.randomPositiveFloat();
        
        bool collision1 = circleCollision(pos1, r1, pos2, r2);
        bool collision2 = circleCollision(pos2, r2, pos1, r1);
        
        if (collision1 != collision2) {
            std::cout << "FAILED: collision asymmetry for pos1=(" << pos1.x << "," << pos1.y 
                      << "), pos2=(" << pos2.x << "," << pos2.y << ")" << std::endl;
            return false;
        }
    }
    
    std::cout << "PASSED: Collision detection is symmetric (" << iterations << " tests)" << std::endl;
    return true;
}

bool testTriangleInequality(int iterations = 100) {
    std::cout << "Testing triangle inequality..." << std::endl;
    
    for (int i = 0; i < iterations; ++i) {
        Vec2 a = rng.randomVec2();
        Vec2 b = rng.randomVec2();
        
        float sumLength = (a + b).length();
        float lengthSum = a.length() + b.length();
        
        if (sumLength > lengthSum + 1e-5f) {
            std::cout << "FAILED: triangle inequality violated for a=(" << a.x << "," << a.y 
                      << "), b=(" << b.x << "," << b.y << ")" << std::endl;
            std::cout << "  |a + b| = " << sumLength << ", |a| + |b| = " << lengthSum << std::endl;
            return false;
        }
    }
    
    std::cout << "PASSED: Triangle inequality holds (" << iterations << " tests)" << std::endl;
    return true;
}

bool testBoundaryClampingCorrectness(int iterations = 100) {
    std::cout << "Testing boundary clamping correctness..." << std::endl;
    
    Vec2 minBounds(-50.0f, -50.0f);
    Vec2 maxBounds(50.0f, 50.0f);
    
    for (int i = 0; i < iterations; ++i) {
        Vec2 center = rng.randomVec2();
        float radius = rng.randomPositiveFloat();
        
        Vec2 clamped = clampCircleToBounds(center, radius, minBounds, maxBounds);
        
        if (!circleInBounds(clamped, radius, minBounds, maxBounds)) {
            std::cout << "FAILED: clamped circle not in bounds for center=(" << center.x << "," << center.y 
                      << "), radius=" << radius << std::endl;
            std::cout << "  clamped=(" << clamped.x << "," << clamped.y << ")" << std::endl;
            return false;
        }
    }
    
    std::cout << "PASSED: Boundary clamping keeps circles in bounds (" << iterations << " tests)" << std::endl;
    return true;
}

bool testMassRadiusMonotonicity(int iterations = 100) {
    std::cout << "Testing mass-radius monotonicity..." << std::endl;
    
    for (int i = 0; i < iterations; ++i) {
        float mass1 = rng.randomPositiveFloat();
        float mass2 = rng.randomPositiveFloat();
        
        if (mass1 == mass2) continue; // Skip equal masses
        
        float radius1 = calculateRadiusFromMass(mass1);
        float radius2 = calculateRadiusFromMass(mass2);
        
        if ((mass1 < mass2 && radius1 >= radius2) || (mass1 > mass2 && radius1 <= radius2)) {
            std::cout << "FAILED: mass-radius monotonicity violated for mass1=" << mass1 
                      << ", mass2=" << mass2 << std::endl;
            std::cout << "  radius1=" << radius1 << ", radius2=" << radius2 << std::endl;
            return false;
        }
    }
    
    std::cout << "PASSED: Mass-radius relationship is monotonic (" << iterations << " tests)" << std::endl;
    return true;
}

bool testInputValidation() {
    std::cout << "Testing input validation..." << std::endl;
    
    // Test NaN detection
    Vec2 nanVec(std::numeric_limits<float>::quiet_NaN(), 1.0f);
    if (nanVec.isValid()) {
        std::cout << "FAILED: NaN vector reported as valid" << std::endl;
        return false;
    }
    
    // Test infinity detection
    Vec2 infVec(std::numeric_limits<float>::infinity(), 1.0f);
    if (infVec.isValid()) {
        std::cout << "FAILED: Infinity vector reported as valid" << std::endl;
        return false;
    }
    
    // Test valid vector
    Vec2 validVec(1.0f, 2.0f);
    if (!validVec.isValid()) {
        std::cout << "FAILED: Valid vector reported as invalid" << std::endl;
        return false;
    }
    
    // Test safe normalization
    Vec2 safeNorm = safeNormalize(nanVec);
    if (safeNorm.x != 0.0f || safeNorm.y != 0.0f) {
        std::cout << "FAILED: Safe normalization didn't return zero vector for NaN input" << std::endl;
        return false;
    }
    
    std::cout << "PASSED: Input validation works correctly" << std::endl;
    return true;
}

int main() {
    std::cout << "=== Manual Vec2 Property Verification ===" << std::endl;
    std::cout << "**Validates: Requirements 1.3, 4.1**" << std::endl;
    std::cout << std::endl;
    
    bool allPassed = true;
    
    // Run property tests
    allPassed &= testAdditionCommutative();
    allPassed &= testNormalizationLength();
    allPassed &= testCollisionSymmetry();
    allPassed &= testTriangleInequality();
    allPassed &= testBoundaryClampingCorrectness();
    allPassed &= testMassRadiusMonotonicity();
    allPassed &= testInputValidation();
    
    std::cout << std::endl;
    if (allPassed) {
        std::cout << "🎉 ALL PROPERTY TESTS PASSED!" << std::endl;
        std::cout << "Vec2 operations preserve mathematical properties correctly." << std::endl;
        return 0;
    } else {
        std::cout << "❌ SOME PROPERTY TESTS FAILED!" << std::endl;
        std::cout << "Vec2 implementation may have issues." << std::endl;
        return 1;
    }
}