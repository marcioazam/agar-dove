/**
 * @file world.hpp
 * @brief Game world management with entity lifecycle and spatial indexing
 * 
 * This file contains the World class that manages the game world state,
 * including player and pellet entities, collision detection, and spatial
 * partitioning for efficient queries.
 */

#pragma once

#include "core/entities/entity.hpp"
#include "spatial/grid/spatial_grid.hpp"
#include "agar_server/vec2.hpp"
#include <memory>
#include <unordered_map>
#include <vector>
#include <random>
#include <mutex>
#include <atomic>

namespace agar {

/**
 * @brief World configuration parameters
 */
struct WorldConfig {
    uint16_t width = 3000;
    uint16_t height = 3000;
    uint32_t pelletCount = 5000;
    float cellSize = 100.0f;
    float baseMass = 10.0f;
    float baseSpeed = 200.0f;
    float pelletMass = 1.0f;
    float pelletRadius = 3.0f;
    
    // Validation
    bool isValid() const {
        return width >= 100 && width <= 32000 &&
               height >= 100 && height <= 32000 &&
               pelletCount >= 100 && pelletCount <= 50000 &&
               cellSize >= 10.0f && cellSize <= 1000.0f &&
               baseMass > 0.0f && baseSpeed > 0.0f &&
               pelletMass > 0.0f && pelletRadius > 0.0f;
    }
};

/**
 * @brief Game world manager with entity lifecycle and spatial optimization
 * 
 * Manages the complete game world state including players, pellets, collision
 * detection, and spatial partitioning. Provides thread-safe operations for
 * multi-threaded server environments.
 */
class World {
public:
    /**
     * @brief Create world with specified configuration
     * @param config World configuration parameters
     */
    explicit World(const WorldConfig& config = {});
    
    ~World();
    
    // World properties
    Vec2 getWorldMin() const { return Vec2(0.0f, 0.0f); }
    Vec2 getWorldMax() const { return Vec2(static_cast<float>(config_.width), 
                                          static_cast<float>(config_.height)); }
    WorldConfig getConfig() const { return config_; }
    
    // Player management
    /**
     * @brief Add a new player to the world
     * @param playerId Unique player identifier
     * @param playerName Player name
     * @param startPosition Starting position (optional, random if not specified)
     * @return Pointer to created player, or nullptr if failed
     */
    Player* addPlayer(uint32_t playerId, const std::string& playerName, 
                     const Vec2& startPosition = Vec2(-1, -1));
    
    /**
     * @brief Remove player from world
     * @param playerId Player identifier
     * @return true if player was removed
     */
    bool removePlayer(uint32_t playerId);
    
    /**
     * @brief Get player by ID
     * @param playerId Player identifier
     * @return Pointer to player or nullptr if not found
     */
    Player* getPlayer(uint32_t playerId);
    const Player* getPlayer(uint32_t playerId) const;
    
    /**
     * @brief Get all players
     */
    std::vector<Player*> getAllPlayers();
    std::vector<const Player*> getAllPlayers() const;
    
    /**
     * @brief Update player position with boundary enforcement
     * @param playerId Player identifier
     * @param newPosition New position
     * @return true if position was updated
     */
    bool updatePlayerPosition(uint32_t playerId, const Vec2& newPosition);
    
    // Pellet management
    /**
     * @brief Initialize pellets in the world
     */
    void initializePellets();
    
    /**
     * @brief Get pellet by ID
     * @param pelletId Pellet identifier
     * @return Pointer to pellet or nullptr if not found
     */
    Pellet* getPellet(uint32_t pelletId);
    const Pellet* getPellet(uint32_t pelletId) const;
    
    /**
     * @brief Get all pellets
     */
    std::vector<Pellet*> getAllPellets();
    std::vector<const Pellet*> getAllPellets() const;
    
