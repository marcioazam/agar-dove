/**
 * @file spatial_manager.cpp
 * @brief Implementation of spatial operations and collision detection
 */

#include "spatial/spatial_manager.hpp"
#include "agar_server/math_utils.hpp"
#include <iostream>
#include <algorithm>
#include <random>
#include <chrono>

namespace agar {

SpatialManager::SpatialManager() 
    : initialized_(false), cellSize_(100.0f) {
    std::cout << "SpatialManager created" << std::endl;
}

SpatialManager::~SpatialManager() {
    clear();
    std::cout << "SpatialManager destroyed" << std::endl;
}

Result<void, std::string> SpatialManager::initialize(float cellSize, const Vec2& worldMin, const Vec2& worldMax) {
    if (cellSize <= 0.0f) {
        return Result<void, std::string>::failure("Cell size must be positive");
    }
    
    if (!worldMin.isValid() || !worldMax.isValid()) {
        return Result<void, std::string>::failure("Invalid world bounds");
    }
    
    if (worldMin.x >= worldMax.x || worldMin.y >= worldMax.y) {
        return Result<void, std::string>::failure("Invalid world bounds: min must be less than max");
    }
    
    std::lock_guard<std::mutex> lock(spatialMutex_);
    
    // Clear existing data
    entityLookup_.clear();
    
    // Store configuration
    cellSize_ = cellSize;
    worldMin_ = worldMin;
    worldMax_ = worldMax;
    
    // Create spatial grid
    spatialGrid_ = std::make_unique<SpatialGrid>(cellSize, worldMin, worldMax);
    
    initialized_ = true;
    
    std::cout << "SpatialManager initialized with cell size " << cellSize 
              << " and world bounds (" << worldMin.x << "," << worldMin.y 
              << ") to (" << worldMax.x << "," << worldMax.y << ")" << std::endl;
    
    return Result<void, std::string>::success();
}

Result<void, std::string> SpatialManager::insertEntity(Entity* entity) {
    if (!entity) {
        return Result<void, std::string>::failure("Entity is null");
    }
    
    if (!initialized_) {
        return Result<void, std::string>::failure("SpatialManager not initialized");
    }
    
    if (!entity->getPosition().isValid()) {
        return Result<void, std::string>::failure("Entity has invalid position");
    }
    
    std::lock_guard<std::mutex> lock(spatialMutex_);
    
    // Check if entity already exists
    if (entityLookup_.find(entity->getId()) != entityLookup_.end()) {
        return Result<void, std::string>::failure("Entity already exists in spatial index: " + std::to_string(entity->getId()));
    }
    
    // Insert into spatial grid
    spatialGrid_->insert(entity);
    
    // Add to lookup
    entityLookup_[entity->getId()] = entity;
    
    // Update statistics
    {
        std::lock_guard<std::mutex> statsLock(statsMutex_);
        stats_.totalEntities++;
    }
    
    return Result<void, std::string>::success();
}

Result<void, std::string> SpatialManager::removeEntity(uint32_t entityId) {
    if (entityId == 0) {
        return Result<void, std::string>::failure("Invalid entity ID");
    }
    
    if (!initialized_) {
        return Result<void, std::string>::failure("SpatialManager not initialized");
    }
    
    std::lock_guard<std::mutex> lock(spatialMutex_);
    
    // Find entity in lookup
    auto it = entityLookup_.find(entityId);
    if (it == entityLookup_.end()) {
        return Result<void, std::string>::failure("Entity not found in spatial index: " + std::to_string(entityId));
    }
    
    // Remove from spatial grid
    spatialGrid_->remove(entityId);
    
    // Remove from lookup
    entityLookup_.erase(it);
    
    // Update statistics
    {
        std::lock_guard<std::mutex> statsLock(statsMutex_);
        if (stats_.totalEntities > 0) {
            stats_.totalEntities--;
        }
    }
    
    return Result<void, std::string>::success();
}

Result<void, std::string> SpatialManager::updateEntity(Entity* entity, const Vec2& oldPosition, const Vec2& newPosition) {
    if (!entity) {
        return Result<void, std::string>::failure("Entity is null");
    }
    
    if (!initialized_) {
        return Result<void, std::string>::failure("SpatialManager not initialized");
    }
    
    if (!oldPosition.isValid() || !newPosition.isValid()) {
        return Result<void, std::string>::failure("Invalid positions");
    }
    
    std::lock_guard<std::mutex> lock(spatialMutex_);
    
    // Check if entity exists in lookup
    if (entityLookup_.find(entity->getId()) == entityLookup_.end()) {
        return Result<void, std::string>::failure("Entity not found in spatial index: " + std::to_string(entity->getId()));
    }
    
    // Update in spatial grid only if position actually changed
    if ((newPosition - oldPosition).length() > 1e-6f) {
        spatialGrid_->update(entity, oldPosition, newPosition);
    }
    
    return Result<void, std::string>::success();
}

Result<std::vector<Entity*>, std::string> SpatialManager::queryArea(const SpatialQueryParams& params) {
    auto validationResult = validateQueryParams(params);
    if (!validationResult.isSuccess()) {
        return Result<std::vector<Entity*>, std::string>::failure(validationResult.getError());
    }
    
    if (!initialized_) {
        return Result<std::vector<Entity*>, std::string>::failure("SpatialManager not initialized");
    }
    
    std::lock_guard<std::mutex> lock(spatialMutex_);
    
    // Query spatial grid
    auto entities = spatialGrid_->queryArea(params.center, params.radius);
    
    // Filter by entity type if specified
    if (params.entityTypeFilter != static_cast<EntityType>(0)) {
        entities = filterEntitiesByType(entities, params.entityTypeFilter);
    }
    
    // Exclude specific entity if specified
    if (params.excludeEntityId != 0) {
        entities.erase(
            std::remove_if(entities.begin(), entities.end(),
                [params](Entity* entity) { return entity->getId() == params.excludeEntityId; }),
            entities.end()
        );
    }
    
    // Limit results
    if (entities.size() > params.maxResults) {
        entities.resize(params.maxResults);
    }
    
    // Update statistics
    updateQueryStats("area", entities.size());
    
    return Result<std::vector<Entity*>, std::string>::success(entities);
}

Result<std::vector<uint32_t>, std::string> SpatialManager::detectCollisions(const CollisionParams& params) {
    auto validationResult = validateCollisionParams(params);
    if (!validationResult.isSuccess()) {
        return Result<std::vector<uint32_t>, std::string>::failure(validationResult.getError());
    }
    
    if (!initialized_) {
        return Result<std::vector<uint32_t>, std::string>::failure("SpatialManager not initialized");
    }
    
    std::lock_guard<std::mutex> lock(spatialMutex_);
    
    // Find the entity
    auto entityIt = entityLookup_.find(params.entityId);
    if (entityIt == entityLookup_.end()) {
        return Result<std::vector<uint32_t>, std::string>::failure("Entity not found: " + std::to_string(params.entityId));
    }
    
    Entity* entity = entityIt->second;
    Vec2 entityPos = entity->getPosition();
    float entityRadius = params.includeEntityRadius ? entity->getRadius() : 0.0f;
    float queryRadius = entityRadius + params.additionalRadius;
    
    // Query nearby entities
    auto nearbyEntities = spatialGrid_->queryArea(entityPos, queryRadius);
    
    std::vector<uint32_t> collisions;
    size_t collisionChecks = 0;
    
    for (Entity* other : nearbyEntities) {
        if (other->getId() == params.entityId) {
            continue; // Skip self
        }
        
        // Filter by target type if specified
        if (params.targetType != static_cast<EntityType>(0) && 
            other->getType() != params.targetType) {
            continue;
        }
        
        // Check collision
        collisionChecks++;
        if (checkCircleCollision(entityPos, entityRadius + params.additionalRadius, 
                               other->getPosition(), other->getRadius())) {
            collisions.push_back(other->getId());
        }
    }
    
    // Update statistics
    updateCollisionStats(collisionChecks);
    
    return Result<std::vector<uint32_t>, std::string>::success(collisions);
}

Result<bool, std::string> SpatialManager::isPositionOccupied(const Vec2& position, float radius, uint32_t excludeEntityId) {
    if (!position.isValid() || radius <= 0.0f) {
        return Result<bool, std::string>::failure("Invalid parameters");
    }
    
    if (!initialized_) {
        return Result<bool, std::string>::failure("SpatialManager not initialized");
    }
    
    std::lock_guard<std::mutex> lock(spatialMutex_);
    
    // Query nearby entities
    auto nearbyEntities = spatialGrid_->queryArea(position, radius * 2.0f);
    
    for (Entity* entity : nearbyEntities) {
        if (entity->getId() == excludeEntityId) {
            continue;
        }
        
        // Check if positions would overlap
        if (checkCircleCollision(position, radius, entity->getPosition(), entity->getRadius())) {
            return Result<bool, std::string>::success(true);
        }
    }
    
    return Result<bool, std::string>::success(false);
}

Result<Vec2, std::string> SpatialManager::findValidSpawnPosition(float radius, float margin, int maxAttempts) {
    if (radius <= 0.0f || margin < 0.0f || maxAttempts <= 0) {
        return Result<Vec2, std::string>::failure("Invalid parameters");
    }
    
    if (!initialized_) {
        return Result<Vec2, std::string>::failure("SpatialManager not initialized");
    }
    
    for (int attempt = 0; attempt < maxAttempts; ++attempt) {
        Vec2 candidate;
        
        // Use position generator if available
        {
            std::lock_guard<std::mutex> genLock(generatorMutex_);
            if (positionGenerator_) {
                candidate = positionGenerator_(radius + margin);
            } else {
                candidate = generateDefaultPosition(radius + margin);
            }
        }
        
        // Check if position is occupied
        auto occupiedResult = isPositionOccupied(candidate, radius + margin);
        if (!occupiedResult.isSuccess()) {
            continue; // Try next attempt
        }
        
        if (!occupiedResult.getValue()) {
            return Result<Vec2, std::string>::success(candidate);
        }
    }
    
    // Fallback to default position if no free space found
    Vec2 fallback = generateDefaultPosition(radius + margin);
    return Result<Vec2, std::string>::success(fallback);
}

Result<std::vector<Entity*>, std::string> SpatialManager::getVisibleEntities(uint32_t playerId, float aoiRadius) {
    if (playerId == 0 || aoiRadius <= 0.0f) {
        return Result<std::vector<Entity*>, std::string>::failure("Invalid parameters");
    }
    
    if (!initialized_) {
        return Result<std::vector<Entity*>, std::string>::failure("SpatialManager not initialized");
    }
    
    std::lock_guard<std::mutex> lock(spatialMutex_);
    
    // Find player entity
    auto playerIt = entityLookup_.find(playerId);
    if (playerIt == entityLookup_.end()) {
        return Result<std::vector<Entity*>, std::string>::failure("Player not found: " + std::to_string(playerId));
    }
    
    Entity* player = playerIt->second;
    Vec2 playerPos = player->getPosition();
    
    // Query entities in AOI
    auto entities = spatialGrid_->queryArea(playerPos, aoiRadius);
    
    // Remove the player itself from the results
    entities.erase(
        std::remove_if(entities.begin(), entities.end(),
            [playerId](Entity* entity) { return entity->getId() == playerId; }),
        entities.end()
    );
    
    // Update statistics
    updateQueryStats("visibility", entities.size());
    
    return Result<std::vector<Entity*>, std::string>::success(entities);
}

SpatialStats SpatialManager::getStats() const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    SpatialStats stats = stats_;
    
