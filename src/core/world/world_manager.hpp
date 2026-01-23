/**
 * @file world_manager.hpp
 * @brief Refactored world manager using modular components with proper abstraction
 * 
 * Orchestrates world state, entity management, and spatial operations
 * using dependency injection and interface-based design for better testability
 * and maintainability.
 */

#pragma once

#include "world_state.hpp"
#include "entity_manager.hpp"
#include "spatial_manager.hpp"
#include "world_component_factory.hpp"
#include "../../include/agar_server/interfaces.hpp"
#include "../../include/agar_server/result.hpp"
#include <memory>
#include <string>
#include <vector>
#include <mutex>

namespace agar {

/**
 * @brief World manager statistics
 */
struct WorldManagerStats {
    WorldStateStats worldStats;
    EntityLifecycleStats entityStats;
    SpatialStats spatialStats;
    size_t totalCollisionsProcessed = 0;
    size_t totalPelletsConsumed = 0;
    
    void reset() {
        worldStats.reset();
        entityStats.reset();
        spatialStats.reset();
        totalCollisionsProcessed = 0;
        totalPelletsConsumed = 0;
    }
};

/**
 * @brief Refactored world manager implementation with dependency injection
 * 
 * Uses composition of specialized components (IWorldState, IEntityManager, ISpatialManager)
 * through dependency injection to provide world management functionality with proper
 * separation of concerns and testability.
 */
class WorldManager : public IWorldManager {
public:
    /**
     * @brief Create world manager with dependency injection
     * @param factory Factory for creating world components
     * @param config World configuration
     */
    explicit WorldManager(std::unique_ptr<IWorldComponentFactory> factory,
                         const WorldConfig& config = {});
    
    /**
     * @brief Create world manager with default factory
     * @param config World configuration
     */
    explicit WorldManager(const WorldConfig& config = {});
    
    ~WorldManager() override;
    
    // IWorldManager implementation
    Result<Player*, std::string> addPlayer(uint32_t playerId, const std::string& playerName, 
                                          const Vec2& startPosition = Vec2(-1, -1)) override;
    Result<void, std::string> removePlayer(uint32_t playerId) override;
    Player* getPlayer(uint32_t playerId) override;
    const Player* getPlayer(uint32_t playerId) const override;
    std::vector<Player*> getAllPlayers() override;
    std::vector<const Player*> getAllPlayers() const override;
    
    Result<void, std::string> updatePlayerPosition(uint32_t playerId, const Vec2& newPosition) override;
    std::vector<uint32_t> detectPlayerCollisions(uint32_t playerId) override;
    Result<uint32_t, std::string> processPlayerCollisions(uint32_t playerId) override;
    
    std::vector<Entity*> getEntitiesInArea(const Vec2& center, float radius) override;
    std::vector<const Entity*> getEntitiesInArea(const Vec2& center, float radius) const override;
    std::vector<Entity*> getVisibleEntities(uint32_t playerId, float aoiRadius) override;
    
    size_t getEntityCount() const override;
    Result<void, std::string> validateWorldState() const override;
    
    /**
     * @brief Initialize the world manager with dependency injection
     * @return Result indicating success or error
     */
    Result<void, std::string> initialize();
    
    /**
     * @brief Initialize the world manager with custom components (for testing)
     * @param components Pre-configured world components
     * @return Result indicating success or error
     */
    Result<void, std::string> initializeWithComponents(IWorldComponentFactory::WorldComponents components);
    
    /**
     * @brief Get world configuration
     * @return World configuration
     */
    const WorldConfig& getConfig() const;
    
    /**
     * @brief Update world configuration
     * @param config New configuration
     * @return Result indicating success or error
     */
    Result<void, std::string> updateConfig(const WorldConfig& config);
    
    /**
     * @brief Get comprehensive world manager statistics
     * @return Combined statistics from all components
     */
    WorldManagerStats getStats() const;
    
    /**
     * @brief Get pellet by ID
     * @param pelletId Pellet ID
     * @return Pointer to pellet or nullptr if not found
     */
    Pellet* getPellet(uint32_t pelletId);
    const Pellet* getPellet(uint32_t pelletId) const;
    
    /**
     * @brief Get all pellets
     * @return Vector of pellet pointers
     */
    std::vector<Pellet*> getAllPellets();
    std::vector<const Pellet*> getAllPellets() const;
    
    /**
     * @brief Respawn pellet at new location
     * @param pelletId Pellet ID
     * @return Result indicating success or error
     */
    Result<void, std::string> respawnPellet(uint32_t pelletId);
    
    /**
     * @brief Consume pellet (used in collision processing)
     * @param playerId Player ID
     * @param pelletId Pellet ID
     * @return Result indicating success or error
     */
    Result<void, std::string> consumePellet(uint32_t playerId, uint32_t pelletId);
    
    /**
     * @brief Find valid spawn position for entity
     * @param entityRadius Entity radius
     * @param margin Additional margin
     * @return Result containing valid position or error
     */
    Result<Vec2, std::string> findValidSpawnPosition(float entityRadius, float margin = 0.0f);
    
    /**
     * @brief Check if position is valid within world bounds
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
     * @brief Get world boundaries
     */
    Vec2 getWorldMin() const;
    Vec2 getWorldMax() const;

private:
    // Component factory for dependency injection
    std::unique_ptr<IWorldComponentFactory> componentFactory_;
    
    // Component instances (interfaces for proper abstraction)
    std::unique_ptr<IWorldState> worldState_;
    std::unique_ptr<IEntityManager> entityManager_;
    std::unique_ptr<ISpatialManager> spatialManager_;
    
    // Configuration
    WorldConfig config_;
    
    // Thread safety
    mutable std::mutex worldMutex_;
    
    // Statistics
    mutable WorldManagerStats stats_;
    mutable std::mutex statsMutex_;
    
    // Initialization state
    bool initialized_;
    
    // Private methods
    
    /**
     * @brief Create world components using factory
     * @return Result indicating success or error
     */
    Result<void, std::string> createComponents();
    
    /**
     * @brief Initialize pellets in the world
     * @return Result indicating success or error
     */
    Result<void, std::string> initializePellets();
    
    /**
     * @brief Setup entity update callback for spatial manager
     */
    void setupEntityUpdateCallback();
    
    /**
     * @brief Update comprehensive statistics
     */
    void updateStats() const;
    
    /**
     * @brief Validate component consistency
     * @return Result indicating validation success or error
     */
    Result<void, std::string> validateComponents() const;
    
    /**
     * @brief Handle entity position update across components
     * @param entity Entity that was updated
     * @param oldPosition Previous position
     * @param newPosition New position
     */
    void handleEntityUpdate(Entity* entity, const Vec2& oldPosition, const Vec2& newPosition);
    
    /**
     * @brief Process single pellet collision
     * @param player Player entity
     * @param pelletId Pellet ID to consume
     * @return true if pellet was successfully consumed
     */
    bool processPelletCollision(Player* player, uint32_t pelletId);
    
    /**
     * @brief Update statistics after collision processing
     * @param pelletsConsumed Number of pellets consumed
     */
    void updateCollisionStats(uint32_t pelletsConsumed);
};

} // namespace agar