/**
 * @file types.hpp
 * @brief Canonical type definitions shared between server and client
 *
 * This is the SINGLE SOURCE OF TRUTH for all fundamental types used
 * across the agar-dove project. Both server and client code must use
 * these definitions to ensure protocol compatibility.
 *
 * Types defined here:
 *   - Vec2: 2D vector for positions/directions
 *   - BoundingBox: Axis-aligned bounding box for spatial queries
 *   - EntityType: Classification of game entities
 *   - ClientId: Network client identifier
 *   - Collision/geometry utilities
 *
 * @note Protocol message types are defined in shared/protocol.hpp
 *       which depends on this file.
 */

#pragma once

// Prevent Windows.h min/max macros from breaking std::min/std::max
// and our BoundingBox::min/max members.
#ifdef _WIN32
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifdef min
#    undef min
#  endif
#  ifdef max
#    undef max
#  endif
#endif

#include <cmath>
#include <algorithm>
#include <cstdint>

namespace agar {

// ============================================================================
// Mathematical Constants
// ============================================================================

namespace constants {
    static constexpr float PI        = 3.14159265358979323846f;
    static constexpr float TWO_PI    = 2.0f * PI;
    static constexpr float HALF_PI   = PI / 2.0f;
    static constexpr float EPSILON   = 1e-6f;
} // namespace constants

// ============================================================================
// Vec2 — 2D Vector
// ============================================================================

/**
 * @brief 2D vector for position, direction, and velocity calculations.
 *
 * Provides arithmetic operators, normalization, dot/cross products, distance
 * calculations, and game-specific utilities (clamping, validation).
 * All methods are noexcept where possible for use in hot paths.
 */
class Vec2 {
public:
    float x, y;

    // -- Constructors --------------------------------------------------------
    constexpr Vec2() noexcept : x(0.0f), y(0.0f) {}
    constexpr Vec2(float x, float y) noexcept : x(x), y(y) {}

    // -- Arithmetic operators ------------------------------------------------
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
        if (scalar == 0.0f) {
            return Vec2(0.0f, 0.0f);
        }
        return Vec2(x / scalar, y / scalar);
    }

    // -- Compound assignment -------------------------------------------------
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

    // -- Comparison (epsilon-based) ------------------------------------------
    bool operator==(const Vec2& other) const noexcept {
        return std::abs(x - other.x) < constants::EPSILON &&
               std::abs(y - other.y) < constants::EPSILON;
    }

    bool operator!=(const Vec2& other) const noexcept {
        return !(*this == other);
    }

    // -- Vector operations ---------------------------------------------------

    /** @brief Euclidean length of the vector. */
    float length() const noexcept {
        return std::sqrt(x * x + y * y);
    }

    /** @brief Squared length (avoids sqrt, useful for comparisons). */
    float lengthSquared() const noexcept {
        return x * x + y * y;
    }

    /** @brief Return a unit-length copy; zero vector if length is ~0. */
    Vec2 normalized() const noexcept {
        float len = length();
        if (len > constants::EPSILON) {
            return Vec2(x / len, y / len);
        }
        return Vec2(0.0f, 0.0f);
    }

    /** @brief Normalize in place. */
    void normalize() noexcept {
        float len = length();
        if (len > constants::EPSILON) {
            x /= len;
            y /= len;
        } else {
            x = y = 0.0f;
        }
    }

    /** @brief Dot product with another vector. */
    float dot(const Vec2& other) const noexcept {
        return x * other.x + y * other.y;
    }

    /** @brief 2D cross product (z-component of 3D cross). */
    float cross(const Vec2& other) const noexcept {
        return x * other.y - y * other.x;
    }

    /** @brief Perpendicular vector (rotated 90° CCW). */
    Vec2 perpendicular() const noexcept {
        return Vec2(-y, x);
    }

    /** @brief Rotate by angle in radians. */
    Vec2 rotated(float angle) const noexcept {
        float cos_a = std::cos(angle);
        float sin_a = std::sin(angle);
        return Vec2(x * cos_a - y * sin_a, x * sin_a + y * cos_a);
    }

    /** @brief Angle of vector from positive X axis, in radians. */
    float angle() const noexcept {
        return std::atan2(y, x);
    }

    // -- Distance ------------------------------------------------------------

    /** @brief Euclidean distance to another point. */
    float distanceTo(const Vec2& other) const noexcept {
        return (*this - other).length();
    }

    /** @brief Squared distance to another point. */
    float distanceSquaredTo(const Vec2& other) const noexcept {
        return (*this - other).lengthSquared();
    }

    // -- Clamping & Validation -----------------------------------------------

    /** @brief Return copy clamped component-wise to [min, max]. */
    Vec2 clamped(const Vec2& min, const Vec2& max) const noexcept {
        return Vec2(
            std::clamp(x, min.x, max.x),
            std::clamp(y, min.y, max.y)
        );
    }

