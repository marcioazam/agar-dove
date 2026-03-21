/**
 * @file math_utils.hpp
 * @brief Server-side math utilities: random generation, physics, game formulas.
 *
 * Provides game-specific math that the server needs beyond what Vec2 offers:
 *   - Random position/float/int generation (thread-safe)
 *   - Physics: mass→radius, mass→speed, movement with bounds
 *   - Collision helpers: separation force, safe spawn position
 *   - Input validation and sanitization
 *
 * Mathematical constants (PI, TWO_PI, HALF_PI, EPSILON) come from
 * shared/types.hpp via the constants namespace.
 *
 * @see shared/types.hpp — Vec2, collision utilities, constants
 */

#pragma once

#include "shared/types.hpp"  // Import Vec2, circleCollision, etc.
#include <cmath>
#include <random>
#include <algorithm>
#include <vector>
#include <limits>

namespace agar {

// Import canonical constants so existing code using agar::PI still compiles.
using constants::PI;
using constants::TWO_PI;
using constants::HALF_PI;

// Utility functions

/**
 * @brief Generate a random float in the specified range
 * @param min Minimum value (inclusive)
 * @param max Maximum value (exclusive)
 * @return Random float in range [min, max)
 */
inline float randomFloat(float min, float max) {
    static thread_local std::random_device rd;
    static thread_local std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dis(min, max);
    return dis(gen);
}

/**
 * @brief Generate a random integer in the specified range
 * @param min Minimum value (inclusive)
 * @param max Maximum value (inclusive)
 * @return Random integer in range [min, max]
 */
inline int randomInt(int min, int max) {
    static thread_local std::random_device rd;
    static thread_local std::mt19937 gen(rd());
    std::uniform_int_distribution<int> dis(min, max);
    return dis(gen);
}

/**
 * @brief Generate a random position within rectangular bounds
 * @param minBounds Minimum boundary coordinates
 * @param maxBounds Maximum boundary coordinates
 * @return Random position within bounds
 */
inline Vec2 randomPosition(const Vec2& minBounds, const Vec2& maxBounds) {
    return Vec2(
        randomFloat(minBounds.x, maxBounds.x),
        randomFloat(minBounds.y, maxBounds.y)
    );
}

/**
 * @brief Generate a random position within circular bounds
 * @param center Center of the circular area
 * @param radius Maximum distance from center
 * @return Random position within circular area
 */
inline Vec2 randomPositionInCircle(const Vec2& center, float radius) {
    float angle = randomFloat(0.0f, TWO_PI);
    float distance = randomFloat(0.0f, radius);
    return center + Vec2(std::cos(angle), std::sin(angle)) * distance;
}

/**
 * @brief Linear interpolation between two vectors
 * @param a Start vector
 * @param b End vector
 * @param t Interpolation factor (0.0 = a, 1.0 = b)
 * @return Interpolated vector
 */
inline Vec2 lerp(const Vec2& a, const Vec2& b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return a + (b - a) * t;
}

/**
 * @brief Calculate the angle between two vectors in radians
 * @param a First vector
 * @param b Second vector
 * @return Angle in radians
 */
inline float angleBetween(const Vec2& a, const Vec2& b) {
    float dot = a.normalized().dot(b.normalized());
    dot = std::clamp(dot, -1.0f, 1.0f);
    return std::acos(dot);
}

/**
 * @brief Convert degrees to radians
 * @param degrees Angle in degrees
 * @return Angle in radians
 */
inline float degreesToRadians(float degrees) {
    return degrees * PI / 180.0f;
}

/**
 * @brief Convert radians to degrees
 * @param radians Angle in radians
 * @return Angle in degrees
 */
inline float radiansToDegrees(float radians) {
    return radians * 180.0f / PI;
}

// Game-specific math utilities

/**
 * @brief Calculate player radius from mass using area-based scaling
 * @param mass Player's current mass
 * @return Calculated radius
 */
inline float calculateRadiusFromMass(float mass) {
    // Area-based scaling: area = π * r²
    // mass is proportional to area, so r = sqrt(mass / π) * scale_factor
    return std::sqrt(mass / PI) * 2.0f;
}

/**
 * @brief Calculate player movement speed based on mass
 * @param mass Player's current mass
 * @param baseSpeed Base movement speed for minimum mass
 * @return Calculated movement speed
 */
inline float calculateSpeedFromMass(float mass, float baseSpeed = 200.0f) {
    // Speed decreases with square root of mass
    return baseSpeed / std::sqrt(mass);
}

/**
 * @brief Check if a position is valid for entity placement
 * @param position Position to check
 * @param radius Entity radius
 * @param worldMin Minimum world coordinates
 * @param worldMax Maximum world coordinates
 * @return true if position is valid (entity fits within world bounds)
 */
inline bool isValidEntityPosition(const Vec2& position, float radius,
                                 const Vec2& worldMin, const Vec2& worldMax) {
    return position.isValid() && 
           circleInBounds(position, radius, worldMin, worldMax);
}

/**
 * @brief Find a safe spawn position that doesn't overlap with existing entities
 * @param worldMin Minimum world coordinates
 * @param worldMax Maximum world coordinates
 * @param radius Radius of entity to spawn
 * @param existingPositions Vector of existing entity positions
 * @param existingRadii Vector of existing entity radii (must match positions size)
 * @param maxAttempts Maximum number of spawn attempts
 * @return Valid spawn position, or Vec2(NaN, NaN) if no position found
 */
inline Vec2 findSafeSpawnPosition(const Vec2& worldMin, const Vec2& worldMax,
                                 float radius,
                                 const std::vector<Vec2>& existingPositions,
                                 const std::vector<float>& existingRadii,
                                 int maxAttempts = 100) {
    if (existingPositions.size() != existingRadii.size()) {
        return Vec2(std::numeric_limits<float>::quiet_NaN(),
                   std::numeric_limits<float>::quiet_NaN());
    }
    
    for (int attempt = 0; attempt < maxAttempts; ++attempt) {
        Vec2 candidate = randomPosition(
            Vec2(worldMin.x + radius, worldMin.y + radius),
            Vec2(worldMax.x - radius, worldMax.y - radius)
        );
        
        bool collision = false;
        for (size_t i = 0; i < existingPositions.size(); ++i) {
            if (circleCollision(candidate, radius, 
                              existingPositions[i], existingRadii[i])) {
                collision = true;
                break;
            }
        }
        
        if (!collision) {
            return candidate;
        }
    }
    
    // Return NaN position if no safe position found
    return Vec2(std::numeric_limits<float>::quiet_NaN(),
               std::numeric_limits<float>::quiet_NaN());
}

/**
 * @brief Apply movement with boundary clamping
 * @param currentPos Current position
 * @param velocity Movement velocity
 * @param deltaTime Time step
 * @param radius Entity radius
 * @param worldMin Minimum world coordinates
 * @param worldMax Maximum world coordinates
 * @return New position clamped to world boundaries
 */
inline Vec2 applyMovementWithBounds(const Vec2& currentPos, const Vec2& velocity,
                                   float deltaTime, float radius,
                                   const Vec2& worldMin, const Vec2& worldMax) {
    Vec2 newPos = currentPos + velocity * deltaTime;
    return clampCircleToBounds(newPos, radius, worldMin, worldMax);
}

/**
 * @brief Calculate separation force to prevent entity overlap
 * @param pos1 Position of first entity
 * @param radius1 Radius of first entity
 * @param pos2 Position of second entity
 * @param radius2 Radius of second entity
 * @param strength Separation force strength
 * @return Force vector to apply to first entity
 */
inline Vec2 calculateSeparationForce(const Vec2& pos1, float radius1,
                                    const Vec2& pos2, float radius2,
                                    float strength = 1.0f) {
    Vec2 diff = pos1 - pos2;
    float distance = diff.length();
    float minDistance = radius1 + radius2;
    
    if (distance < minDistance && distance > 0.0f) {
        float overlap = minDistance - distance;
        return diff.normalized() * overlap * strength;
    }
    
    return Vec2(0.0f, 0.0f);
}

/**
 * @brief Validate and normalize vector with comprehensive safety checks
 * @param vec Input vector to validate and normalize
 * @param maxMagnitude Maximum allowed magnitude before normalization
 * @return Normalized vector, or zero vector if input was invalid
 */
inline Vec2 validateAndNormalizeVector(const Vec2& vec, float maxMagnitude = 1.0f) {
    // Check for NaN or infinity in components
    if (!vec.isValid()) {
        return Vec2(0.0f, 0.0f);
    }
    
    // Calculate magnitude safely
    float magnitude = vec.length();
    if (!std::isfinite(magnitude)) {
        return Vec2(0.0f, 0.0f);
    }
    
    // Handle zero vector
    if (magnitude == 0.0f) {
        return Vec2(0.0f, 0.0f);
    }
    
    // Check for extremely large magnitudes that might indicate invalid input
    if (magnitude > maxMagnitude * 10000.0f) {
        return Vec2(0.0f, 0.0f);
    }
    
    // Normalize if magnitude exceeds maximum
    if (magnitude > maxMagnitude) {
        return vec / magnitude;
    }
    
    return vec;
}

/**
 * @brief Validate floating-point value for game use
 * @param value Value to validate
 * @param minValue Minimum allowed value
 * @param maxValue Maximum allowed value
 * @return true if value is valid and within range
 */
inline bool isValidGameFloat(float value, float minValue = -1e6f, float maxValue = 1e6f) {
    return std::isfinite(value) && !std::isnan(value) && 
           value >= minValue && value <= maxValue;
}

/**
 * @brief Clamp floating-point value to safe range
 * @param value Value to clamp
 * @param minValue Minimum allowed value
 * @param maxValue Maximum allowed value
 * @param defaultValue Default value if input is invalid
 * @return Clamped value or default if input was invalid
 */
inline float clampToSafeRange(float value, float minValue, float maxValue, float defaultValue = 0.0f) {
    if (!isValidGameFloat(value, minValue, maxValue)) {
        return defaultValue;
    }
    return std::clamp(value, minValue, maxValue);
}

/**
 * @brief Validate vector components are within game bounds
 * @param vec Vector to validate
 * @param minBounds Minimum allowed coordinates
 * @param maxBounds Maximum allowed coordinates
 * @return true if vector is valid and within bounds
 */
inline bool isVectorInGameBounds(const Vec2& vec, const Vec2& minBounds, const Vec2& maxBounds) {
    return vec.isValid() && 
           vec.x >= minBounds.x && vec.x <= maxBounds.x &&
           vec.y >= minBounds.y && vec.y <= maxBounds.y;
}

/**
 * @brief Sanitize vector by replacing invalid components and clamping to bounds
 * @param vec Vector to sanitize
 * @param minBounds Minimum allowed coordinates
 * @param maxBounds Maximum allowed coordinates
 * @return Sanitized vector within bounds
 */
inline Vec2 sanitizeVectorToBounds(const Vec2& vec, const Vec2& minBounds, const Vec2& maxBounds) {
    float safeX = clampToSafeRange(vec.x, minBounds.x, maxBounds.x, 0.0f);
    float safeY = clampToSafeRange(vec.y, minBounds.y, maxBounds.y, 0.0f);
    return Vec2(safeX, safeY);
}

} // namespace agar