    /**
     * @brief Respawn a pellet at random location
     * @param pelletId Pellet identifier
     * @return true if pellet was respawned
     */
    bool respawnPellet(uint32_t pelletId);
    
    /**
     * @brief Process all collisions for a player and consume pellets
     * @param playerId Player identifier
     * @return Number of pellets consumed
     */
    uint32_t processPlayerCollisions(uint32_t playerId);
    
    // Collision detection
    /**
     * @brief Detect collisions for a specific player
     * @param playerId Player identifier
     * @return Vector of pellet IDs that collided with the player
     */
    std::vector<uint32_t> detectPlayerCollisions(uint32_t playerId);
    
    /**
     * @brief Process pellet consumption
     * @param playerId Player identifier
     * @param pelletId Pellet identifier
     * @return true if consumption was successful
     */
    bool consumePellet(uint32_t playerId, uint32_t pelletId);
    
    // Spatial queries
    /**
     * @brief Get entities within area around position
     * @param center Center position
     * @param radius Query radius
     * @return Vector of entities within the area
     */
    std::vector<Entity*> getEntitiesInArea(const Vec2& center, float radius);
    std::vector<const Entity*> getEntitiesInArea(const Vec2& center, float radius) const;
    
    /**
     * @brief Get entities visible to a player (AOI)
     * @param playerId Player identifier
     * @param aoiRadius Area of interest radius
     * @return Vector of visible entities
     */
    std::vector<Entity*> getVisibleEntities(uint32_t playerId, float aoiRadius = 600.0f);
    
    // World state
    /**
     * @brief Get total number of entities
     */
    size_t getEntityCount() const;
    
    /**
     * @brief Get number of active players
     */
    size_t getPlayerCount() const { return players_.size(); }
    
    /**
     * @brief Get number of active pellets
     */
    size_t getPelletCount() const { return pellets_.size(); }
    
    /**
     * @brief Validate world state consistency
     * @return true if world state is consistent
     */
    bool validateWorldState() const;
    
    // Utility methods
    /**
     * @brief Generate random position within world bounds
     * @param margin Margin from edges (default 10.0f)
     * @return Random valid position
     */
    Vec2 generateRandomPosition(float margin = 10.0f);
    
    /**
     * @brief Check if position is within world bounds
     * @param position Position to check
     * @return true if position is valid
     */
    bool isValidPosition(const Vec2& position) const;
    
    /**
     * @brief Clamp position to world bounds
     * @param position Position to clamp
     * @return Clamped position
     */
    Vec2 clampToWorldBounds(const Vec2& position) const;
    
    /**
     * @brief Get spatial grid for AOI calculations
     * @return Pointer to spatial grid
     */
    SpatialGrid* getSpatialGrid() { return spatialGrid_.get(); }
    const SpatialGrid* getSpatialGrid() const { return spatialGrid_.get(); }

private:
    // Configuration
    WorldConfig config_;
    
    // Spatial partitioning
    std::unique_ptr<SpatialGrid> spatialGrid_;
    
    // Entity storage
    std::unordered_map<uint32_t, std::unique_ptr<Player>> players_;
    std::unordered_map<uint32_t, std::unique_ptr<Pellet>> pellets_;
    
    // ID generation
    std::atomic<uint32_t> nextPelletId_;
    
    // Random number generation
    mutable std::mt19937 rng_;
    mutable std::uniform_real_distribution<float> widthDist_;
    mutable std::uniform_real_distribution<float> heightDist_;
    
    // Thread safety
    mutable std::mutex worldMutex_;
    
    // Helper methods
    Vec2 findValidSpawnPosition(float entityRadius, int maxAttempts = 100);
    bool isPositionOccupied(const Vec2& position, float radius, uint32_t excludeId = 0) const;
    void updateSpatialGrid(Entity* entity, const Vec2& oldPosition, const Vec2& newPosition);
    
    // Validation helpers
    bool validateConfig() const;
    void logWorldState() const;
};

} // namespace agar