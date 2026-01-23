/**
 * @file game_state_updater.hpp
 * @brief Game state update and physics processing component
 * 
 * Handles world state updates, collision processing, and physics
 * calculations for the game server.
 */

#pragma once

#include "agar_server/result.hpp"
#include "core/world/world.hpp"
#include "agar_server/vec2.hpp"
#include <cstdint>
#include <vector>
#include <functional>

namespace agar {

/**
 * @brief Game state update statistics
 */
struct GameStateStats {
    size_t playersUpdated = 0;
    size_t collisionsProcessed = 0;
    size_t entitiesSpawned = 0;
    size_t entitiesRemoved = 0;
    
    void reset() {
        playersUpdated = 0;
        collisionsProcessed = 0;
        entitiesSpawned = 0;
        entitiesRemoved = 0;
    }
};

/**
 * @brief Player movement data
 */
struct PlayerMovement {
    uint32_t playerId;
    Vec2 velocity;
    float deltaTime;
    
    PlayerMovement(uint32_t id, const Vec2& vel, float dt)
        : playerId(id), velocity(vel), deltaTime(dt) {}
};

/**
 * @brief Interface for game state updates
 */
class IGameStateUpdater {
public:
    virtual ~IGameStateUpdater() = default;
    
    /**
     * @brief Update all game state for a single tick
     * @param deltaTime Time elapsed since last update
     * @return Result with update statistics or error
     */
    virtual Result<GameStateStats, std::string> updateGameState(float deltaTime) = 0;
    
    /**
     * @brief Apply player movement
     * @param playerId Player identifier
     * @param velocity Movement velocity
     * @param deltaTime Time step
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> applyPlayerMovement(uint32_t playerId, 
                                                         const Vec2& velocity, 
                                                         float deltaTime) = 0;
    
    /**
     * @brief Process collisions for all entities
     * @return Result with collision count or error
     */
    virtual Result<size_t, std::string> processCollisions() = 0;
    
    /**
     * @brief Update entity spawning and removal
     * @return Result with spawn/removal counts or error
     */
    virtual Result<std::pair<size_t, size_t>, std::string> updateEntityLifecycle() = 0;
    
    /**
     * @brief Get current update statistics
     */
    virtual GameStateStats getCurrentStats() const = 0;
};

/**
 * @brief Game state updater configuration
 */
struct GameStateUpdaterConfig {
    float maxMovementSpeed = 500.0f;          // Maximum allowed movement speed
    bool enableCollisionProcessing = true;     // Enable collision detection
    bool enableEntitySpawning = true;         // Enable automatic entity spawning
    uint32_t maxEntitiesPerTick = 100;        // Maximum entities to process per tick
    
    bool isValid() const {
        return maxMovementSpeed > 0.0f && std::isfinite(maxMovementSpeed) &&
               maxEntitiesPerTick > 0 && maxEntitiesPerTick <= 10000;
    }
};

/**
 * @brief Game state updater implementation
 * 
 * Handles world state updates, player movement, collision detection,
 * and entity lifecycle management for each game tick.
 */
class GameStateUpdater : public IGameStateUpdater {
public:
    /**
     * @brief Create game state updater
     * @param world Game world reference
     * @param config Updater configuration
     */
    explicit GameStateUpdater(World& world, 
                             const GameStateUpdaterConfig& config = {});
    
    ~GameStateUpdater() override = default;
    
    // IGameStateUpdater implementation
    Result<GameStateStats, std::string> updateGameState(float deltaTime) override;
    Result<void, std::string> applyPlayerMovement(uint32_t playerId, 
                                                 const Vec2& velocity, 
                                                 float deltaTime) override;
    Result<size_t, std::string> processCollisions() override;
    Result<std::pair<size_t, size_t>, std::string> updateEntityLifecycle() override;
    GameStateStats getCurrentStats() const override { return currentStats_; }
    
    /**
     * @brief Process a batch of player movements
     * @param movements Vector of player movements to apply
     * @return Result with number of movements applied or error
     */
    Result<size_t, std::string> processBatchMovements(const std::vector<PlayerMovement>& movements);
    
    /**
     * @brief Validate player movement
     * @param playerId Player identifier
     * @param velocity Movement velocity
     * @return Result indicating if movement is valid
     */
    Result<void, std::string> validatePlayerMovement(uint32_t playerId, const Vec2& velocity) const;

private:
    // Core data
    World& world_;
    GameStateUpdaterConfig config_;
    
    // Statistics
    GameStateStats currentStats_;
    
    // Private methods
    
    /**
     * @brief Update player positions based on velocities
     * @param deltaTime Time step
     * @return Number of players updated
     */
    size_t updatePlayerPositions(float deltaTime);
    
    /**
     * @brief Process collisions for a specific player
     * @param playerId Player identifier
     * @return Number of collisions processed
     */
    size_t processPlayerCollisions(uint32_t playerId);
    
    /**
     * @brief Spawn new entities if needed
     * @return Number of entities spawned
     */
    size_t spawnNewEntities();
    
    /**
     * @brief Remove expired or consumed entities
     * @return Number of entities removed
     */
    size_t removeExpiredEntities();
    
    /**
     * @brief Validate movement velocity
     * @param velocity Velocity to validate
     * @return true if velocity is valid
     */
    bool isValidVelocity(const Vec2& velocity) const;
    
    /**
     * @brief Clamp velocity to maximum allowed speed
     * @param velocity Velocity to clamp
     * @return Clamped velocity
     */
    Vec2 clampVelocity(const Vec2& velocity) const;
    
    /**
     * @brief Validate configuration
     * @return true if configuration is valid
     */
    bool validateConfig() const;
};

} // namespace agar