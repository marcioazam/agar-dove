/**
 * @file property_test_vec2.cpp
 * @brief Property-based tests for Vec2 operations using RapidCheck
 * 
 * **Feature: agar-lite-server, Property 1: Vector operations preserve mathematical properties**
 * **Validates: Requirements 1.3, 4.1**
 * 
 * This file contains property-based tests that verify Vec2 operations maintain
 * mathematical correctness across randomized inputs. Tests cover arithmetic
 * operations, normalization, collision detection, and boundary utilities.
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../include/agar_server/math_utils.hpp"
#include <cmath>
#include <limits>

using namespace agar;

// Custom generators for Vec2 and related types
namespace rc {

// Generator for valid Vec2 (no NaN/infinity)
template<>
struct Arbitrary<Vec2> {
    static Gen<Vec2> arbitrary() {
        return gen::construct<Vec2>(
            gen::inRange(-1000.0f, 1000.0f),
            gen::inRange(-1000.0f, 1000.0f)
        );
    }
};

// Generator for non-zero Vec2 (for normalization tests)
Gen<Vec2> nonZeroVec2() {
    return gen::suchThat(gen::arbitrary<Vec2>(), [](const Vec2& v) {
        return v.lengthSquared() > 1e-6f;
    });
}

// Generator for positive floats
Gen<float> positiveFloat() {
    return gen::inRange(0.1f, 100.0f);
}

// Generator for small positive floats (for radius)
Gen<float> smallPositiveFloat() {
    return gen::inRange(0.1f, 10.0f);
}

// Generator for normalized direction vectors
Gen<Vec2> normalizedVec2() {
    return gen::map(gen::inRange(0.0f, 2.0f * 3.14159f), [](float angle) {
        return Vec2(std::cos(angle), std::sin(angle));
    });
}

} // namespace rc

TEST_CASE("Property 1: Vector operations preserve mathematical properties", "[property][vec2]") {
    
    SECTION("Vec2 arithmetic operations preserve mathematical properties") {
        
        // Property: Addition is commutative (a + b = b + a)
        rc::check("Addition is commutative", [](const Vec2& a, const Vec2& b) {
            Vec2 result1 = a + b;
            Vec2 result2 = b + a;
            RC_ASSERT(std::abs(result1.x - result2.x) < 1e-5f);
            RC_ASSERT(std::abs(result1.y - result2.y) < 1e-5f);
        });
        
        // Property: Addition is associative ((a + b) + c = a + (b + c))
        rc::check("Addition is associative", [](const Vec2& a, const Vec2& b, const Vec2& c) {
            Vec2 result1 = (a + b) + c;
            Vec2 result2 = a + (b + c);
            RC_ASSERT(std::abs(result1.x - result2.x) < 1e-5f);
            RC_ASSERT(std::abs(result1.y - result2.y) < 1e-5f);
        });
        
        // Property: Addition identity (a + 0 = a)
        rc::check("Addition identity", [](const Vec2& a) {
            Vec2 zero(0.0f, 0.0f);
            Vec2 result = a + zero;
            RC_ASSERT(std::abs(result.x - a.x) < 1e-5f);
            RC_ASSERT(std::abs(result.y - a.y) < 1e-5f);
        });
        
        // Property: Subtraction inverse (a - a = 0)
        rc::check("Subtraction inverse", [](const Vec2& a) {
            Vec2 result = a - a;
            RC_ASSERT(std::abs(result.x) < 1e-5f);
            RC_ASSERT(std::abs(result.y) < 1e-5f);
        });
        
        // Property: Scalar multiplication distributivity (s * (a + b) = s * a + s * b)
        rc::check("Scalar multiplication distributivity", [](const Vec2& a, const Vec2& b, float s) {
            RC_PRE(std::isfinite(s) && std::abs(s) < 100.0f);
            
            Vec2 result1 = s * (a + b);
            Vec2 result2 = s * a + s * b;
            RC_ASSERT(std::abs(result1.x - result2.x) < 1e-4f);
            RC_ASSERT(std::abs(result1.y - result2.y) < 1e-4f);
        });
        
        // Property: Scalar multiplication associativity ((s1 * s2) * a = s1 * (s2 * a))
        rc::check("Scalar multiplication associativity", [](const Vec2& a, float s1, float s2) {
            RC_PRE(std::isfinite(s1) && std::isfinite(s2));
            RC_PRE(std::abs(s1) < 10.0f && std::abs(s2) < 10.0f);
            
            Vec2 result1 = (s1 * s2) * a;
            Vec2 result2 = s1 * (s2 * a);
            RC_ASSERT(std::abs(result1.x - result2.x) < 1e-4f);
            RC_ASSERT(std::abs(result1.y - result2.y) < 1e-4f);
        });
    }
    
    SECTION("Vec2 length and normalization properties") {
        
        // Property: Length is always non-negative
        rc::check("Length is non-negative", [](const Vec2& v) {
            RC_ASSERT(v.length() >= 0.0f);
            RC_ASSERT(v.lengthSquared() >= 0.0f);
        });
        
        // Property: Length squared equals dot product with self
        rc::check("Length squared equals self dot product", [](const Vec2& v) {
            float lengthSq = v.lengthSquared();
            float dotSelf = v.dot(v);
            RC_ASSERT(std::abs(lengthSq - dotSelf) < 1e-5f);
        });
        
        // Property: Normalized vector has length 1 (for non-zero vectors)
        rc::check("Normalized vector has unit length", []() {
            Vec2 v = *rc::gen::nonZeroVec2();
            Vec2 normalized = v.normalized();
            RC_ASSERT(std::abs(normalized.length() - 1.0f) < 1e-5f);
        });
        
        // Property: Normalization preserves direction (proportional components)
        rc::check("Normalization preserves direction", []() {
            Vec2 v = *rc::gen::nonZeroVec2();
            Vec2 normalized = v.normalized();
            float originalLength = v.length();
            
            // Check that normalized vector is proportional to original
            RC_ASSERT(std::abs(normalized.x - v.x / originalLength) < 1e-5f);
            RC_ASSERT(std::abs(normalized.y - v.y / originalLength) < 1e-5f);
        });
        
        // Property: Zero vector normalization returns zero vector
        rc::check("Zero vector normalization", []() {
            Vec2 zero(0.0f, 0.0f);
            Vec2 normalized = zero.normalized();
            RC_ASSERT(normalized.x == 0.0f);
            RC_ASSERT(normalized.y == 0.0f);
        });
        
        // Property: Distance is symmetric (a.distanceTo(b) = b.distanceTo(a))
        rc::check("Distance is symmetric", [](const Vec2& a, const Vec2& b) {
            float dist1 = a.distanceTo(b);
            float dist2 = b.distanceTo(a);
            RC_ASSERT(std::abs(dist1 - dist2) < 1e-5f);
        });
        
        // Property: Triangle inequality (|a + b| <= |a| + |b|)
        rc::check("Triangle inequality", [](const Vec2& a, const Vec2& b) {
            float sumLength = (a + b).length();
            float lengthSum = a.length() + b.length();
            RC_ASSERT(sumLength <= lengthSum + 1e-5f);
        });
    }
    
    SECTION("Vec2 dot and cross product properties") {
        
        // Property: Dot product is commutative (a · b = b · a)
        rc::check("Dot product is commutative", [](const Vec2& a, const Vec2& b) {
            float dot1 = a.dot(b);
            float dot2 = b.dot(a);
            RC_ASSERT(std::abs(dot1 - dot2) < 1e-5f);
        });
        
        // Property: Dot product with self equals length squared
        rc::check("Dot product with self equals length squared", [](const Vec2& v) {
            float dotSelf = v.dot(v);
            float lengthSq = v.lengthSquared();
            RC_ASSERT(std::abs(dotSelf - lengthSq) < 1e-5f);
        });
        
        // Property: Cross product is anti-commutative (a × b = -(b × a))
        rc::check("Cross product is anti-commutative", [](const Vec2& a, const Vec2& b) {
            float cross1 = a.cross(b);
            float cross2 = b.cross(a);
            RC_ASSERT(std::abs(cross1 + cross2) < 1e-5f);
        });
        
        // Property: Cross product with self is zero
        rc::check("Cross product with self is zero", [](const Vec2& v) {
            float crossSelf = v.cross(v);
            RC_ASSERT(std::abs(crossSelf) < 1e-5f);
        });
    }
    
    SECTION("Collision detection properties") {
        
        // Property: Circle collision is symmetric
        rc::check("Circle collision is symmetric", [](const Vec2& pos1, const Vec2& pos2) {
            float r1 = *rc::gen::smallPositiveFloat();
            float r2 = *rc::gen::smallPositiveFloat();
            
            bool collision1 = circleCollision(pos1, r1, pos2, r2);
            bool collision2 = circleCollision(pos2, r2, pos1, r1);
            RC_ASSERT(collision1 == collision2);
        });
        
        // Property: Circle collision accuracy (distance <= radius sum)
        rc::check("Circle collision accuracy", [](const Vec2& pos1, const Vec2& pos2) {
            float r1 = *rc::gen::smallPositiveFloat();
            float r2 = *rc::gen::smallPositiveFloat();
            
            bool collision = circleCollision(pos1, r1, pos2, r2);
            float distance = pos1.distanceTo(pos2);
            float radiusSum = r1 + r2;
            
            if (collision) {
                RC_ASSERT(distance <= radiusSum + 1e-5f);
            } else {
                RC_ASSERT(distance > radiusSum - 1e-5f);
            }
        });
        
        // Property: Point in circle consistency
        rc::check("Point in circle consistency", [](const Vec2& point, const Vec2& center) {
            float radius = *rc::gen::smallPositiveFloat();
            
            bool inside = pointInCircle(point, center, radius);
            float distance = point.distanceTo(center);
            
            if (inside) {
                RC_ASSERT(distance <= radius + 1e-5f);
            } else {
                RC_ASSERT(distance > radius - 1e-5f);
            }
        });
        
        // Property: Self collision (circle always collides with itself)
        rc::check("Self collision", [](const Vec2& pos) {
            float radius = *rc::gen::smallPositiveFloat();
            RC_ASSERT(circleCollision(pos, radius, pos, radius));
        });
    }
    
    SECTION("Boundary and clamping properties") {
        
        // Property: Clamped vector is within bounds
        rc::check("Clamped vector is within bounds", [](const Vec2& v, const Vec2& minBounds, const Vec2& maxBounds) {
            RC_PRE(minBounds.x <= maxBounds.x && minBounds.y <= maxBounds.y);
            
            Vec2 clamped = v.clamped(minBounds, maxBounds);
            RC_ASSERT(clamped.x >= minBounds.x - 1e-5f);
            RC_ASSERT(clamped.x <= maxBounds.x + 1e-5f);
            RC_ASSERT(clamped.y >= minBounds.y - 1e-5f);
            RC_ASSERT(clamped.y <= maxBounds.y + 1e-5f);
        });
        
        // Property: Circle clamping keeps circle within bounds
        rc::check("Circle clamping keeps circle within bounds", [](const Vec2& center) {
            float radius = *rc::gen::smallPositiveFloat();
            Vec2 minBounds(-100.0f, -100.0f);
            Vec2 maxBounds(100.0f, 100.0f);
            
            Vec2 clamped = clampCircleToBounds(center, radius, minBounds, maxBounds);
            RC_ASSERT(circleInBounds(clamped, radius, minBounds, maxBounds));
        });
        
        // Property: Circle in bounds consistency
        rc::check("Circle in bounds consistency", [](const Vec2& center) {
            float radius = *rc::gen::smallPositiveFloat();
            Vec2 minBounds(-50.0f, -50.0f);
            Vec2 maxBounds(50.0f, 50.0f);
            
            bool inBounds = circleInBounds(center, radius, minBounds, maxBounds);
            
            if (inBounds) {
                RC_ASSERT(center.x - radius >= minBounds.x - 1e-5f);
                RC_ASSERT(center.y - radius >= minBounds.y - 1e-5f);
                RC_ASSERT(center.x + radius <= maxBounds.x + 1e-5f);
                RC_ASSERT(center.y + radius <= maxBounds.y + 1e-5f);
            }
        });
    }
    
    SECTION("Input validation and safety properties") {
        
        // Property: Valid vectors remain valid after operations
        rc::check("Valid vectors remain valid after operations", [](const Vec2& a, const Vec2& b, float s) {
            RC_PRE(a.isValid() && b.isValid() && std::isfinite(s) && std::abs(s) < 100.0f);
            
            RC_ASSERT((a + b).isValid());
            RC_ASSERT((a - b).isValid());
            RC_ASSERT((a * s).isValid());
            if (s != 0.0f) {
                RC_ASSERT((a / s).isValid());
            }
        });
        
        // Property: Safe normalization handles invalid input
        rc::check("Safe normalization handles invalid input", []() {
            Vec2 nanVec(std::numeric_limits<float>::quiet_NaN(), 1.0f);
            Vec2 infVec(std::numeric_limits<float>::infinity(), 1.0f);
            
            Vec2 safeNan = safeNormalize(nanVec);
            Vec2 safeInf = safeNormalize(infVec);
            
            RC_ASSERT(safeNan.x == 0.0f && safeNan.y == 0.0f);
            RC_ASSERT(safeInf.x == 0.0f && safeInf.y == 0.0f);
        });
        
        // Property: Component clamping works correctly
        rc::check("Component clamping works correctly", [](const Vec2& v, float minVal, float maxVal) {
            RC_PRE(minVal <= maxVal);
            
            Vec2 clamped = clampComponents(v, minVal, maxVal);
            RC_ASSERT(clamped.x >= minVal - 1e-5f);
            RC_ASSERT(clamped.x <= maxVal + 1e-5f);
            RC_ASSERT(clamped.y >= minVal - 1e-5f);
            RC_ASSERT(clamped.y <= maxVal + 1e-5f);
        });
    }
    
    SECTION("Game-specific math properties") {
        
        // Property: Mass-radius relationship is monotonic
        rc::check("Mass-radius relationship is monotonic", [](float mass1, float mass2) {
            RC_PRE(mass1 > 0.0f && mass2 > 0.0f && mass1 < 1000.0f && mass2 < 1000.0f);
            
            float radius1 = calculateRadiusFromMass(mass1);
            float radius2 = calculateRadiusFromMass(mass2);
            
            if (mass1 < mass2) {
                RC_ASSERT(radius1 < radius2);
            } else if (mass1 > mass2) {
                RC_ASSERT(radius1 > radius2);
            } else {
                RC_ASSERT(std::abs(radius1 - radius2) < 1e-5f);
            }
        });
        
        // Property: Speed-mass relationship is inverse monotonic
        rc::check("Speed-mass relationship is inverse monotonic", [](float mass1, float mass2) {
            RC_PRE(mass1 > 0.0f && mass2 > 0.0f && mass1 < 1000.0f && mass2 < 1000.0f);
            
            float speed1 = calculateSpeedFromMass(mass1, 200.0f);
            float speed2 = calculateSpeedFromMass(mass2, 200.0f);
            
            if (mass1 < mass2) {
                RC_ASSERT(speed1 > speed2);
            } else if (mass1 > mass2) {
                RC_ASSERT(speed1 < speed2);
            } else {
                RC_ASSERT(std::abs(speed1 - speed2) < 1e-5f);
            }
        });
        
        // Property: Movement with bounds keeps entity within world
        rc::check("Movement with bounds keeps entity within world", [](const Vec2& pos, const Vec2& velocity) {
            float radius = *rc::gen::smallPositiveFloat();
            float deltaTime = *rc::gen::inRange(0.01f, 0.1f);
            Vec2 worldMin(-100.0f, -100.0f);
            Vec2 worldMax(100.0f, 100.0f);
            
            Vec2 newPos = applyMovementWithBounds(pos, velocity, deltaTime, radius, worldMin, worldMax);
            RC_ASSERT(circleInBounds(newPos, radius, worldMin, worldMax));
        });
    }
}