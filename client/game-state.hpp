#pragma once

#include <unordered_map>
#include <chrono>
#include <cstdint>

#include "../shared/protocol.hpp"
#include "../shared/math.hpp"

namespace agar {

// Entity structure for client-side game state
struct Entity {
    uint32_t id;
    float x, y;
    float radius;
    float mass;
    protocol::EntityType type;
    
    // Interpolation data using math utilities
    math::InterpolationData positionInterpolation;
    std::chrono::high_resolution_clock::time_point updateTime;
    std::chrono::high_resolution_clock::time_point prevUpdateTime;
    
    Entity() : id(0), x(0.0f), y(0.0f), radius(0.0f), mass(0.0f), 
               type(protocol::EntityType::PELLET) {
        updateTime = std::chrono::high_resolution_clock::now();
        prevUpdateTime = updateTime;
        positionInterpolation = math::InterpolationData(
            math::Vec2(x, y), math::Vec2(x, y), 0.0f, 0.0f);
    }
    
    Entity(const protocol::EntityData& data)
        : id(data.id), x(data.x), y(data.y), radius(data.radius),
          mass(100.0f), type(data.type) {  // Default mass since server doesn't send it
        updateTime = std::chrono::high_resolution_clock::now();
        prevUpdateTime = updateTime;

        // Initialize interpolation data
        auto now = std::chrono::high_resolution_clock::now();
        float currentTime = std::chrono::duration<float>(now.time_since_epoch()).count();
        positionInterpolation = math::InterpolationData(
            math::Vec2(data.x, data.y), math::Vec2(data.x, data.y),
            currentTime, currentTime);
    }
    
    // Update entity with new data, preserving interpolation history
    void updateFromData(const protocol::EntityData& data) {
        // Store previous position and time for interpolation
        prevUpdateTime = updateTime;
        updateTime = std::chrono::high_resolution_clock::now();

        // Calculate time values for interpolation
        float prevTime = std::chrono::duration<float>(prevUpdateTime.time_since_epoch()).count();
        float currentTime = std::chrono::duration<float>(updateTime.time_since_epoch()).count();

        // Update interpolation data with previous and new positions
        positionInterpolation = math::InterpolationData(
            math::Vec2(x, y),           // Previous position
            math::Vec2(data.x, data.y), // New position
            prevTime,                   // Previous time
            currentTime                 // Current time
        );

        // Update entity properties (radius changes immediately, not interpolated)
        // Mass is calculated from radius on client side since server doesn't send it
        x = data.x;
        y = data.y;
        radius = data.radius;
        mass = radius * radius * 3.14159f;  // Approximate mass from area (since server doesn't send mass)
        type = data.type;
    }
    
    // Get interpolated position based on current time
    math::Vec2 getInterpolatedPosition(float maxInterpolationTime = 0.2f, 
                                      float maxExtrapolationTime = 0.05f) const {
        auto now = std::chrono::high_resolution_clock::now();
        float currentTime = std::chrono::duration<float>(now.time_since_epoch()).count();
        
        // Check if interpolation data is valid
        if (!positionInterpolation.isValid()) {
            return math::Vec2(x, y);
        }
        
        // Limit interpolation time to prevent excessive lag compensation
        float timeSinceUpdate = currentTime - positionInterpolation.endTime;
        if (timeSinceUpdate > maxInterpolationTime) {
            // Too much time has passed, use current position
            return math::Vec2(x, y);
        }
        
        // Use interpolation or extrapolation based on timing
        if (currentTime <= positionInterpolation.endTime) {
            // We're still within the interpolation window
            return positionInterpolation.interpolate(currentTime);
        } else {
            // We need to extrapolate slightly forward
            return positionInterpolation.extrapolate(currentTime, maxExtrapolationTime);
        }
    }
    
    // Get interpolated position with explicit interpolation factor (for testing)
    math::Vec2 getInterpolatedPositionWithFactor(float interpolationFactor) const {
        if (!positionInterpolation.isValid()) {
            return math::Vec2(x, y);
        }
        
        interpolationFactor = math::clamp(interpolationFactor, 0.0f, 1.0f);
        return math::lerp(positionInterpolation.startPosition, 
                         positionInterpolation.endPosition, 
                         interpolationFactor);
    }
    