    // Calculate current grid statistics
    calculateGridStats();
    
    return stats;
}

void SpatialManager::clear() {
    std::lock_guard<std::mutex> lock(spatialMutex_);
    
    if (spatialGrid_) {
        // Clear spatial grid
        for (const auto& pair : entityLookup_) {
            spatialGrid_->remove(pair.first);
        }
    }
    
    entityLookup_.clear();
    
    // Reset statistics
    {
        std::lock_guard<std::mutex> statsLock(statsMutex_);
        stats_.reset();
    }
    
    std::cout << "SpatialManager cleared" << std::endl;
}

Result<void, std::string> SpatialManager::validateSpatialIndex() const {
    if (!initialized_) {
        return Result<void, std::string>::failure("SpatialManager not initialized");
    }
    
    std::lock_guard<std::mutex> lock(spatialMutex_);
    
    // Validate that all entities in lookup are in spatial grid
    for (const auto& pair : entityLookup_) {
        Entity* entity = pair.second;
        
        if (!entity) {
            return Result<void, std::string>::failure("Null entity in lookup: " + std::to_string(pair.first));
        }
        
        if (entity->getId() != pair.first) {
            return Result<void, std::string>::failure("Entity ID mismatch in lookup: " + std::to_string(pair.first));
        }
        
        if (!entity->getPosition().isValid()) {
            return Result<void, std::string>::failure("Entity has invalid position: " + std::to_string(pair.first));
        }
        
        // Check if entity is within world bounds
        Vec2 pos = entity->getPosition();
        if (pos.x < worldMin_.x || pos.x > worldMax_.x || 
            pos.y < worldMin_.y || pos.y > worldMax_.y) {
            return Result<void, std::string>::failure("Entity outside world bounds: " + std::to_string(pair.first));
        }
    }
    
    return Result<void, std::string>::success();
}

