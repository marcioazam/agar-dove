/**
 * @file vec2.hpp
 * @brief 2D vector mathematics utilities
 * 
 * This file contains the Vec2 class and related mathematical operations
 * for the agar-lite server, including collision detection utilities.
 */

#pragma once

#include <cmath>
#include <algorithm>

namespace agar {

/**
 * @brief 2D vector class for position and direction calculations
 * 
 * Provides comprehensive 2D vector operations including arithmetic,
 * normalization, and utility functions for game calculations.
 */
class Vec2 {
public:
    float x, y;
    
    // Constructors
    Vec2() : x(0.0f), y(0.0f) {}
    Vec2(float x, float y) : x(x), y(y) {}
    
    // Arithmetic operators
    Vec2 operator+(const Vec2& other) const noexcept {
        return Vec2(x + other.x, y + other.y);
    }
    
    Vec2 operator-(const Vec2& other) const noexcept {
        return Vec2(x - other.x, y - other.y);
    }
    
    Vec2 operator*(float scalar) const noexcept {
        return Vec2(x * scalar, y * scalar);
    }
    
    Vec2 operator/(float scalar) const noexcept {
        // Avoid division by zero
        if (scalar == 0.0f) {
            return Vec2(0.0f, 0.0f);
        }
        return Vec2(x / scalar, y / scalar);
    }
    
    // Compound assignment operators
    Vec2& operator+=(const Vec2& other) noexcept {
        x += other.x;
        y += other.y;
        return *this;
    }
    
    Vec2& operator-=(const Vec2& other) noexcept {
        x -= other.x;
        y -= other.y;
        return *this;
    }
    
    Vec2& operator*=(float scalar) noexcept {
        x *= scalar;
        y *= scalar;
        return *this;
    }
    
    Vec2& operator/=(float scalar) noexcept {
        if (scalar != 0.0f) {
            x /= scalar;
            y /= scalar;
        } else {
            x = y = 0.0f;
        }
        return *this;
    }
    
    // Comparison operators
    bool operator==(const Vec2& other) const noexcept {
        const float epsilon = 1e-6f;
        return std::abs(x - other.x) < epsilon && std::abs(y - other.y) < epsilon;
    }
    
    bool operator!=(const Vec2& other) const noexcept {
        return !(*this == other);
    }
    
    // Vector operations
    float length() const noexcept {
        return std::sqrt(x * x + y * y);
    }
    
    float lengthSquared() const noexcept {
        return x * x + y * y;
    }
    
    Vec2 normalized() const noexcept {
        float len = length();
        if (len > 0.0f) {
            return Vec2(x / len, y / len);
        }
        return Vec2(0.0f, 0.0f);
    }
    
    void normalize() noexcept {
        float len = length();
        if (len > 0.0f) {
            x /= len;
            y /= len;
        } else {
            x = y = 0.0f;
        }
    }
    
    float dot(const Vec2& other) const noexcept {
        return x * other.x + y * other.y;
    }
    
    float cross(const Vec2& other) const noexcept {
        return x * other.y - y * other.x;
    }
    
    float distanceTo(const Vec2& other) const noexcept {
        return (*this - other).length();
    }
    
    float distanceSquaredTo(const Vec2& other) const noexcept {
        return (*this - other).lengthSquared();
    }
    
    // Utility methods for game calculations
    bool isValid() const noexcept {
        return !std::isnan(x) && !std::isnan(y) && 
               !std::isinf(x) && !std::isinf(y);
    }
    
    Vec2 clamped(const Vec2& min, const Vec2& max) const noexcept {
        return Vec2(
            std::clamp(x, min.x, max.x),
            std::clamp(y, min.y, max.y)
        );
    }
    
    void clamp(const Vec2& min, const Vec2& max) noexcept {
        x = std::clamp(x, min.x, max.x);
        y = std::clamp(y, min.y, max.y);
    }
    
    // Legacy compatibility methods (matching old interface)
    bool is_valid() const noexcept {
        return isValid();
    }
};

// Non-member operators for scalar multiplication
inline Vec2 operator*(float scalar, const Vec2& vec) noexcept {
    return vec * scalar;
}

// Collision detection utilities

/**
 * @brief Check if two circles collide
 * @param pos1 Center position of first circle
 * @param radius1 Radius of first circle
 * @param pos2 Center position of second circle
 * @param radius2 Radius of second circle
 * @return true if circles overlap, false otherwise
 */
inline bool circleCollision(const Vec2& pos1, float radius1, 
                           const Vec2& pos2, float radius2) noexcept {
    float distanceSquared = pos1.distanceSquaredTo(pos2);
    float radiusSum = radius1 + radius2;
    return distanceSquared <= (radiusSum * radiusSum);
}

/**
 * @brief Check if a point is inside a circle
 * @param point The point to test
 * @param center Center of the circle
 * @param radius Radius of the circle
 * @return true if point is inside or on the circle boundary
 */
inline bool pointInCircle(const Vec2& point, const Vec2& center, float radius) noexcept {
    return point.distanceSquaredTo(center) <= (radius * radius);
}

/**
 * @brief Check if a circle is completely within a rectangular boundary
 * @param center Center of the circle
 * @param radius Radius of the circle
 * @param minBounds Minimum boundary coordinates
 * @param maxBounds Maximum boundary coordinates
 * @return true if circle is completely within bounds
 */
inline bool circleInBounds(const Vec2& center, float radius,
                          const Vec2& minBounds, const Vec2& maxBounds) noexcept {
    return (center.x - radius >= minBounds.x) &&
           (center.y - radius >= minBounds.y) &&
           (center.x + radius <= maxBounds.x) &&
           (center.y + radius <= maxBounds.y);
}

/**
 * @brief Clamp a circle position to stay within rectangular bounds
 * @param center Current center position of the circle
 * @param radius Radius of the circle
 * @param minBounds Minimum boundary coordinates
 * @param maxBounds Maximum boundary coordinates
 * @return Clamped position that keeps the circle within bounds
 */
inline Vec2 clampCircleToBounds(const Vec2& center, float radius,
                               const Vec2& minBounds, const Vec2& maxBounds) noexcept {
    return Vec2(
        std::clamp(center.x, minBounds.x + radius, maxBounds.x - radius),
        std::clamp(center.y, minBounds.y + radius, maxBounds.y - radius)
    );
}

/**
 * @brief Normalize a vector with input validation
 * @param vec Input vector to normalize
 * @return Normalized vector, or zero vector if input is invalid
 */
inline Vec2 safeNormalize(const Vec2& vec) noexcept {
    if (!vec.isValid()) {
        return Vec2(0.0f, 0.0f);
    }
    return vec.normalized();
}

/**
 * @brief Clamp vector components to a specified range
 * @param vec Input vector
 * @param minVal Minimum value for each component
 * @param maxVal Maximum value for each component
 * @return Vector with components clamped to range
 */
inline Vec2 clampComponents(const Vec2& vec, float minVal, float maxVal) noexcept {
    return Vec2(
        std::clamp(vec.x, minVal, maxVal),
        std::clamp(vec.y, minVal, maxVal)
    );
}

} // namespace agar