    /** @brief Clamp in place. */
    void clamp(const Vec2& min, const Vec2& max) noexcept {
        x = std::clamp(x, min.x, max.x);
        y = std::clamp(y, min.y, max.y);
    }

    /** @brief True if both components are finite (not NaN/Inf). */
    bool isValid() const noexcept {
        return !std::isnan(x) && !std::isnan(y) &&
               !std::isinf(x) && !std::isinf(y);
    }

    /** @brief True if both components are approximately zero. */
    bool isZero() const noexcept {
        return std::abs(x) < constants::EPSILON &&
               std::abs(y) < constants::EPSILON;
    }

    // -- Legacy aliases (will be removed in future) --------------------------
    bool is_valid() const noexcept { return isValid(); }
};

// -- Non-member operators for scalar * Vec2 ----------------------------------
inline Vec2 operator*(float scalar, const Vec2& vec) noexcept {
    return vec * scalar;
}

// ============================================================================
// BoundingBox — Axis-Aligned Bounding Box
// ============================================================================

/**
 * @brief Axis-aligned bounding box for spatial queries and world bounds.
 */
struct BoundingBox {
    Vec2 min;
    Vec2 max;

    BoundingBox() = default;
    constexpr BoundingBox(const Vec2& min, const Vec2& max) noexcept
        : min(min), max(max) {}

    /** @brief Check if point is inside (inclusive). */
    bool contains(const Vec2& point) const noexcept {
        return point.x >= min.x && point.x <= max.x &&
               point.y >= min.y && point.y <= max.y;
    }

    /** @brief Check if this box overlaps with another. */
    bool intersects(const BoundingBox& other) const noexcept {
        return !(other.min.x > max.x || other.max.x < min.x ||
                 other.min.y > max.y || other.max.y < min.y);
    }

    /** @brief Center point of the box. */
    Vec2 center() const noexcept {
        return Vec2((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
    }

    /** @brief Size as (width, height). */
    Vec2 size() const noexcept {
        return Vec2(max.x - min.x, max.y - min.y);
    }
};

// ============================================================================
// Entity Types
// ============================================================================

/**
 * @brief Classification of game entities.
 *
 * Values MUST match the binary protocol encoding. Both client and server
 * serialize these values on the wire, so changing them is a breaking change.
 */
enum class EntityType : uint8_t {
    PLAYER   = 1,
    PELLET   = 2,
    OBSTACLE = 3
};

// ============================================================================
// Client / Connection Identifier
// ============================================================================

/** @brief Unique identifier for a connected client session. */
using ClientId = uint32_t;

// ============================================================================
// Collision & Geometry Utilities
// ============================================================================

/**
 * @brief Check if two circles overlap.
 * @param pos1    Center of first circle.
 * @param radius1 Radius of first circle.
 * @param pos2    Center of second circle.
 * @param radius2 Radius of second circle.
 * @return true if the circles intersect or touch.
 */
inline bool circleCollision(const Vec2& pos1, float radius1,
                            const Vec2& pos2, float radius2) noexcept {
    float distSq  = pos1.distanceSquaredTo(pos2);
    float radSum  = radius1 + radius2;
    return distSq <= (radSum * radSum);
}

/**
 * @brief Check if a point lies inside (or on) a circle.
 */
inline bool pointInCircle(const Vec2& point, const Vec2& center,
                          float radius) noexcept {
    return point.distanceSquaredTo(center) <= (radius * radius);
}

/**
 * @brief Check if a circle is completely within a rectangular boundary.
 */
inline bool circleInBounds(const Vec2& center, float radius,
                           const Vec2& minBounds,
                           const Vec2& maxBounds) noexcept {
    return (center.x - radius >= minBounds.x) &&
           (center.y - radius >= minBounds.y) &&
           (center.x + radius <= maxBounds.x) &&
           (center.y + radius <= maxBounds.y);
}

/**
 * @brief Clamp a circle's center so it stays fully within bounds.
 */
inline Vec2 clampCircleToBounds(const Vec2& center, float radius,
                                const Vec2& minBounds,
                                const Vec2& maxBounds) noexcept {
    return Vec2(
        std::clamp(center.x, minBounds.x + radius, maxBounds.x - radius),
        std::clamp(center.y, minBounds.y + radius, maxBounds.y - radius)
    );
}

/**
 * @brief Normalize with NaN/Inf guard.
 */
inline Vec2 safeNormalize(const Vec2& vec) noexcept {
    if (!vec.isValid()) {
        return Vec2(0.0f, 0.0f);
    }
    return vec.normalized();
}

/**
 * @brief Clamp each component to [minVal, maxVal].
 */
inline Vec2 clampComponents(const Vec2& vec, float minVal,
                            float maxVal) noexcept {
    return Vec2(
        std::clamp(vec.x, minVal, maxVal),
        std::clamp(vec.y, minVal, maxVal)
    );
}

} // namespace agar