void SpatialManager::setPositionGenerator(std::function<Vec2(float)> generator) {
    std::lock_guard<std::mutex> lock(generatorMutex_);
    positionGenerator_ = std::move(generator);
}

Entity* SpatialManager::getEntity(uint32_t entityId) {
    std::lock_guard<std::mutex> lock(spatialMutex_);
    auto it = entityLookup_.find(entityId);
    return (it != entityLookup_.end()) ? it->second : nullptr;
}

Result<void, std::string> SpatialManager::optimizeSpatialGrid() {
    if (!initialized_) {
        return Result<void, std::string>::failure("SpatialManager not initialized");
    }
    
    std::lock_guard<std::mutex> lock(spatialMutex_);
    
    // Rebuild spatial grid with current entities
    auto oldGrid = std::move(spatialGrid_);
    spatialGrid_ = std::make_unique<SpatialGrid>(cellSize_, worldMin_, worldMax_);
    
    // Re-insert all entities
    for (const auto& pair : entityLookup_) {
        spatialGrid_->insert(pair.second);
    }
    
    std::cout << "SpatialManager optimized with " << entityLookup_.size() << " entities" << std::endl;
    
    return Result<void, std::string>::success();
}

// Private methods

Result<void, std::string> SpatialManager::validateQueryParams(const SpatialQueryParams& params) const {
    if (!params.isValid()) {
        return Result<void, std::string>::failure("Invalid query parameters");
    }
    
    return Result<void, std::string>::success();
}

