/**
 * @file spatial_manager.hpp
 * @brief Spatial operations and collision detection component
 * 
 * Handles spatial indexing, collision detection, area queries,
 * and spatial optimization for game entities.
 */

#pragma once

#include "agar_server/result.hpp"
#include "agar_server/vec2.hpp"
#include "core/entities/entity.hpp"
#include "spatial/grid/spatial_grid.hpp"
#include <cstdint>
#include <vector>
#include <memory>
#include <mutex>
#include <functional>

namespace agar {

/**
 * @brief Spatial query parameters
 */
struct SpatialQueryParams {
    Vec2 center;
    float radius;
    EntityType entityTypeFilter = static_cast<EntityType>(0); // 0 means no filter
    uint32_t excludeEntityId = 0; // 0 means no exclusion
    size_t maxResults = 1000;
    
    bool isValid() const {
        return center.isValid() && radius > 0.0f && maxResults > 0;
    }
};

/**
 * @brief Collision detection parameters
 */
struct CollisionParams {
    uint32_t entityId;
    EntityType targetType = static_cast<EntityType>(0); // 0 means all types
    float additionalRadius = 0.0f; // Additional radius for collision detection
    bool includeEntityRadius = true;
    
    bool isValid() const {
        return entityId != 0 && additionalRadius >= 0.0f;
    }
};

/**
 * @brief Spatial statistics
 */
struct SpatialStats {
    size_t totalEntities = 0;
    size_t gridCells = 0;
    size_t occupiedCells = 0;
    float averageEntitiesPerCell = 0.0f;
    size_t maxEntitiesInCell = 0;
    size_t totalQueries = 0;
    size_t totalCollisionChecks = 0;
    
    void reset() {
        totalEntities = 0;
        gridCells = 0;
        occupiedCells = 0;
        averageEntitiesPerCell = 0.0f;
        maxEntitiesInCell = 0;
        totalQueries = 0;
        totalCollisionChecks = 0;
    }
};

/**
 * @brief Interface for spatial operations
 */
class ISpatialManager {
public:
    virtual ~ISpatialManager() = default;
    
    /**
     * @brief Initialize spatial manager with world bounds
     * @param cellSize Size of spatial grid cells
     * @param worldMin Minimum world coordinates
     * @param worldMax Maximum world coordinates
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> initialize(float cellSize, const Vec2& worldMin, const Vec2& worldMax) = 0;
    
    /**
     * @brief Insert entity into spatial index
     * @param entity Entity to insert
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> insertEntity(Entity* entity) = 0;
    
    /**
     * @brief Remove entity from spatial index
     * @param entityId Entity ID to remove
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> removeEntity(uint32_t entityId) = 0;
    
    /**
     * @brief Update entity position in spatial index
     * @param entity Entity to update
     * @param oldPosition Previous position
     * @param newPosition New position
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> updateEntity(Entity* entity, const Vec2& oldPosition, const Vec2& newPosition) = 0;
    
    /**
     * @brief Query entities in area
     * @param params Query parameters
     * @return Result containing vector of entities or error
     */
    virtual Result<std::vector<Entity*>, std::string> queryArea(const SpatialQueryParams& params) = 0;
    
    /**
     * @brief Detect collisions for entity
     * @param params Collision detection parameters
     * @return Result containing vector of colliding entity IDs or error
     */
    virtual Result<std::vector<uint32_t>, std::string> detectCollisions(const CollisionParams& params) = 0;
    
    /**
     * @brief Check if position is occupied
     * @param position Position to check
     * @param radius Radius to check
     * @param excludeEntityId Entity ID to exclude from check
     * @return Result indicating if position is occupied
     */
    virtual Result<bool, std::string> isPositionOccupied(const Vec2& position, float radius, uint32_t excludeEntityId = 0) = 0;
    
    /**
     * @brief Find valid spawn position
     * @param radius Required radius for entity
     * @param margin Additional margin from other entities
     * @param maxAttempts Maximum attempts to find position
     * @return Result containing valid position or error
     */
    virtual Result<Vec2, std::string> findValidSpawnPosition(float radius, float margin = 0.0f, int maxAttempts = 100) = 0;
    
    /**
     * @brief Get entities visible to player (AOI)
     * @param playerId Player ID
     * @param aoiRadius Area of interest radius
     * @return Result containing vector of visible entities or error
     */
    virtual Result<std::vector<Entity*>, std::string> getVisibleEntities(uint32_t playerId, float aoiRadius) = 0;
    
    /**
     * @brief Get spatial statistics
     * @return Spatial statistics
     */
    virtual SpatialStats getStats() const = 0;
    
