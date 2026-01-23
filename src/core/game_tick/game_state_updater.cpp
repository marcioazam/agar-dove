/**
 * @file game_state_updater.cpp
 * @brief Implementation of game state update and physics processing
 */

#include "game_state_updater.hpp"
#include "../../shared/math.hpp"
#include <algorithm>
#include <iostream>

namespace agar {

GameStateUpdater::GameStateUpdater(World& world, const GameStateUpdaterConfig& config)
    : world_(world)
    , config_(config)
{
    if (!validateConfig()) {
        throw std::invalid_argument("Invalid GameStateUpdater configuration");
    }
}

Result<GameStateStats, std::string> GameStateUpdater::updateGameState(float deltaTime) {
    if (deltaTime <= 0.0f || !std::isfinite(deltaTime)) {
        return Result<GameStateStats, std::string>::failure("Invalid delta time");
    }
    
    // Reset statistics
    currentStats_.reset();
    
    try {
        // Update player positions
        currentStats_.playersUpdated = updatePlayerPositions(deltaTime);
        
        // Process collisions if enabled
        if (config_.enableCollisionProcessing) {
            auto collisionResult = processCollisions();
            if (!collisionResult.isSuccess()) {
                return Result<GameStateStats, std::string>::failure(
                    "Collision processing failed: " + collisionResult.getError());
            }
            currentStats_.collisionsProcessed = collisionResult.getValue();
        }
        
        // Update entity lifecycle if enabled
        if (config_.enableEntitySpawning) {
            auto lifecycleResult = updateEntityLifecycle();
            if (!lifecycleResult.isSuccess()) {
                return Result<GameStateStats, std::string>::failure(
                    "Entity lifecycle update failed: " + lifecycleResult.getError());
            }
            
            auto counts = lifecycleResult.getValue();
            currentStats_.entitiesSpawned = counts.first;
            currentStats_.entitiesRemoved = counts.second;
        }
        
        return Result<GameStateStats, std::string>::success(currentStats_);
        
    } catch (const std::exception& e) {
        return Result<GameStateStats, std::string>::failure(
            "Exception during game state update: " + std::string(e.what()));
    }
}

Result<void, std::string> GameStateUpdater::applyPlayerMovement(uint32_t playerId, 
                                                               const Vec2& velocity, 
                                                               float deltaTime) {
    // Validate inputs
    auto validationResult = validatePlayerMovement(playerId, velocity);
    if (!validationResult.isSuccess()) {
        return validationResult;
    }
    
    if (deltaTime <= 0.0f || !std::isfinite(deltaTime)) {
        return Result<void, std::string>::failure("Invalid delta time");
    }
    
    // Get player
    Player* player = world_.getPlayer(playerId);
    if (!player) {
        return Result<void, std::string>::failure("Player not found: " + std::to_string(playerId));
    }
    
    // Clamp velocity to maximum allowed speed
    Vec2 clampedVelocity = clampVelocity(velocity);
    
    // Calculate new position
    Vec2 currentPos = player->getPosition();
    Vec2 newPos = currentPos + clampedVelocity * deltaTime;
    
    // Update player position (world handles boundary clamping)
    if (!world_.updatePlayerPosition(playerId, newPos)) {
        return Result<void, std::string>::failure("Failed to update player position");
    }
    
    return Result<void, std::string>::success();
}

Result<size_t, std::string> GameStateUpdater::processCollisions() {
    try {
        size_t totalCollisions = 0;
        
        // Get all players
        auto allPlayers = world_.getAllPlayers();
        
        // Process collisions for each player
        for (Player* player : allPlayers) {
            if (player) {
                totalCollisions += processPlayerCollisions(player->getId());
            }
        }
        
        return Result<size_t, std::string>::success(totalCollisions);
        
    } catch (const std::exception& e) {
        return Result<size_t, std::string>::failure(
            "Exception during collision processing: " + std::string(e.what()));
    }
}

Result<std::pair<size_t, size_t>, std::string> GameStateUpdater::updateEntityLifecycle() {
    try {
        size_t spawned = spawnNewEntities();
        size_t removed = removeExpiredEntities();
        
        return Result<std::pair<size_t, size_t>, std::string>::success({spawned, removed});
        
    } catch (const std::exception& e) {
        return Result<std::pair<size_t, size_t>, std::string>::failure(
            "Exception during entity lifecycle update: " + std::string(e.what()));
    }
}

Result<size_t, std::string> GameStateUpdater::processBatchMovements(
    const std::vector<PlayerMovement>& movements) {
    
    size_t processed = 0;
    
    for (const PlayerMovement& movement : movements) {
        auto result = applyPlayerMovement(movement.playerId, movement.velocity, movement.deltaTime);
        if (result.isSuccess()) {
            processed++;
        }
        // Continue processing other movements even if one fails
    }
    
    return Result<size_t, std::string>::success(processed);
}

Result<void, std::string> GameStateUpdater::validatePlayerMovement(uint32_t playerId, 
                                                                  const Vec2& velocity) const {
    if (playerId == 0) {
        return Result<void, std::string>::failure("Invalid player ID: 0");
    }
    
    if (!isValidVelocity(velocity)) {
        return Result<void, std::string>::failure("Invalid velocity vector");
    }
    
    // Check if player exists
    const Player* player = world_.getPlayer(playerId);
    if (!player) {
        return Result<void, std::string>::failure("Player not found: " + std::to_string(playerId));
    }
    
    return Result<void, std::string>::success();
}

size_t GameStateUpdater::updatePlayerPositions(float deltaTime) {
    size_t updated = 0;
    
    // Get all players
    auto allPlayers = world_.getAllPlayers();
    
    for (Player* player : allPlayers) {
        if (player) {
            // Players with zero velocity don't need position updates
            // This is handled by individual movement applications
            updated++;
        }
    }
    
    return updated;
}

size_t GameStateUpdater::processPlayerCollisions(uint32_t playerId) {
    // Delegate to world's collision processing
    return world_.processPlayerCollisions(playerId);
}

size_t GameStateUpdater::spawnNewEntities() {
    // This would typically check if more pellets need to be spawned
    // For now, delegate to world's spawning logic
    size_t spawned = 0;
    
    // Example: Maintain minimum pellet count
    size_t currentPellets = world_.getPelletCount();
    size_t targetPellets = world_.getTargetPelletCount();
    
    if (currentPellets < targetPellets) {
        size_t toSpawn = std::min(targetPellets - currentPellets, 
                                 static_cast<size_t>(config_.maxEntitiesPerTick));
        
        for (size_t i = 0; i < toSpawn; ++i) {
            if (world_.spawnRandomPellet()) {
                spawned++;
            }
        }
    }
    
    return spawned;
}

size_t GameStateUpdater::removeExpiredEntities() {
    // Remove entities that are marked for removal
    return world_.removeExpiredEntities();
}

bool GameStateUpdater::isValidVelocity(const Vec2& velocity) const {
    // Check for NaN or infinite values
    if (!velocity.isValid()) {
        return false;
    }
    
    // Check magnitude is reasonable
    float magnitude = velocity.length();
    if (!std::isfinite(magnitude)) {
        return false;
    }
    
    return true;
}

Vec2 GameStateUpdater::clampVelocity(const Vec2& velocity) const {
    float magnitude = velocity.length();
    
    if (magnitude <= config_.maxMovementSpeed) {
        return velocity;
    }
    
    // Normalize and scale to max speed
    if (magnitude > 0.0f) {
        return velocity * (config_.maxMovementSpeed / magnitude);
    }
    
    return Vec2(0.0f, 0.0f);
}

bool GameStateUpdater::validateConfig() const {
    return config_.isValid();
}

} // namespace agar