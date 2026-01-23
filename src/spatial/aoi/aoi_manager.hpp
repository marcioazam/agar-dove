/**
 * @file aoi_manager.hpp
 * @brief Area of Interest (AOI) management for efficient network updates
 * 
 * This file contains the AOI manager that calculates per-player visibility
 * and generates delta updates for efficient network communication.
 */

#pragma once

#include "core/entities/entity.hpp"
#include "agar_server/vec2.hpp"
#include "spatial/grid/spatial_grid.hpp"
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <memory>
#include <mutex>

namespace agar {

/**
 * @brief Delta update information for a player's AOI
 */
struct AOIDelta {
    std::vector<Entity*> addedEntities;    // Entities that entered AOI
    std::vector<uint32_t> removedEntityIds; // IDs of entities that left AOI
    std::vector<Entity*> updatedEntities;  // Entities that changed within AOI
    
    /**
     * @brief Check if delta has any changes
     * @return true if there are any updates to send
     */
    bool hasChanges() const {
        return !addedEntities.empty() || !removedEntityIds.empty() || !updatedEntities.empty();
    }
    
    /**
     * @brief Get total number of changes
     * @return Total count of all changes
     */
    size_t getTotalChanges() const {
        return addedEntities.size() + removedEntityIds.size() + updatedEntities.size();
    }
    
    /**
     * @brief Clear all delta information
     */
    void clear() {
        addedEntities.clear();
        removedEntityIds.clear();
        updatedEntities.clear();
    }
};

/**
 * @brief Per-player AOI state tracking
 */
struct PlayerAOIState {
    uint32_t playerId;
    Vec2 lastPosition;
    float aoiRadius;
    std::unordered_set<uint32_t> knownEntities; // Entities currently in player's AOI
    std::unordered_map<uint32_t, Vec2> entityPositions; // Last known positions for change detection
    
    PlayerAOIState(uint32_t id, float radius = 600.0f) 
        : playerId(id), lastPosition(0.0f, 0.0f), aoiRadius(radius) {}
};

/**
 * @brief AOI Manager for efficient per-player visibility calculations
 * 
 * Manages Area of Interest calculations for all players, tracking which entities
 * are visible to each player and generating delta updates when visibility changes.
 * Uses spatial grid optimization for efficient queries.
 */
class AOIManager {
public:
    /**
     * @brief Construct AOI manager with spatial grid reference
     * @param spatialGrid Reference to the world's spatial grid
     * @param defaultRadius Default AOI radius for new players
     */
    explicit AOIManager(SpatialGrid* spatialGrid, float defaultRadius = 600.0f);
    
    ~AOIManager() = default;
    
    // Player management
    
    /**
     * @brief Add a player to AOI tracking
     * @param playerId Player identifier
     * @param position Initial player position
     * @param aoiRadius AOI radius for this player (optional)
     * @return true if player was added successfully
     */
    bool addPlayer(uint32_t playerId, const Vec2& position, float aoiRadius = 0.0f);
    
    /**
     * @brief Remove a player from AOI tracking
     * @param playerId Player identifier
     * @return true if player was removed
     */
    bool removePlayer(uint32_t playerId);
    
    /**
     * @brief Update player position for AOI calculations
     * @param playerId Player identifier
     * @param newPosition New player position
     * @return true if position was updated
     */
    bool updatePlayerPosition(uint32_t playerId, const Vec2& newPosition);
    
    /**
     * @brief Set AOI radius for a specific player
     * @param playerId Player identifier
     * @param radius New AOI radius
     * @return true if radius was updated
     */
    bool setPlayerAOIRadius(uint32_t playerId, float radius);
    
    // AOI calculations
    
    /**
     * @brief Calculate current visible entities for a player
     * @param playerId Player identifier
     * @return Vector of entities currently visible to the player
     */
    std::vector<Entity*> calculateVisibleEntities(uint32_t playerId);
    
    /**
     * @brief Calculate AOI delta for a player since last update
     * @param playerId Player identifier
     * @return Delta containing added, removed, and updated entities
     */
    AOIDelta calculateAOIDelta(uint32_t playerId);
    
    /**
     * @brief Update AOI state for a player with current visible entities
     * @param playerId Player identifier
     * @param visibleEntities Current visible entities
     */
    void updatePlayerAOIState(uint32_t playerId, const std::vector<Entity*>& visibleEntities);
    
    /**
     * @brief Calculate AOI delta for all players
     * @return Map of player ID to their AOI delta
     */
    std::unordered_map<uint32_t, AOIDelta> calculateAllAOIDeltas();
    
    // Batch operations
    
