/**
 * @file spatial_grid.hpp
 * @brief Spatial partitioning system for efficient entity queries
 * 
 * This file contains the SpatialGrid class that implements uniform grid-based
 * spatial partitioning for optimized collision detection and Area of Interest
 * calculations in the agar-lite server.
 */

#pragma once

#include "core/entities/entity.hpp"
#include "agar_server/vec2.hpp"
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <string>

namespace agar {

/**
 * @brief Spatial grid interface for entity indexing and queries
 * 
 * Provides the contract for spatial partitioning systems used in
 * collision detection and Area of Interest calculations.
 */
class ISpatialGrid {
public:
    virtual ~ISpatialGrid() = default;
    
    /**
     * @brief Insert an entity into the spatial grid
     * @param entity Pointer to entity to insert
     */
    virtual void insert(Entity* entity) = 0;
    
    /**
     * @brief Remove an entity from the spatial grid
     * @param entityId ID of entity to remove
     */
    virtual void remove(uint32_t entityId) = 0;
    
    /**
     * @brief Update an entity's position in the spatial grid
     * @param entity Pointer to entity to update
     * @param oldPos Previous position (for optimization)
     * @param newPos New position
     */
    virtual void update(Entity* entity, Vec2 oldPos, Vec2 newPos) = 0;
    
    /**
     * @brief Query entities within a circular area
     * @param center Center of query area
     * @param radius Radius of query area
     * @return Vector of entities within the area
     */
    virtual std::vector<Entity*> queryArea(Vec2 center, float radius) = 0;
    
    /**
     * @brief Query entities within a specific grid cell
     * @param cellX X coordinate of cell
     * @param cellY Y coordinate of cell
     * @return Vector of entities in the cell
     */
    virtual std::vector<Entity*> queryCell(int cellX, int cellY) = 0;
};

/**
 * @brief Uniform grid-based spatial partitioning implementation
 * 
 * Divides the world into uniform cells for efficient spatial queries.
 * Provides O(1) insertion/removal and optimized area queries for
 * collision detection and AOI calculations.
 */
class SpatialGrid : public ISpatialGrid {
private:
    // Grid configuration
    float cellSize_;
    Vec2 worldMin_;
    Vec2 worldMax_;
    int gridWidth_;
    int gridHeight_;
    
    // Entity storage
    std::unordered_map<uint32_t, Entity*> entities_;
    std::unordered_map<uint32_t, std::pair<int, int>> entityCells_;
    
    // Grid cells - each cell contains a set of entity IDs
    std::vector<std::vector<std::unordered_set<uint32_t>>> grid_;
    
    /**
     * @brief Convert world position to grid cell coordinates
     * @param pos World position
     * @return Pair of (cellX, cellY) coordinates
     */
    std::pair<int, int> worldToCell(Vec2 pos) const {
        int cellX = static_cast<int>(std::floor((pos.x - worldMin_.x) / cellSize_));
        int cellY = static_cast<int>(std::floor((pos.y - worldMin_.y) / cellSize_));
        
        // Clamp to grid bounds
        cellX = std::clamp(cellX, 0, gridWidth_ - 1);
        cellY = std::clamp(cellY, 0, gridHeight_ - 1);
        
        return {cellX, cellY};
    }
    
    /**
     * @brief Convert grid cell coordinates to world position (cell center)
     * @param cellX X coordinate of cell
     * @param cellY Y coordinate of cell
     * @return World position of cell center
     */
    Vec2 cellToWorld(int cellX, int cellY) const {
        float worldX = worldMin_.x + (cellX + 0.5f) * cellSize_;
        float worldY = worldMin_.y + (cellY + 0.5f) * cellSize_;
        return Vec2(worldX, worldY);
    }
    
    /**
     * @brief Check if cell coordinates are valid
     * @param cellX X coordinate of cell
     * @param cellY Y coordinate of cell
     * @return true if coordinates are within grid bounds
     */
    bool isValidCell(int cellX, int cellY) const {
        return cellX >= 0 && cellX < gridWidth_ && 
               cellY >= 0 && cellY < gridHeight_;
    }
    