    /**
     * @brief Clear all entities from spatial index
     */
    virtual void clear() = 0;
    
    /**
     * @brief Validate spatial index consistency
     * @return Result indicating validation success or error
     */
    virtual Result<void, std::string> validateSpatialIndex() const = 0;
};

/**
 * @brief Spatial manager implementation
 * 
 * Manages spatial indexing using a spatial grid for efficient collision detection
 * and area queries with proper thread safety and performance optimization.
 */
class SpatialManager : public ISpatialManager {
public:
    /**
     * @brief Create spatial manager
     */
    SpatialManager();
    
    ~SpatialManager() override;
    
    // ISpatialManager implementation
    Result<void, std::string> initialize(float cellSize, const Vec2& worldMin, const Vec2& worldMax) override;
    Result<void, std::string> insertEntity(Entity* entity) override;
    Result<void, std::string> removeEntity(uint32_t entityId) override;
    Result<void, std::string> updateEntity(Entity* entity, const Vec2& oldPosition, const Vec2& newPosition) override;
    Result<std::vector<Entity*>, std::string> queryArea(const SpatialQueryParams& params) override;
    Result<std::vector<uint32_t>, std::string> detectCollisions(const CollisionParams& params) override;
    Result<bool, std::string> isPositionOccupied(const Vec2& position, float radius, uint32_t excludeEntityId = 0) override;
    Result<Vec2, std::string> findValidSpawnPosition(float radius, float margin = 0.0f, int maxAttempts = 100) override;
    Result<std::vector<Entity*>, std::string> getVisibleEntities(uint32_t playerId, float aoiRadius) override;
    SpatialStats getStats() const override;
    void clear() override;
    Result<void, std::string> validateSpatialIndex() const override;
    
    /**
     * @brief Set position generator for spawn position finding
     * @param generator Function that generates random positions
     */
    void setPositionGenerator(std::function<Vec2(float)> generator);
    
    /**
     * @brief Get entity by ID from spatial index
     * @param entityId Entity ID
     * @return Pointer to entity or nullptr if not found
     */
    Entity* getEntity(uint32_t entityId);
    
    /**
     * @brief Optimize spatial grid performance
     * @return Result indicating optimization success or error
     */
    Result<void, std::string> optimizeSpatialGrid();

private:
    // Spatial grid
    std::unique_ptr<SpatialGrid> spatialGrid_;
    
    // Entity lookup for quick access
    std::unordered_map<uint32_t, Entity*> entityLookup_;
    
    // Thread safety
    mutable std::mutex spatialMutex_;
    
    // Statistics
    mutable SpatialStats stats_;
    mutable std::mutex statsMutex_;
    
    // Position generator for spawn positions
    std::function<Vec2(float)> positionGenerator_;
    std::mutex generatorMutex_;
    
    // Configuration
    bool initialized_;
    Vec2 worldMin_;
    Vec2 worldMax_;
    float cellSize_;
    
    // Private methods
    
    /**
     * @brief Validate spatial query parameters
     * @param params Parameters to validate
     * @return Result indicating validation success or error
     */
    Result<void, std::string> validateQueryParams(const SpatialQueryParams& params) const;
    
    /**
     * @brief Validate collision parameters
     * @param params Parameters to validate
     * @return Result indicating validation success or error
     */
    Result<void, std::string> validateCollisionParams(const CollisionParams& params) const;
    
    /**
     * @brief Filter entities by type
     * @param entities Entities to filter
     * @param entityType Type filter (0 means no filter)
     * @return Filtered entities
     */
    std::vector<Entity*> filterEntitiesByType(const std::vector<Entity*>& entities, EntityType entityType) const;
    
    /**
     * @brief Check circle-circle collision
     * @param pos1 Position of first entity
     * @param radius1 Radius of first entity
     * @param pos2 Position of second entity
     * @param radius2 Radius of second entity
     * @return true if collision detected
     */
    bool checkCircleCollision(const Vec2& pos1, float radius1, const Vec2& pos2, float radius2) const;
    
    /**
     * @brief Update statistics after query
     * @param queryType Type of query performed
     * @param resultCount Number of results returned
     */
    void updateQueryStats(const std::string& queryType, size_t resultCount);
    
    /**
     * @brief Update statistics after collision check
     * @param collisionCount Number of collisions checked
     */
    void updateCollisionStats(size_t collisionCount);
    
    /**
     * @brief Calculate spatial grid statistics
     */
    void calculateGridStats() const;
    
    /**
     * @brief Generate default random position
     * @param margin Margin from world edges
     * @return Random position within world bounds
     */
    Vec2 generateDefaultPosition(float margin) const;
};

} // namespace agar