    /**
     * @brief Update AOI for all players in batch
     * @return Map of player ID to their AOI delta
     */
    std::unordered_map<uint32_t, AOIDelta> updateAllPlayersAOI();
    
    /**
     * @brief Force full AOI recalculation for a player
     * @param playerId Player identifier
     * @return Full list of visible entities
     */
    std::vector<Entity*> forceFullAOIUpdate(uint32_t playerId);
    
    // Query methods
    
    /**
     * @brief Get current AOI state for a player
     * @param playerId Player identifier
     * @return Pointer to AOI state or nullptr if not found
     */
    const PlayerAOIState* getPlayerAOIState(uint32_t playerId) const;
    
    /**
     * @brief Get number of entities currently visible to a player
     * @param playerId Player identifier
     * @return Number of visible entities
     */
    size_t getVisibleEntityCount(uint32_t playerId) const;
    
    /**
     * @brief Check if an entity is visible to a player
     * @param playerId Player identifier
     * @param entityId Entity identifier
     * @return true if entity is visible to player
     */
    bool isEntityVisibleToPlayer(uint32_t playerId, uint32_t entityId) const;
    
    /**
     * @brief Get all players that can see a specific entity
     * @param entityId Entity identifier
     * @return Vector of player IDs that can see the entity
     */
    std::vector<uint32_t> getPlayersWhoCanSeeEntity(uint32_t entityId) const;
    
    // Configuration
    
    /**
     * @brief Set default AOI radius for new players
     * @param radius Default radius
     */
    void setDefaultAOIRadius(float radius) { defaultAOIRadius_ = radius; }
    
    /**
     * @brief Get default AOI radius
     * @return Default AOI radius
     */
    float getDefaultAOIRadius() const { return defaultAOIRadius_; }
    
    /**
     * @brief Enable or disable position-based change detection
     * @param enabled Whether to track entity position changes
     */
    void setPositionChangeDetection(bool enabled) { trackPositionChanges_ = enabled; }
    
    // Statistics and debugging
    
    /**
     * @brief Get total number of tracked players
     * @return Number of players being tracked
     */
    size_t getTrackedPlayerCount() const { return playerStates_.size(); }
    
    /**
     * @brief Get AOI statistics for debugging
     * @return String containing AOI statistics
     */
    std::string getAOIStatistics() const;
    
    /**
     * @brief Validate AOI state consistency
     * @return true if all AOI states are consistent
     */
    bool validateAOIState() const;
    
    /**
     * @brief Clear all AOI state (for testing)
     */
    void clearAllState();

private:
    // Core data
    SpatialGrid* spatialGrid_;
    float defaultAOIRadius_;
    bool trackPositionChanges_;
    
    // Player AOI states
    std::unordered_map<uint32_t, std::unique_ptr<PlayerAOIState>> playerStates_;
    
    // Thread safety
    mutable std::mutex aoiMutex_;
    
    // Helper methods
    
    /**
     * @brief Calculate entities within AOI radius of a position
     * @param center Center position
     * @param radius AOI radius
     * @param excludePlayerId Player ID to exclude from results
     * @return Vector of entities within AOI
     */
    std::vector<Entity*> getEntitiesInAOI(const Vec2& center, float radius, uint32_t excludePlayerId = 0);
    
    /**
     * @brief Detect position changes for entities
     * @param playerState Player's AOI state
     * @param currentEntities Current visible entities
     * @return Vector of entities that changed position
     */
    std::vector<Entity*> detectPositionChanges(PlayerAOIState& playerState, 
                                              const std::vector<Entity*>& currentEntities);
    
    /**
     * @brief Calculate added and removed entities
     * @param playerState Player's AOI state
     * @param currentEntities Current visible entities
     * @param addedEntities Output vector for added entities
     * @param removedEntityIds Output vector for removed entity IDs
     */
    void calculateAddedAndRemoved(const PlayerAOIState& playerState,
                                 const std::vector<Entity*>& currentEntities,
                                 std::vector<Entity*>& addedEntities,
                                 std::vector<uint32_t>& removedEntityIds);
    
    /**
     * @brief Update entity position tracking
     * @param playerState Player's AOI state
     * @param entities Entities to track
     */
    void updateEntityPositionTracking(PlayerAOIState& playerState, 
                                     const std::vector<Entity*>& entities);
    
    /**
     * @brief Validate player state
     * @param playerState Player state to validate
     * @return true if state is valid
     */
    bool validatePlayerState(const PlayerAOIState& playerState) const;
    
    /**
     * @brief Log AOI operation for debugging
     * @param operation Operation description
     * @param playerId Player ID involved
     * @param details Additional details
     */
    void logAOIOperation(const std::string& operation, uint32_t playerId, 
                        const std::string& details = "") const;
};

} // namespace agar