    // Check if entity is valid
    bool isValid() const {
        return id > 0 && 
               radius >= 0.0f && 
               mass >= 0.0f &&
               std::abs(x) <= 100000.0f && 
               std::abs(y) <= 100000.0f &&
               !std::isnan(x) && !std::isnan(y) && 
               !std::isnan(radius) && !std::isnan(mass);
    }
};

class GameStateManager {
public:
    GameStateManager();
    ~GameStateManager();
    
    // Core state management
    void ProcessSnapshot(const protocol::SnapshotDelta& snapshot);
    void UpdateInterpolation();
    
    // Entity access
    const Entity* GetLocalPlayer() const;
    const std::unordered_map<uint32_t, Entity>& GetEntities() const;
    const Entity* GetEntity(uint32_t entityId) const;
    
    // Interpolated entity access
    math::Vec2 GetInterpolatedPosition(uint32_t entityId) const;
    std::vector<std::pair<uint32_t, math::Vec2>> GetAllInterpolatedPositions() const;
    
    // State queries
    bool HasLocalPlayer() const { return m_localPlayerId != 0; }
    uint32_t GetLocalPlayerId() const { return m_localPlayerId; }
    size_t GetEntityCount() const { return m_entities.size(); }
    
    // Validation and limits
    bool IsEntityCacheFull() const { return m_entities.size() >= MAX_ENTITIES; }
    
    // Enhanced validation methods
    bool ValidateEntityCount() const { return m_entities.size() <= MAX_ENTITIES; }
    bool ValidateWorldCoordinates(float x, float y) const;
    bool ValidateEntityProperties(float radius, float mass) const;
    
    // Cache management
    void EnforceCacheLimits();
    size_t GetCacheMemoryUsage() const;
    
    // Interpolation configuration
    void SetInterpolationTime(float maxTime) { 
        m_maxInterpolationTime = math::clamp(maxTime, 0.0f, 1.0f); 
    }
    void SetExtrapolationTime(float maxTime) { 
        m_maxExtrapolationTime = math::clamp(maxTime, 0.0f, 0.2f); 
    }
    
    float GetInterpolationTime() const { return m_maxInterpolationTime; }
    float GetExtrapolationTime() const { return m_maxExtrapolationTime; }
    
private:
    // Entity management
    void AddEntity(const protocol::EntityData& data);
    void RemoveEntity(uint32_t entityId);
    void UpdateEntity(const protocol::EntityData& data);
    
    // Validation
    bool ValidateEntityId(uint32_t entityId) const;
    bool ValidateEntityData(const protocol::EntityData& data) const;
    
    // Interpolation cleanup
    void CleanupOldInterpolationData();
    
    // Entity storage
    std::unordered_map<uint32_t, Entity> m_entities;
    uint32_t m_localPlayerId;
    Entity m_localPlayerState;
    
    // Interpolation timing
    std::chrono::high_resolution_clock::time_point m_lastUpdateTime;
    float m_maxInterpolationTime;
    float m_maxExtrapolationTime;
    
    // Configuration constants
    static constexpr float DEFAULT_MAX_INTERPOLATION_TIME = 0.2f; // 200ms
    static constexpr float DEFAULT_EXTRAPOLATION_TIME = 0.05f;    // 50ms
    static constexpr size_t MAX_ENTITIES = 10000;                 // Entity cache limit (Req 4.9, 9.10)
    static constexpr float WORLD_BOUNDS = 100000.0f;             // World coordinate bounds (Req 12.2)
    static constexpr float INTERPOLATION_CLEANUP_INTERVAL = 1.0f; // Cleanup every second
    
    // Security limits for entity properties
    static constexpr float MAX_ENTITY_RADIUS = 10000.0f;         // Prevent resource exhaustion
    static constexpr float MAX_ENTITY_MASS = 1000000.0f;         // Prevent resource exhaustion
};

} // namespace agar