Result<void, std::string> SpatialManager::validateCollisionParams(const CollisionParams& params) const {
    if (!params.isValid()) {
        return Result<void, std::string>::failure("Invalid collision parameters");
    }
    
    return Result<void, std::string>::success();
}

std::vector<Entity*> SpatialManager::filterEntitiesByType(const std::vector<Entity*>& entities, EntityType entityType) const {
    std::vector<Entity*> filtered;
    filtered.reserve(entities.size());
    
    for (Entity* entity : entities) {
        if (entity->getType() == entityType) {
            filtered.push_back(entity);
        }
    }
    
    return filtered;
}

bool SpatialManager::checkCircleCollision(const Vec2& pos1, float radius1, const Vec2& pos2, float radius2) const {
    float distance = (pos1 - pos2).length();
    return distance < (radius1 + radius2);
}

void SpatialManager::updateQueryStats(const std::string& queryType, size_t resultCount) {
    std::lock_guard<std::mutex> lock(statsMutex_);
    stats_.totalQueries++;
}

void SpatialManager::updateCollisionStats(size_t collisionCount) {
    std::lock_guard<std::mutex> lock(statsMutex_);
    stats_.totalCollisionChecks += collisionCount;
}

void SpatialManager::calculateGridStats() const {
    if (!spatialGrid_) {
        return;
    }
    
    // This would require access to spatial grid internals
    // For now, just update basic stats
    stats_.totalEntities = entityLookup_.size();
}

Vec2 SpatialManager::generateDefaultPosition(float margin) const {
    static std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
    
    std::uniform_real_distribution<float> xDist(worldMin_.x + margin, worldMax_.x - margin);
    std::uniform_real_distribution<float> yDist(worldMin_.y + margin, worldMax_.y - margin);
    
    return Vec2(xDist(rng), yDist(rng));
}

} // namespace agar