    /**
     * @brief Get all cells that intersect with a circular area
     * @param center Center of circular area
     * @param radius Radius of circular area
     * @return Vector of (cellX, cellY) pairs
     */
    std::vector<std::pair<int, int>> getCellsInArea(Vec2 center, float radius) const {
        std::vector<std::pair<int, int>> cells;
        
        // Calculate bounding box of the circular area
        Vec2 minBounds = center - Vec2(radius, radius);
        Vec2 maxBounds = center + Vec2(radius, radius);
        
        // Convert to cell coordinates
        auto minCell = worldToCell(minBounds);
        auto maxCell = worldToCell(maxBounds);
        
        // Iterate through all cells in the bounding box
        for (int cellX = minCell.first; cellX <= maxCell.first; ++cellX) {
            for (int cellY = minCell.second; cellY <= maxCell.second; ++cellY) {
                if (isValidCell(cellX, cellY)) {
                    // Check if cell intersects with the circular area
                    Vec2 cellCenter = cellToWorld(cellX, cellY);
                    float halfCell = cellSize_ * 0.5f;
                    
                    // Use circle-rectangle intersection test
                    Vec2 cellMin = cellCenter - Vec2(halfCell, halfCell);
                    Vec2 cellMax = cellCenter + Vec2(halfCell, halfCell);
                    
                    // Find closest point on rectangle to circle center
                    Vec2 closest = Vec2(
                        std::clamp(center.x, cellMin.x, cellMax.x),
                        std::clamp(center.y, cellMin.y, cellMax.y)
                    );
                    
                    // Check if closest point is within circle
                    if (center.distanceSquaredTo(closest) <= radius * radius) {
                        cells.emplace_back(cellX, cellY);
                    }
                }
            }
        }
        
        return cells;
    }
    
public:
    /**
     * @brief Construct a new SpatialGrid
     * @param cellSize Size of each grid cell in world units
     * @param worldMin Minimum world coordinates
     * @param worldMax Maximum world coordinates
     */
    SpatialGrid(float cellSize, Vec2 worldMin, Vec2 worldMax)
        : cellSize_(cellSize), worldMin_(worldMin), worldMax_(worldMax) {
        
        // Validate parameters
        if (cellSize <= 0.0f) {
            cellSize_ = 100.0f; // Default cell size
        }
        
        if (!worldMin.isValid() || !worldMax.isValid()) {
            worldMin_ = Vec2(0.0f, 0.0f);
            worldMax_ = Vec2(3000.0f, 3000.0f); // Default world size
        }
        
        // Ensure worldMax > worldMin
        if (worldMax_.x <= worldMin_.x || worldMax_.y <= worldMin_.y) {
            worldMin_ = Vec2(0.0f, 0.0f);
            worldMax_ = Vec2(3000.0f, 3000.0f);
        }
        
        // Calculate grid dimensions
        float worldWidth = worldMax_.x - worldMin_.x;
        float worldHeight = worldMax_.y - worldMin_.y;
        
        gridWidth_ = static_cast<int>(std::ceil(worldWidth / cellSize_));
        gridHeight_ = static_cast<int>(std::ceil(worldHeight / cellSize_));
        
        // Ensure minimum grid size
        gridWidth_ = std::max(gridWidth_, 1);
        gridHeight_ = std::max(gridHeight_, 1);
        
        // Initialize grid
        grid_.resize(gridWidth_);
        for (int x = 0; x < gridWidth_; ++x) {
            grid_[x].resize(gridHeight_);
        }
    }
    
    /**
     * @brief Get the cell size used by this grid
     * @return Cell size in world units
     */
    float getCellSize() const { return cellSize_; }
    
    /**
     * @brief Get the world bounds of this grid
     * @return Pair of (worldMin, worldMax)
     */
    std::pair<Vec2, Vec2> getWorldBounds() const {
        return {worldMin_, worldMax_};
    }
    
    /**
     * @brief Get the grid dimensions
     * @return Pair of (gridWidth, gridHeight)
     */
    std::pair<int, int> getGridDimensions() const {
        return {gridWidth_, gridHeight_};
    }
    
    /**
     * @brief Get the total number of entities in the grid
     * @return Entity count
     */
    size_t getEntityCount() const {
        return entities_.size();
    }
    
    /**
     * @brief Clear all entities from the grid
     */
    void clear() {
        entities_.clear();
        entityCells_.clear();
        
        for (int x = 0; x < gridWidth_; ++x) {
            for (int y = 0; y < gridHeight_; ++y) {
                grid_[x][y].clear();
            }
        }
    }
    
    // ISpatialGrid interface implementation
    
    void insert(Entity* entity) override {
        if (!entity) return;
        
        uint32_t entityId = entity->getId();
        Vec2 position = entity->getPosition();
        
        // Remove if already exists (handles re-insertion)
        remove(entityId);
        
        // Add to entity storage
        entities_[entityId] = entity;
        
        // Calculate cell position
        auto cellPos = worldToCell(position);
        entityCells_[entityId] = cellPos;
        
        // Add to grid cell
        if (isValidCell(cellPos.first, cellPos.second)) {
            grid_[cellPos.first][cellPos.second].insert(entityId);
        }
    }
    
    void remove(uint32_t entityId) override {
        auto entityIt = entities_.find(entityId);
        if (entityIt == entities_.end()) {
            return; // Entity not found
        }
        
        // Remove from grid cell
        auto cellIt = entityCells_.find(entityId);
        if (cellIt != entityCells_.end()) {
            int cellX = cellIt->second.first;
            int cellY = cellIt->second.second;
            
            if (isValidCell(cellX, cellY)) {
                grid_[cellX][cellY].erase(entityId);
            }
            
            entityCells_.erase(cellIt);
        }
        
        // Remove from entity storage
        entities_.erase(entityIt);
    }
    
