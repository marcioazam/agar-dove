/**
 * @file property_test_mass_radius_speed.cpp
 * @brief Property-based tests for mass-radius-speed relationship using RapidCheck
 * 
 * **Feature: agar-lite-server, Property 3: Mass-Radius-Speed Relationship**
 * **Validates: Requirements 2.3**
 * 
 * This file contains property-based tests that verify the mass-radius-speed
 * relationship in Player entities follows the correct mathematical properties:
 * - Area-based radius scaling: radius = sqrt(mass / π) * 2.0
 * - Inverse square root speed scaling: speed = baseSpeed / sqrt(mass)
 * - Monotonic relationships between mass, radius, and speed
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../src/core/entities/entity.hpp"
#include "../include/agar_server/math_utils.hpp"
#include <cmath>
#include <limits>

using namespace agar;

// Custom generators for mass-radius-speed testing
namespace rc {

// Generator for valid mass values (positive, reasonable range)
Gen<float> validMass() {
    return gen::inRange(0.1f, 1000.0f);
}

// Generator for small mass increments
Gen<float> massIncrement() {
    return gen::inRange(0.1f, 50.0f);
}

// Generator for base speed values
Gen<float> baseSpeed() {
    return gen::inRange(50.0f, 500.0f);
}

// Generator for position (for Player creation)
Gen<Vec2> validPosition() {
    return gen::construct<Vec2>(
        gen::inRange(-1000.0f, 1000.0f),
        gen::inRange(-1000.0f, 1000.0f)
    );
}

} // namespace rc

TEST_CASE("Property 3: Mass-Radius-Speed Relationship", "[property][entity][mass]") {
    
    SECTION("Area-based radius scaling properties") {
        
        // Property: Radius increases monotonically with mass
        rc::check("Radius increases monotonically with mass", [](float mass1, float mass2) {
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
        
        // Property: Radius follows area-based scaling formula
        rc::check("Radius follows area-based scaling formula", []() {
            float mass = *rc::gen::validMass();
            
            float calculatedRadius = calculateRadiusFromMass(mass);
            float expectedRadius = std::sqrt(mass / PI) * 2.0f;
            
            RC_ASSERT(std::abs(calculatedRadius - expectedRadius) < 1e-5f);
        });
        
        // Property: Quadratic mass relationship (4x mass = 2x radius)
        rc::check("Quadratic mass relationship", []() {
            float baseMass = *rc::gen::validMass();
            float quadrupleMass = baseMass * 4.0f;
            
            float baseRadius = calculateRadiusFromMass(baseMass);
            float quadrupleRadius = calculateRadiusFromMass(quadrupleMass);
            
            float radiusRatio = quadrupleRadius / baseRadius;
            RC_ASSERT(std::abs(radiusRatio - 2.0f) < 1e-4f);
        });
        
        // Property: Area scales linearly with mass
        rc::check("Area scales linearly with mass", []() {
            float mass1 = *rc::gen::validMass();
            float mass2 = mass1 * 2.0f;
            
            float radius1 = calculateRadiusFromMass(mass1);
            float radius2 = calculateRadiusFromMass(mass2);
            
            float area1 = PI * radius1 * radius1;
            float area2 = PI * radius2 * radius2;
            
            float areaRatio = area2 / area1;
            RC_ASSERT(std::abs(areaRatio - 2.0f) < 1e-4f);
        });
    }
    
    SECTION("Inverse square root speed scaling properties") {
        
        // Property: Speed decreases monotonically with mass
        rc::check("Speed decreases monotonically with mass", [](float mass1, float mass2) {
            RC_PRE(mass1 > 0.0f && mass2 > 0.0f && mass1 < 1000.0f && mass2 < 1000.0f);
            
            float baseSpeed = 200.0f;
            float speed1 = calculateSpeedFromMass(mass1, baseSpeed);
            float speed2 = calculateSpeedFromMass(mass2, baseSpeed);
            
            if (mass1 < mass2) {
                RC_ASSERT(speed1 > speed2);
            } else if (mass1 > mass2) {
                RC_ASSERT(speed1 < speed2);
            } else {
                RC_ASSERT(std::abs(speed1 - speed2) < 1e-5f);
            }
        });
        
        // Property: Speed follows inverse square root formula
        rc::check("Speed follows inverse square root formula", []() {
            float mass = *rc::gen::validMass();
            float baseSpeed = *rc::gen::baseSpeed();
            
            float calculatedSpeed = calculateSpeedFromMass(mass, baseSpeed);
            float expectedSpeed = baseSpeed / std::sqrt(mass);
            
            RC_ASSERT(std::abs(calculatedSpeed - expectedSpeed) < 1e-5f);
        });
        
        // Property: Inverse square root relationship (4x mass = 0.5x speed)
        rc::check("Inverse square root relationship", []() {
            float baseMass = *rc::gen::validMass();
            float quadrupleMass = baseMass * 4.0f;
            float baseSpeed = *rc::gen::baseSpeed();
            
            float speed1 = calculateSpeedFromMass(baseMass, baseSpeed);
            float speed2 = calculateSpeedFromMass(quadrupleMass, baseSpeed);
            
            float speedRatio = speed1 / speed2;
            RC_ASSERT(std::abs(speedRatio - 2.0f) < 1e-4f);
        });
        
        // Property: Base speed scaling is linear
        rc::check("Base speed scaling is linear", []() {
            float mass = *rc::gen::validMass();
            float baseSpeed1 = *rc::gen::baseSpeed();
            float baseSpeed2 = baseSpeed1 * 2.0f;
            
            float speed1 = calculateSpeedFromMass(mass, baseSpeed1);
            float speed2 = calculateSpeedFromMass(mass, baseSpeed2);
            
            float speedRatio = speed2 / speed1;
            RC_ASSERT(std::abs(speedRatio - 2.0f) < 1e-4f);
        });
    }
    
    SECTION("Player entity mass-radius-speed integration") {
        
        // Property: Player radius matches calculated radius from mass
        rc::check("Player radius matches calculated radius from mass", []() {
            Vec2 pos = *rc::gen::validPosition();
            float mass = *rc::gen::validMass();
            
            Player player(1, pos, mass);
            float expectedRadius = calculateRadiusFromMass(mass);
            
            RC_ASSERT(std::abs(player.getRadius() - expectedRadius) < 1e-5f);
        });
        
        // Property: Player speed matches calculated speed from mass
        rc::check("Player speed matches calculated speed from mass", []() {
            Vec2 pos = *rc::gen::validPosition();
            float mass = *rc::gen::validMass();
            float baseSpeed = *rc::gen::baseSpeed();
            
            Player player(1, pos, mass);
            float expectedSpeed = calculateSpeedFromMass(mass, baseSpeed);
            
            RC_ASSERT(std::abs(player.getMaxSpeed(baseSpeed) - expectedSpeed) < 1e-5f);
        });
        
        // Property: Adding mass increases radius and decreases speed
        rc::check("Adding mass increases radius and decreases speed", []() {
            Vec2 pos = *rc::gen::validPosition();
            float initialMass = *rc::gen::validMass();
            float massIncrement = *rc::gen::massIncrement();
            float baseSpeed = *rc::gen::baseSpeed();
            
            Player player(1, pos, initialMass);
            float initialRadius = player.getRadius();
            float initialSpeed = player.getMaxSpeed(baseSpeed);
            
            player.addMass(massIncrement);
            float newRadius = player.getRadius();
            float newSpeed = player.getMaxSpeed(baseSpeed);
            
            RC_ASSERT(newRadius > initialRadius);
            RC_ASSERT(newSpeed < initialSpeed);
            RC_ASSERT(player.getMass() == initialMass + massIncrement);
        });
        
        // Property: Mass-radius-speed consistency after multiple additions
        rc::check("Mass-radius-speed consistency after multiple additions", []() {
            Vec2 pos = *rc::gen::validPosition();
            float initialMass = *rc::gen::validMass();
            float baseSpeed = *rc::gen::baseSpeed();
            
            Player player(1, pos, initialMass);
            
            // Add mass multiple times
            float totalMassAdded = 0.0f;
            for (int i = 0; i < 5; ++i) {
                float increment = *rc::gen::massIncrement();
                player.addMass(increment);
                totalMassAdded += increment;
            }
            
            float finalMass = initialMass + totalMassAdded;
            float expectedRadius = calculateRadiusFromMass(finalMass);
            float expectedSpeed = calculateSpeedFromMass(finalMass, baseSpeed);
            
            RC_ASSERT(std::abs(player.getMass() - finalMass) < 1e-5f);
            RC_ASSERT(std::abs(player.getRadius() - expectedRadius) < 1e-5f);
            RC_ASSERT(std::abs(player.getMaxSpeed(baseSpeed) - expectedSpeed) < 1e-5f);
        });
        
        // Property: Zero or negative mass addition has no effect
        rc::check("Zero or negative mass addition has no effect", []() {
            Vec2 pos = *rc::gen::validPosition();
            float initialMass = *rc::gen::validMass();
            
            Player player(1, pos, initialMass);
            float initialRadius = player.getRadius();
            float initialSpeed = player.getMaxSpeed();
            
            // Try adding zero mass
            player.addMass(0.0f);
            RC_ASSERT(std::abs(player.getMass() - initialMass) < 1e-5f);
            RC_ASSERT(std::abs(player.getRadius() - initialRadius) < 1e-5f);
            RC_ASSERT(std::abs(player.getMaxSpeed() - initialSpeed) < 1e-5f);
            
            // Try adding negative mass
            player.addMass(-5.0f);
            RC_ASSERT(std::abs(player.getMass() - initialMass) < 1e-5f);
            RC_ASSERT(std::abs(player.getRadius() - initialRadius) < 1e-5f);
            RC_ASSERT(std::abs(player.getMaxSpeed() - initialSpeed) < 1e-5f);
        });
    }
    
    SECTION("Mathematical relationship properties") {
        
        // Property: Radius-speed inverse relationship
        rc::check("Radius-speed inverse relationship", []() {
            float mass1 = *rc::gen::validMass();
            float mass2 = mass1 * 4.0f; // 4x mass
            float baseSpeed = *rc::gen::baseSpeed();
            
            float radius1 = calculateRadiusFromMass(mass1);
            float radius2 = calculateRadiusFromMass(mass2);
            float speed1 = calculateSpeedFromMass(mass1, baseSpeed);
            float speed2 = calculateSpeedFromMass(mass2, baseSpeed);
            
            // 4x mass -> 2x radius -> 0.5x speed
            float radiusRatio = radius2 / radius1;
            float speedRatio = speed1 / speed2;
            
            RC_ASSERT(std::abs(radiusRatio - 2.0f) < 1e-4f);
            RC_ASSERT(std::abs(speedRatio - 2.0f) < 1e-4f);
        });
        
        // Property: Conservation of scaling relationships
        rc::check("Conservation of scaling relationships", []() {
            float baseMass = *rc::gen::validMass();
            float scaleFactor = *rc::gen::inRange(1.1f, 10.0f);
            float scaledMass = baseMass * scaleFactor;
            float baseSpeed = *rc::gen::baseSpeed();
            
            float baseRadius = calculateRadiusFromMass(baseMass);
            float scaledRadius = calculateRadiusFromMass(scaledMass);
            float baseSpeedValue = calculateSpeedFromMass(baseMass, baseSpeed);
            float scaledSpeedValue = calculateSpeedFromMass(scaledMass, baseSpeed);
            
            float radiusRatio = scaledRadius / baseRadius;
            float speedRatio = baseSpeedValue / scaledSpeedValue;
            float expectedRadiusRatio = std::sqrt(scaleFactor);
            float expectedSpeedRatio = std::sqrt(scaleFactor);
            
            RC_ASSERT(std::abs(radiusRatio - expectedRadiusRatio) < 1e-4f);
            RC_ASSERT(std::abs(speedRatio - expectedSpeedRatio) < 1e-4f);
        });
        
        // Property: Minimum mass constraints
        rc::check("Minimum mass constraints", []() {
            Vec2 pos = *rc::gen::validPosition();
            
            // Test with very small positive mass
            Player player1(1, pos, 0.01f);
            RC_ASSERT(player1.getMass() > 0.0f);
            RC_ASSERT(player1.getRadius() > 0.0f);
            RC_ASSERT(player1.getMaxSpeed() > 0.0f);
            
            // Test with zero mass (should default to valid value)
            Player player2(2, pos, 0.0f);
            RC_ASSERT(player2.getMass() > 0.0f);
            RC_ASSERT(player2.getRadius() > 0.0f);
            RC_ASSERT(player2.getMaxSpeed() > 0.0f);
            
            // Test with negative mass (should default to valid value)
            Player player3(3, pos, -10.0f);
            RC_ASSERT(player3.getMass() > 0.0f);
            RC_ASSERT(player3.getRadius() > 0.0f);
            RC_ASSERT(player3.getMaxSpeed() > 0.0f);
        });
    }
    
    SECTION("Velocity clamping with mass-based speed limits") {
        
        // Property: Velocity is clamped to mass-based max speed
        rc::check("Velocity is clamped to mass-based max speed", []() {
            Vec2 pos = *rc::gen::validPosition();
            float mass = *rc::gen::validMass();
            float baseSpeed = *rc::gen::baseSpeed();
            
            Player player(1, pos, mass);
            float maxSpeed = player.getMaxSpeed(baseSpeed);
            
            // Try to set velocity exceeding max speed
            Vec2 excessiveVelocity(maxSpeed * 2.0f, maxSpeed * 2.0f);
            player.setVelocity(excessiveVelocity, baseSpeed);
            
            float actualSpeed = player.getVelocity().length();
            RC_ASSERT(actualSpeed <= maxSpeed + 1e-5f);
        });
        
        // Property: Velocity direction is preserved when clamping
        rc::check("Velocity direction is preserved when clamping", []() {
            Vec2 pos = *rc::gen::validPosition();
            float mass = *rc::gen::validMass();
            float baseSpeed = *rc::gen::baseSpeed();
            
            Player player(1, pos, mass);
            float maxSpeed = player.getMaxSpeed(baseSpeed);
            
            // Set velocity in specific direction exceeding max speed
            Vec2 direction = Vec2(3.0f, 4.0f).normalized(); // Unit vector
            Vec2 excessiveVelocity = direction * (maxSpeed * 2.0f);
            player.setVelocity(excessiveVelocity, baseSpeed);
            
            Vec2 actualVelocity = player.getVelocity();
            Vec2 actualDirection = actualVelocity.normalized();
            
            // Direction should be preserved (within tolerance)
            RC_ASSERT(std::abs(actualDirection.x - direction.x) < 1e-4f);
            RC_ASSERT(std::abs(actualDirection.y - direction.y) < 1e-4f);
        });
    }
}