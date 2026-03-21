#include "game-state.hpp"

#include <iostream>
#include <algorithm>
#include <cmath>

namespace agar {

GameStateManager::GameStateManager() 
    : m_localPlayerId(0), 
      m_maxInterpolationTime(DEFAULT_MAX_INTERPOLATION_TIME),
      m_maxExtrapolationTime(DEFAULT_EXTRAPOLATION_TIME) {
    m_lastUpdateTime = std::chrono::high_resolution_clock::now();
    
    // Reserve space for entities to avoid frequent reallocations
    m_entities.reserve(1000);
}

GameStateManager::~GameStateManager() {
    // Clear all entities
    m_entities.clear();
}

void GameStateManager::ProcessSnapshot(const protocol::SnapshotDelta& snapshot) {
    std::cout << "[DEBUG] ProcessSnapshot called: tick=" << snapshot.serverTick
              << " type=" << static_cast<int>(snapshot.header.type)
              << " playerState.id=" << snapshot.playerState.id
              << " pos=(" << snapshot.playerState.x << "," << snapshot.playerState.y << ")"
              << " radius=" << snapshot.playerState.radius
              << " addedCount=" << snapshot.addedCount
              << " removedCount=" << snapshot.removedCount
              << " updatedCount=" << snapshot.updatedCount << std::endl;

    // Validate snapshot
    if (!snapshot.isValid()) {
        std::cerr << "GameStateManager: Received invalid snapshot!" << std::endl;
        std::cerr << "  - type valid: " << (snapshot.header.type == protocol::MessageType::SnapshotDelta) << std::endl;
        std::cerr << "  - playerState valid: " << snapshot.playerState.isValid() << std::endl;
        std::cerr << "  - counts match: added(" << snapshot.addedCount << "==" << snapshot.added.size() << ") "
                  << "removed(" << snapshot.removedCount << "==" << snapshot.removed.size() << ") "
                  << "updated(" << snapshot.updatedCount << "==" << snapshot.updated.size() << ")" << std::endl;
        return;
    }

    // Update local player state from playerState
    if (snapshot.playerState.isValid()) {
        uint32_t oldPlayerId = m_localPlayerId;
        m_localPlayerId = snapshot.playerState.id;
        m_localPlayerState.updateFromData(snapshot.playerState);
        if (oldPlayerId != m_localPlayerId || m_localPlayerId == snapshot.playerState.id) {
            std::cout << "[DEBUG] Local player updated: id=" << m_localPlayerId
                      << " pos=(" << m_localPlayerState.x << "," << m_localPlayerState.y << ")"
                      << " radius=" << m_localPlayerState.radius << std::endl;
        }
    } else {
        std::cerr << "[WARN] playerState is invalid, skipping local player update" << std::endl;
    }

    // Process added entities
    for (const auto& entityData : snapshot.added) {
        AddEntity(entityData);
    }

    // Process removed entities
    for (uint32_t entityId : snapshot.removed) {
        RemoveEntity(entityId);
    }

    // Process updated entities
    for (const auto& entityData : snapshot.updated) {
        UpdateEntity(entityData);
    }

    // Update last update time
    m_lastUpdateTime = std::chrono::high_resolution_clock::now();
}

void GameStateManager::UpdateInterpolation() {
    auto now = std::chrono::high_resolution_clock::now();
    
    // Calculate time since last update
    auto elapsed = std::chrono::duration<float>(now - m_lastUpdateTime).count();
    
    // Perform periodic cleanup of old interpolation data
    if (elapsed >= INTERPOLATION_CLEANUP_INTERVAL) {
        CleanupOldInterpolationData();
        
        // Security: Enforce cache limits periodically
        // Requirement 4.9 & 9.10: Prevent memory exhaustion
        EnforceCacheLimits();
        
        m_lastUpdateTime = now;
    }
    
    // Note: Actual interpolation calculations are done on-demand in getInterpolatedPosition()
    // This allows for more precise timing and better performance
}

const Entity* GameStateManager::GetLocalPlayer() const {
    if (m_localPlayerId == 0) {
        return nullptr;
    }
    return &m_localPlayerState;
}

const std::unordered_map<uint32_t, Entity>& GameStateManager::GetEntities() const {
    return m_entities;
}

const Entity* GameStateManager::GetEntity(uint32_t entityId) const {
    auto it = m_entities.find(entityId);
    return (it != m_entities.end()) ? &it->second : nullptr;
}

math::Vec2 GameStateManager::GetInterpolatedPosition(uint32_t entityId) const {
    // Check if it's the local player
    if (entityId == m_localPlayerId) {
        // Local player uses authoritative server state, no interpolation
        return math::Vec2(m_localPlayerState.x, m_localPlayerState.y);
    }
    
    // Find the entity
    auto it = m_entities.find(entityId);
    if (it == m_entities.end()) {
        // Entity not found, return zero position
        return math::Vec2(0.0f, 0.0f);
    }
    
    // Get interpolated position with configured limits
    return it->second.getInterpolatedPosition(m_maxInterpolationTime, m_maxExtrapolationTime);
}

std::vector<std::pair<uint32_t, math::Vec2>> GameStateManager::GetAllInterpolatedPositions() const {
    std::vector<std::pair<uint32_t, math::Vec2>> result;
    result.reserve(m_entities.size() + 1); // +1 for local player
    
    // Add local player (authoritative position)
    if (m_localPlayerId != 0) {
        result.emplace_back(m_localPlayerId, math::Vec2(m_localPlayerState.x, m_localPlayerState.y));
    }
    
    // Add all remote entities (interpolated positions)
    for (const auto& [entityId, entity] : m_entities) {
        if (entityId != m_localPlayerId) { // Skip local player if it's in the cache
            math::Vec2 interpolatedPos = entity.getInterpolatedPosition(m_maxInterpolationTime, m_maxExtrapolationTime);
            result.emplace_back(entityId, interpolatedPos);
        }
    }
    
    return result;
}

void GameStateManager::AddEntity(const protocol::EntityData& data) {
    // Validate entity data first (security-first approach)
    if (!ValidateEntityData(data)) {
        std::cerr << "GameStateManager: Invalid entity data for add operation, ID: " 
                  << data.id << std::endl;
        return;
    }
    
    // Requirement 4.9 & 9.10: Check cache size limit to prevent memory exhaustion
    // Security: Prevent DoS attacks through excessive entity creation
    if (IsEntityCacheFull()) {
        std::cerr << "GameStateManager: Entity cache full (" << MAX_ENTITIES 
                  << " entities), cannot add entity ID: " << data.id << std::endl;
        
        // Optional: Remove oldest entities to make room (LRU-style cleanup)
        // For now, we reject new entities when cache is full
        return;
    }
    
    // Don't add local player to entity cache (it's managed separately)
    if (data.id == m_localPlayerId) {
        return;
    }
    
    // Security: Check if entity already exists (prevent duplicate insertion)
    if (m_entities.find(data.id) != m_entities.end()) {
        std::cerr << "GameStateManager: Entity already exists for add operation, ID: " 
                  << data.id << std::endl;
        return;
    }
    
    // Add new entity with validated data
    m_entities.emplace(data.id, Entity(data));
}

void GameStateManager::RemoveEntity(uint32_t entityId) {
    // Validate entity ID
    if (!ValidateEntityId(entityId)) {
        std::cerr << "GameStateManager: Invalid entity ID for remove operation: " 
                  << entityId << std::endl;
        return;
    }
    
    // Don't remove local player from entity cache
    if (entityId == m_localPlayerId) {
        return;
    }
    
    // Remove entity if it exists
    auto it = m_entities.find(entityId);
    if (it != m_entities.end()) {
        m_entities.erase(it);
    } else {
        // This might be normal if the entity was never in our cache
        // (e.g., outside our area of interest)
    }
}

void GameStateManager::UpdateEntity(const protocol::EntityData& data) {
    // Validate entity data
    if (!ValidateEntityData(data)) {
        std::cerr << "GameStateManager: Invalid entity data for update operation, ID: " 
                  << data.id << std::endl;
        return;
    }
    
    // Don't update local player in entity cache (it's managed separately via yourState)
    if (data.id == m_localPlayerId) {
        return;
    }
    
    // Find and update entity
    auto it = m_entities.find(data.id);
    if (it != m_entities.end()) {
        it->second.updateFromData(data);
    } else {
        // Entity doesn't exist, this might be normal if it just entered our AOI
        // Add it as a new entity
        AddEntity(data);
    }
}

bool GameStateManager::ValidateEntityId(uint32_t entityId) const {
    // Requirement 4.8: Entity IDs must be non-zero and within valid range
    // Security: Prevent integer overflow and invalid access patterns
    return entityId > 0 && entityId <= UINT32_MAX;
}

bool GameStateManager::ValidateEntityData(const protocol::EntityData& data) const {
    // Security-first validation: Allowlist approach, validate all inputs

    // Use protocol validation first
    if (!data.isValid()) {
        return false;
    }

    // Requirement 4.8: Validate entity ID range
    if (!ValidateEntityId(data.id)) {
        return false;
    }

    // Requirement 12.2: Validate coordinates within reasonable world bounds
    // Security: Prevent integer overflow and out-of-bounds access
    if (std::abs(data.x) > WORLD_BOUNDS || std::abs(data.y) > WORLD_BOUNDS) {
        return false;
    }

    // Security: Validate non-negative radius (allowlist validation)
    if (data.radius < 0.0f) {
        return false;
    }

    // Security: Validate reasonable upper bounds to prevent resource exhaustion
    static constexpr float MAX_RADIUS = 10000.0f;

    if (data.radius > MAX_RADIUS) {
        return false;
    }

    // Requirement 12.9: Validate floating-point values for NaN and infinity
    // Security: Prevent undefined behavior from invalid floating-point values
    if (!std::isfinite(data.x) || !std::isfinite(data.y) ||
        !std::isfinite(data.radius)) {
        return false;
    }

    // Security: Validate entity type is within known enum range
    if (data.type != protocol::EntityType::PELLET &&
        data.type != protocol::EntityType::PLAYER) {
        return false;
    }

    return true;
}

void GameStateManager::CleanupOldInterpolationData() {
    // This method can be used for periodic cleanup of very old interpolation data
    // For now, we rely on the entity update mechanism to maintain fresh data
    // Future optimization: Remove entities that haven't been updated in a long time
    
    // Optional: Log statistics about interpolation performance
    size_t entitiesWithValidInterpolation = 0;
    for (const auto& [entityId, entity] : m_entities) {
        if (entity.positionInterpolation.isValid()) {
            entitiesWithValidInterpolation++;
        }
    }
    
    // Could add cleanup logic here if needed for performance optimization
    // For example, removing entities that are very far from the player
    (void)entitiesWithValidInterpolation; // Suppress unused variable warning
}

bool GameStateManager::ValidateWorldCoordinates(float x, float y) const {
    // Security: Validate coordinates are within reasonable world bounds
    // Requirement 12.2: Prevent integer overflow and out-of-bounds access
    
    if (!std::isfinite(x) || !std::isfinite(y)) {
        return false;
    }
    
    if (std::abs(x) > WORLD_BOUNDS || std::abs(y) > WORLD_BOUNDS) {
        return false;
    }
    
    return true;
}

bool GameStateManager::ValidateEntityProperties(float radius, [[maybe_unused]] float mass) const {
    // Security: Validate entity properties are within reasonable bounds
    // Allowlist validation approach

    if (!std::isfinite(radius)) {
        return false;
    }

    if (radius < 0.0f) {
        return false;
    }

    // Security: Prevent resource exhaustion with reasonable upper bounds
    static constexpr float MAX_RADIUS = 10000.0f;

    if (radius > MAX_RADIUS) {
        return false;
    }

    return true;
}

void GameStateManager::EnforceCacheLimits() {
    // Requirement 4.9 & 9.10: Enforce cache size limits
    // Security: Prevent memory exhaustion attacks
    
    if (m_entities.size() <= MAX_ENTITIES) {
        return; // Within limits
    }
    
    // If we exceed limits, remove oldest entities (simple LRU approach)
    // In a real implementation, we might use update timestamps
    size_t entitiesToRemove = m_entities.size() - MAX_ENTITIES;
    
    auto it = m_entities.begin();
    for (size_t i = 0; i < entitiesToRemove && it != m_entities.end(); ++i) {
        std::cerr << "GameStateManager: Removing entity " << it->first 
                  << " due to cache size limit" << std::endl;
        it = m_entities.erase(it);
    }
}

size_t GameStateManager::GetCacheMemoryUsage() const {
    // Estimate memory usage for monitoring
    // Security: Help detect potential memory exhaustion
    
    size_t baseSize = sizeof(GameStateManager);
    size_t entitySize = sizeof(Entity) * m_entities.size();
    size_t mapOverhead = m_entities.size() * (sizeof(uint32_t) + sizeof(void*)); // Rough estimate
    
    return baseSize + entitySize + mapOverhead;
}

} // namespace agar