    void update(Entity* entity, Vec2 oldPos, Vec2 newPos) override {
        if (!entity) return;
        
        uint32_t entityId = entity->getId();
        
        // Check if entity exists
        if (entities_.find(entityId) == entities_.end()) {
            // Entity doesn't exist, insert it
            insert(entity);
            return;
        }
        
        // Calculate old and new cell positions
        auto oldCell = worldToCell(oldPos);
        auto newCell = worldToCell(newPos);
        
        // If cell hasn't changed, no update needed
        if (oldCell == newCell) {
            return;
        }
        
        // Remove from old cell
        if (isValidCell(oldCell.first, oldCell.second)) {
            grid_[oldCell.first][oldCell.second].erase(entityId);
        }
        
        // Add to new cell
        if (isValidCell(newCell.first, newCell.second)) {
            grid_[newCell.first][newCell.second].insert(entityId);
        }
        
        // Update cell tracking
        entityCells_[entityId] = newCell;
    }
    
    std::vector<Entity*> queryArea(Vec2 center, float radius) override {
        std::vector<Entity*> result;
        
        if (radius <= 0.0f) {
            return result;
        }
        
        // Get all cells that intersect with the area
        auto cells = getCellsInArea(center, radius);
        
        // Use a set to avoid duplicates (entities might be in multiple cells)
        std::unordered_set<uint32_t> foundEntities;
        
        // Check entities in each cell
        for (const auto& cellPos : cells) {
            int cellX = cellPos.first;
            int cellY = cellPos.second;
            
            if (!isValidCell(cellX, cellY)) continue;
            
            const auto& cellEntities = grid_[cellX][cellY];
            for (uint32_t entityId : cellEntities) {
                // Avoid duplicates
                if (foundEntities.find(entityId) != foundEntities.end()) {
                    continue;
                }
                
                auto entityIt = entities_.find(entityId);
                if (entityIt != entities_.end()) {
                    Entity* entity = entityIt->second;
                    
                    // Check if entity is actually within the circular area
                    float distance = center.distanceTo(entity->getPosition());
                    if (distance <= radius) {
                        result.push_back(entity);
                        foundEntities.insert(entityId);
                    }
                }
            }
        }
        
        return result;
    }
    
    std::vector<Entity*> queryCell(int cellX, int cellY) override {
        std::vector<Entity*> result;
        
        if (!isValidCell(cellX, cellY)) {
            return result;
        }
        
        const auto& cellEntities = grid_[cellX][cellY];
        result.reserve(cellEntities.size());
        
        for (uint32_t entityId : cellEntities) {
            auto entityIt = entities_.find(entityId);
            if (entityIt != entities_.end()) {
                result.push_back(entityIt->second);
            }
        }
        
        return result;
    }
    
    /**
     * @brief Get all entities currently in the grid
     * @return Vector of all entities
     */
    std::vector<Entity*> getAllEntities() const {
        std::vector<Entity*> result;
        result.reserve(entities_.size());
        
        for (const auto& pair : entities_) {
            result.push_back(pair.second);
        }
        
        return result;
    }
    
    /**
     * @brief Get the cell coordinates for a given entity
     * @param entityId ID of the entity
     * @return Pair of (cellX, cellY), or (-1, -1) if entity not found
     */
    std::pair<int, int> getEntityCell(uint32_t entityId) const {
        auto it = entityCells_.find(entityId);
        if (it != entityCells_.end()) {
            return it->second;
        }
        return {-1, -1};
    }
    
    /**
     * @brief Get debug information about the grid state
     * @return String containing grid statistics
     */
    std::string getDebugInfo() const {
        size_t totalEntities = entities_.size();
        size_t occupiedCells = 0;
        size_t maxEntitiesPerCell = 0;
        
        for (int x = 0; x < gridWidth_; ++x) {
            for (int y = 0; y < gridHeight_; ++y) {
                size_t cellCount = grid_[x][y].size();
                if (cellCount > 0) {
                    occupiedCells++;
                    maxEntitiesPerCell = std::max(maxEntitiesPerCell, cellCount);
                }
            }
        }
        
        return "SpatialGrid Debug Info:\n"
               "  Grid Size: " + std::to_string(gridWidth_) + "x" + std::to_string(gridHeight_) + "\n"
               "  Cell Size: " + std::to_string(cellSize_) + "\n"
               "  Total Entities: " + std::to_string(totalEntities) + "\n"
               "  Occupied Cells: " + std::to_string(occupiedCells) + "\n"
               "  Max Entities/Cell: " + std::to_string(maxEntitiesPerCell);
    }
};

} // namespace agar