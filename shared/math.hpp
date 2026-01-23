#pragma once

#include <cmath>
#include <algorithm>
#include <limits>

namespace agar {
namespace math {

// Mathematical constants
static constexpr float PI = 3.14159265358979323846f;
static constexpr float TWO_PI = 2.0f * PI;
static constexpr float HALF_PI = PI / 2.0f;
static constexpr float EPSILON = 1e-6f;

// 2D Vector structure
struct Vec2 {
    float x, y;
    
    Vec2() : x(0.0f), y(0.0f) {}
    Vec2(float x_, float y_) : x(x_), y(y_) {}
    
    // Arithmetic operators
    Vec2 operator+(const Vec2& other) const {
        return Vec2(x + other.x, y + other.y);
    }
    
    Vec2 operator-(const Vec2& other) const {
        return Vec2(x - other.x, y - other.y);
    }
    
    Vec2 operator*(float scalar) const {
        return Vec2(x * scalar, y * scalar);
    }
    
    Vec2 operator/(float scalar) const {
        if (std::abs(scalar) < EPSILON) {
            return Vec2(0.0f, 0.0f);
        }
        return Vec2(x / scalar, y / scalar);
    }
    
    Vec2& operator+=(const Vec2& other) {
        x += other.x;
        y += other.y;
        return *this;
    }
    
    Vec2& operator-=(const Vec2& other) {
        x -= other.x;
        y -= other.y;
        return *this;
    }
    
    Vec2& operator*=(float scalar) {
        x *= scalar;
        y *= scalar;
        return *this;
    }
    
    // Comparison operators
    bool operator==(const Vec2& other) const {
        return std::abs(x - other.x) < EPSILON && std::abs(y - other.y) < EPSILON;
    }
    
    bool operator!=(const Vec2& other) const {
        return !(*this == other);
    }
    
    // Vector operations
    float length() const {
        return std::sqrt(x * x + y * y);
    }
    
    float lengthSquared() const {
        return x * x + y * y;
    }
    
    Vec2 normalized() const {
        float len = length();
        if (len > EPSILON) {
            return Vec2(x / len, y / len);
        }
        return Vec2(0.0f, 0.0f);
    }
    
    void normalize() {
        float len = length();
        if (len > EPSILON) {
            x /= len;
            y /= len;
        } else {
            x = y = 0.0f;
        }
    }
    
    float dot(const Vec2& other) const {
        return x * other.x + y * other.y;
    }
    
    float cross(const Vec2& other) const {
        return x * other.y - y * other.x;
    }
    
    Vec2 perpendicular() const {
        return Vec2(-y, x);
    }
    
    Vec2 rotated(float angle) const {
        float cos_a = std::cos(angle);
        float sin_a = std::sin(angle);
        return Vec2(x * cos_a - y * sin_a, x * sin_a + y * cos_a);
    }
    
    float angle() const {
        return std::atan2(y, x);
    }
    
    // Validation
    bool isValid() const {
        return !std::isnan(x) && !std::isnan(y) && 
               !std::isinf(x) && !std::isinf(y);
    }
    
    bool isZero() const {
        return std::abs(x) < EPSILON && std::abs(y) < EPSILON;
    }
};

// Utility functions

// Normalize a direction vector
inline Vec2 normalize(float dx, float dy) {
    float length = std::sqrt(dx * dx + dy * dy);
    if (length > EPSILON) {
        return Vec2(dx / length, dy / length);
    }
    return Vec2(0.0f, 0.0f);
}

// Calculate distance between two points
inline float distance(float x1, float y1, float x2, float y2) {
    float dx = x2 - x1;
    float dy = y2 - y1;
    return std::sqrt(dx * dx + dy * dy);
}

inline float distance(const Vec2& a, const Vec2& b) {
    return distance(a.x, a.y, b.x, b.y);
}

// Calculate squared distance (faster when you don't need the actual distance)
inline float distanceSquared(float x1, float y1, float x2, float y2) {
    float dx = x2 - x1;
    float dy = y2 - y1;
    return dx * dx + dy * dy;
}

inline float distanceSquared(const Vec2& a, const Vec2& b) {
    return distanceSquared(a.x, a.y, b.x, b.y);
}

// Clamp value between min and max
template<typename T>
inline T clamp(T value, T minVal, T maxVal) {
    return (std::max)(minVal, (std::min)(value, maxVal));
}

// Linear interpolation
inline float lerp(float a, float b, float t) {
    return a + (b - a) * clamp(t, 0.0f, 1.0f);
}

// Linear interpolation for Vec2
inline Vec2 lerp(const Vec2& a, const Vec2& b, float t) {
    return Vec2(lerp(a.x, b.x, t), lerp(a.y, b.y, t));
}

// Smooth step interpolation (cubic)
inline float smoothstep(float a, float b, float t) {
    t = clamp((t - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Calculate angle between two vectors in radians
inline float angleBetween(const Vec2& a, const Vec2& b) {
    return std::atan2(b.y - a.y, b.x - a.x);
}

// Calculate angle difference (shortest path)
inline float angleDifference(float angle1, float angle2) {
    float diff = angle2 - angle1;
    while (diff > PI) diff -= TWO_PI;
    while (diff < -PI) diff += TWO_PI;
    return std::abs(diff);
}

// Normalize angle to [-PI, PI] range
inline float normalizeAngle(float angle) {
    while (angle > PI) angle -= TWO_PI;
    while (angle < -PI) angle += TWO_PI;
    return angle;
}

// Convert degrees to radians
inline float toRadians(float degrees) {
    return degrees * PI / 180.0f;
}

// Convert radians to degrees
inline float toDegrees(float radians) {
    return radians * 180.0f / PI;
}

// Check if value is approximately equal to another value
inline bool approximately(float a, float b, float epsilon = EPSILON) {
    return std::abs(a - b) < epsilon;
}

// Check if value is approximately zero
inline bool approximatelyZero(float value, float epsilon = EPSILON) {
    return std::abs(value) < epsilon;
}

// Safe division (returns 0 if divisor is too small)
inline float safeDivide(float numerator, float denominator, float epsilon = EPSILON) {
    if (std::abs(denominator) < epsilon) {
        return 0.0f;
    }
    return numerator / denominator;
}

// Map value from one range to another
inline float map(float value, float fromMin, float fromMax, float toMin, float toMax) {
    if (std::abs(fromMax - fromMin) < EPSILON) {
        return toMin;
    }
    float t = (value - fromMin) / (fromMax - fromMin);
    return toMin + t * (toMax - toMin);
}

// World to screen coordinate transformation
struct WorldTransform {
    static constexpr int SCREEN_WIDTH = 1280;
    static constexpr int SCREEN_HEIGHT = 720;
    static constexpr int SCREEN_CENTER_X = SCREEN_WIDTH / 2;
    static constexpr int SCREEN_CENTER_Y = SCREEN_HEIGHT / 2;
    
    float cameraX, cameraY, zoom;
    
    WorldTransform() : cameraX(0.0f), cameraY(0.0f), zoom(1.0f) {}
    
    WorldTransform(float camX, float camY, float z) : cameraX(camX), cameraY(camY), zoom(z) {}
    
    Vec2 worldToScreen(float worldX, float worldY) const {
        float screenX = (worldX - cameraX) * zoom + SCREEN_CENTER_X;
        float screenY = (worldY - cameraY) * zoom + SCREEN_CENTER_Y;
        return Vec2(screenX, screenY);
    }
    
    Vec2 worldToScreen(const Vec2& worldPos) const {
        return worldToScreen(worldPos.x, worldPos.y);
    }
    
    Vec2 screenToWorld(float screenX, float screenY) const {
        float worldX = (screenX - SCREEN_CENTER_X) / zoom + cameraX;
        float worldY = (screenY - SCREEN_CENTER_Y) / zoom + cameraY;
        return Vec2(worldX, worldY);
    }
    
    Vec2 screenToWorld(const Vec2& screenPos) const {
        return screenToWorld(screenPos.x, screenPos.y);
    }
    
    float worldToScreenScale(float worldSize) const {
        return worldSize * zoom;
    }
    
    float screenToWorldScale(float screenSize) const {
        return safeDivide(screenSize, zoom);
    }
    
    // Check if a world position is visible on screen (with margin)
    bool isVisible(float worldX, float worldY, float margin = 50.0f) const {
        Vec2 screenPos = worldToScreen(worldX, worldY);
        return screenPos.x >= -margin && screenPos.x <= SCREEN_WIDTH + margin &&
               screenPos.y >= -margin && screenPos.y <= SCREEN_HEIGHT + margin;
    }
    
    bool isVisible(const Vec2& worldPos, float margin = 50.0f) const {
        return isVisible(worldPos.x, worldPos.y, margin);
    }
    
    // Get the world bounds of the visible screen area
    struct Bounds {
        float minX, minY, maxX, maxY;
        
        bool contains(float x, float y) const {
            return x >= minX && x <= maxX && y >= minY && y <= maxY;
        }
        
        bool contains(const Vec2& pos) const {
            return contains(pos.x, pos.y);
        }
    };
    
    Bounds getVisibleBounds(float margin = 0.0f) const {
        Vec2 topLeft = screenToWorld(-margin, -margin);
        Vec2 bottomRight = screenToWorld(SCREEN_WIDTH + margin, SCREEN_HEIGHT + margin);
        
        return Bounds{
            (std::min)(topLeft.x, bottomRight.x),
            (std::min)(topLeft.y, bottomRight.y),
            (std::max)(topLeft.x, bottomRight.x),
            (std::max)(topLeft.y, bottomRight.y)
        };
    }
    
    // Validation
    bool isValid() const {
        return !std::isnan(cameraX) && !std::isnan(cameraY) && !std::isnan(zoom) &&
               !std::isinf(cameraX) && !std::isinf(cameraY) && !std::isinf(zoom) &&
               zoom > EPSILON; // Zoom must be positive
    }
};

// Camera helper class for smooth following
class Camera {
public:
    math::Vec2 position;
    math::Vec2 targetPosition;
    float zoom;
    float targetZoom;
    
    // Camera bounds (optional)
    bool hasBounds;
    float minX, minY, maxX, maxY;
    
    // Follow parameters
    float followSpeed;
    float zoomSpeed;
    float minZoom, maxZoom;
    
    Camera() : position(0.0f, 0.0f), targetPosition(0.0f, 0.0f), 
               zoom(1.0f), targetZoom(1.0f),
               hasBounds(false), minX(0.0f), minY(0.0f), maxX(0.0f), maxY(0.0f),
               followSpeed(5.0f), zoomSpeed(3.0f), minZoom(0.5f), maxZoom(3.0f) {}
    
    void setTarget(float x, float y) {
        targetPosition = math::Vec2(x, y);
    }
    
    void setTarget(const math::Vec2& target) {
        targetPosition = target;
    }
    
    void setZoomTarget(float newZoom) {
        targetZoom = clamp(newZoom, minZoom, maxZoom);
    }
    
    void setBounds(float minX_, float minY_, float maxX_, float maxY_) {
        hasBounds = true;
        minX = minX_;
        minY = minY_;
        maxX = maxX_;
        maxY = maxY_;
    }
    
    void clearBounds() {
        hasBounds = false;
    }
    
    void update(float deltaTime) {
        // Smooth position following
        math::Vec2 positionDiff = targetPosition - position;
        if (positionDiff.length() > EPSILON) {
            position += positionDiff * (followSpeed * deltaTime);
        }
        
        // Smooth zoom following
        float zoomDiff = targetZoom - zoom;
        if (std::abs(zoomDiff) > EPSILON) {
            zoom += zoomDiff * (zoomSpeed * deltaTime);
        }
        
        // Apply bounds if set
        if (hasBounds) {
            position.x = clamp(position.x, minX, maxX);
            position.y = clamp(position.y, minY, maxY);
        }
        
        // Clamp zoom
        zoom = clamp(zoom, minZoom, maxZoom);
    }
    
    WorldTransform getTransform() const {
        return WorldTransform(position.x, position.y, zoom);
    }
    
    // Calculate zoom based on player mass (larger players see more)
    static float calculateZoomForMass(float mass, float baseZoom = 1.0f, float zoomFactor = 0.1f) {
        return baseZoom - (mass * zoomFactor * 0.01f);
    }
};

// Interpolation helper for smooth entity movement
struct InterpolationData {
    math::Vec2 startPosition;
    math::Vec2 endPosition;
    float startTime;
    float endTime;
    
    InterpolationData() : startPosition(0.0f, 0.0f), endPosition(0.0f, 0.0f), 
                         startTime(0.0f), endTime(0.0f) {}
    
    InterpolationData(const math::Vec2& start, const math::Vec2& end, float startT, float endT)
        : startPosition(start), endPosition(end), startTime(startT), endTime(endT) {}
    
    math::Vec2 interpolate(float currentTime) const {
        if (endTime <= startTime) {
            return endPosition;
        }
        
        float t = (currentTime - startTime) / (endTime - startTime);
        t = clamp(t, 0.0f, 1.0f);
        
        return lerp(startPosition, endPosition, t);
    }
    
    math::Vec2 extrapolate(float currentTime, float maxExtrapolationTime = 0.05f) const {
        if (currentTime <= endTime) {
            return interpolate(currentTime);
        }
        
        float extrapolationTime = (std::min)(currentTime - endTime, maxExtrapolationTime);
        math::Vec2 velocity = (endPosition - startPosition) / (endTime - startTime);
        
        return endPosition + velocity * extrapolationTime;
    }
    
    bool isValid() const {
        return startPosition.isValid() && endPosition.isValid() && 
               !std::isnan(startTime) && !std::isnan(endTime) &&
               endTime >= startTime;
    }
};

} // namespace math
} // namespace agar