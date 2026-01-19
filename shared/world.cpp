/**
 * @file world.cpp
 * @brief Implementation of game world management
 */

#include "world.hpp"
#include "math.hpp"
#include <iostream>
#include <algorithm>
#include <chrono>

namespace agar {

World::World(const WorldConfig& config) 
    : config_(config)
    , nextPelletId_(1)
    , rng_(std::chrono::steady_clock::now().time_since_epoch().count())
    , widthDist_(10.0f, static_cast<float>(config_.width) - 10.0f)
    , heightDist_(10.0f, static_cast<float>(config_.height) - 10.0f)
{
    if (!validateConfig()) {
        throw std::invalid_argument("Invalid world configuration");
    }
    
    // Initialize spatial grid
    Vec2 worldMin = getWorldMin();
    Vec2 worldMax = getWorldMax();
    spatialGrid_ = std::make_unique<SpatialGrid>(config_.cellSize, worldMin, worldMax);
    
    std::cout << "World created: " << config_.width << "x" << config_.height 
              << " with " << config_.pelletCount << " pellets" << std::endl;
    
    // Initialize pellets
    initializePellets();
}

World::~World() {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    // Clear spatial grid
    for (auto& pair : players_) {
        spatialGrid_->remove(pair.first);
    }
    for (auto& pair : pellets_) {
        spatialGrid_->remove(pair.first);
    }
    
    std::cout << "World destroyed" << std::endl;
}

Player* World::addPlayer(uint32_t playerId, const std::string& playerName, 
                        const Vec2& startPosition) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    // Check if player already exists
    if (players_.find(playerId) != players_.end()) {
        std::cerr << "Player " << playerId << " already exists" << std::endl;
        return nullptr;
    }
    
    // Determine spawn position
    Vec2 spawnPos = startPosition;
    if (startPosition.x < 0 || startPosition.y < 0 || !isValidPosition(startPosition)) {
        spawnPos = findValidSpawnPosition(calculateRadius(config_.baseMass));
    }
    
    // Create player
    auto player = std::make_unique<Player>(playerId, spawnPos);
    player->setMass(config_.baseMass);
    
    // Add to spatial grid
    spatialGrid_->insert(player.get());
    
    // Store player
    Player* playerPtr = player.get();
    players_[playerId] = std::move(player);
    
    std::cout << "Player " << playerId << " (" << playerName << ") joined at (" 
              << spawnPos.x << ", " << spawnPos.y << ")" << std::endl;
    
    return playerPtr;
}

bool World::removePlayer(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    auto it = players_.find(playerId);
    if (it == players_.end()) {
        return false;
    }
    
    // Remove from spatial grid
    spatialGrid_->remove(playerId);
    
    // Remove from storage
    players_.erase(it);
    
    std::cout << "Player " << playerId << " removed from world" << std::endl;
    return true;
}

Player* World::getPlayer(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    auto it = players_.find(playerId);
    return (it != players_.end()) ? it->second.get() : nullptr;
}

const Player* World::getPlayer(uint32_t playerId) const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    auto it = players_.find(playerId);
    return (it != players_.end()) ? it->second.get() : nullptr;
}

std::vector<Player*> World::getAllPlayers() {
    std::lock_guard<std::mutex> lock(worldMutex_);
    std::vector<Player*> result;
    result.reserve(players_.size());
    
    for (auto& pair : players_) {
        result.push_back(pair.second.get());
    }
    
    return result;
}

std::vector<const Player*> World::getAllPlayers() const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    std::vector<const Player*> result;
    result.reserve(players_.size());
    
    for (const auto& pair : players_) {
        result.push_back(pair.second.get());
    }
    
    return result;
}

bool World::updatePlayerPosition(uint32_t playerId, const Vec2& newPosition) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    auto it = players_.find(playerId);
    if (it == players_.end()) {
        return false;
    }
    
    Player* player = it->second.get();
    Vec2 oldPosition = player->getPosition();
    
    // Clamp position to world bounds
    Vec2 clampedPosition = clampToWorldBounds(newPosition);
    
    // Update player position
    player->setPosition(clampedPosition);
    
    // Update spatial grid
    updateSpatialGrid(player, oldPosition, clampedPosition);
    
    return true;
}

void World::initializePellets() {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    std::cout << "Initializing " << config_.pelletCount << " pellets..." << std::endl;
    
    for (uint32_t i = 0; i < config_.pelletCount; ++i) {
        uint32_t pelletId = nextPelletId_++;
        
        // Find valid spawn position
        Vec2 spawnPos = findValidSpawnPosition(config_.pelletRadius);
        
        // Create pellet
        auto pellet = std::make_unique<Pellet>(pelletId, spawnPos);
        
        // Add to spatial grid
        spatialGrid_->insert(pellet.get());
        
        // Store pellet
        pellets_[pelletId] = std::move(pellet);
    }
    
    std::cout << "Initialized " << pellets_.size() << " pellets" << std::endl;
}

Pellet* World::getPellet(uint32_t pelletId) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    auto it = pellets_.find(pelletId);
    return (it != pellets_.end()) ? it->second.get() : nullptr;
}

const Pellet* World::getPellet(uint32_t pelletId) const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    auto it = pellets_.find(pelletId);
    return (it != pellets_.end()) ? it->second.get() : nullptr;
}

std::vector<Pellet*> World::getAllPellets() {
    std::lock_guard<std::mutex> lock(worldMutex_);
    std::vector<Pellet*> result;
    result.reserve(pellets_.size());
    
    for (auto& pair : pellets_) {
        result.push_back(pair.second.get());
    }
    
    return result;
}

std::vector<const Pellet*> World::getAllPellets() const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    std::vector<const Pellet*> result;
    result.reserve(pellets_.size());
    
    for (const auto& pair : pellets_) {
        result.push_back(pair.second.get());
    }
    
    return result;
}

bool World::respawnPellet(uint32_t pelletId) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    auto it = pellets_.find(pelletId);
    if (it == pellets_.end()) {
        return false;
    }
    
    Pellet* pellet = it->second.get();
    Vec2 oldPosition = pellet->getPosition();
    
    // Find new spawn position with improved algorithm
    Vec2 newPosition = findValidSpawnPosition(config_.pelletRadius, 150); // More attempts for better distribution
    
    // Validate new position
    if (!isValidPosition(newPosition)) {
        std::cerr << "Warning: Failed to find valid respawn position for pellet " << pelletId << std::endl;
        // Use fallback position
        newPosition = generateRandomPosition(config_.pelletRadius);
    }
    
    // Update pellet position
    pellet->setPosition(newPosition);
    
    // Update spatial grid
    updateSpatialGrid(pellet, oldPosition, newPosition);
    
    return true;
}

std::vector<uint32_t> World::detectPlayerCollisions(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    std::vector<uint32_t> collidedPellets;
    
    auto playerIt = players_.find(playerId);
    if (playerIt == players_.end()) {
        return collidedPellets;
    }
    
    Player* player = playerIt->second.get();
    Vec2 playerPos = player->getPosition();
    float playerRadius = player->getRadius();
    
    // Validate player state before collision detection
    if (!player->getPosition().isValid() || playerRadius <= 0.0f) {
        std::cerr << "Warning: Invalid player state for collision detection (ID: " 
                  << playerId << ")" << std::endl;
        return collidedPellets;
    }
    
    // Calculate optimal query radius for spatial grid
    // Use player radius + maximum possible pellet radius + small buffer for precision
    float queryRadius = playerRadius + config_.pelletRadius + 1.0f;
    
    // Query spatial grid for nearby entities
    auto nearbyEntities = spatialGrid_->queryArea(playerPos, queryRadius);
    
    // Check collisions with pellets only
    for (Entity* entity : nearbyEntities) {
        if (entity->getType() == EntityType::PELLET && entity->getId() != playerId) {
            // Validate entity state
            if (!entity->getPosition().isValid() || entity->getRadius() <= 0.0f) {
                continue;
            }
            
            Vec2 pelletPos = entity->getPosition();
            float pelletRadius = entity->getRadius();
            
            // Check circle-circle collision with precise calculation
            if (circleCollision(playerPos, playerRadius, pelletPos, pelletRadius)) {
                collidedPellets.push_back(entity->getId());
            }
        }
    }
    
    return collidedPellets;
}

bool World::consumePellet(uint32_t playerId, uint32_t pelletId) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    auto playerIt = players_.find(playerId);
    auto pelletIt = pellets_.find(pelletId);
    
    if (playerIt == players_.end() || pelletIt == players_.end()) {
        return false;
    }
    
    Player* player = playerIt->second.get();
    Pellet* pellet = pelletIt->second.get();
    
    // Validate entity states
    if (!player->getPosition().isValid() || !pellet->getPosition().isValid() ||
        player->getRadius() <= 0.0f || pellet->getRadius() <= 0.0f) {
        std::cerr << "Warning: Invalid entity state during pellet consumption" << std::endl;
        return false;
    }
    
    // Verify collision with precise calculation
    Vec2 playerPos = player->getPosition();
    Vec2 pelletPos = pellet->getPosition();
    float playerRadius = player->getRadius();
    float pelletRadius = pellet->getRadius();
    
    if (!circleCollision(playerPos, playerRadius, pelletPos, pelletRadius)) {
        return false; // No collision
    }
    
    // Store old values for logging
    float oldMass = player->getMass();
    float oldRadius = player->getRadius();
    
    // Increase player mass (this will automatically recalculate radius and speed)
    player->addMass(config_.pelletMass);
    
    // Verify mass increase was successful
    if (player->getMass() <= oldMass) {
        std::cerr << "Error: Mass increase failed for player " << playerId << std::endl;
        return false;
    }
    
    std::cout << "Player " << playerId << " consumed pellet " << pelletId 
              << " (mass: " << oldMass << " -> " << player->getMass() 
              << ", radius: " << oldRadius << " -> " << player->getRadius() << ")" << std::endl;
    
    // Respawn pellet at new location
    if (!respawnPellet(pelletId)) {
        std::cerr << "Warning: Failed to respawn pellet " << pelletId << std::endl;
        // Don't return false here - consumption was successful even if respawn failed
    }
    
    return true;
}

uint32_t World::processPlayerCollisions(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    uint32_t pelletsConsumed = 0;
    
    auto playerIt = players_.find(playerId);
    if (playerIt == players_.end()) {
        return pelletsConsumed;
    }
    
    Player* player = playerIt->second.get();
    Vec2 playerPos = player->getPosition();
    float playerRadius = player->getRadius();
    
    // Validate player state
    if (!player->getPosition().isValid() || playerRadius <= 0.0f) {
        std::cerr << "Warning: Invalid player state for collision processing (ID: " 
                  << playerId << ")" << std::endl;
        return pelletsConsumed;
    }
    
    // Calculate optimal query radius
    float queryRadius = playerRadius + config_.pelletRadius + 1.0f;
    
    // Query spatial grid for nearby entities
    auto nearbyEntities = spatialGrid_->queryArea(playerPos, queryRadius);
    
    // Process collisions with pellets
    std::vector<uint32_t> pelletsToConsume;
    
    for (Entity* entity : nearbyEntities) {
        if (entity->getType() == EntityType::PELLET && entity->getId() != playerId) {
            // Validate entity state
            if (!entity->getPosition().isValid() || entity->getRadius() <= 0.0f) {
                continue;
            }
            
            Vec2 pelletPos = entity->getPosition();
            float pelletRadius = entity->getRadius();
            
            // Check circle-circle collision
            if (circleCollision(playerPos, playerRadius, pelletPos, pelletRadius)) {
                pelletsToConsume.push_back(entity->getId());
            }
        }
    }
    
    // Consume all collided pellets
    for (uint32_t pelletId : pelletsToConsume) {
        if (consumePellet(playerId, pelletId)) {
            pelletsConsumed++;
            
            // Update player position and radius for subsequent collision checks
            // (mass increase changes radius, which affects collision detection)
            player = playerIt->second.get(); // Refresh pointer
            playerPos = player->getPosition();
            playerRadius = player->getRadius();
        }
    }
    
    return pelletsConsumed;
}

std::vector<Entity*> World::getEntitiesInArea(const Vec2& center, float radius) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    return spatialGrid_->queryArea(center, radius);
}

std::vector<const Entity*> World::getEntitiesInArea(const Vec2& center, float radius) const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    auto entities = spatialGrid_->queryArea(center, radius);
    std::vector<const Entity*> result;
    result.reserve(entities.size());
    
    for (Entity* entity : entities) {
        result.push_back(entity);
    }
    
    return result;
}

std::vector<Entity*> World::getVisibleEntities(uint32_t playerId, float aoiRadius) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    auto playerIt = players_.find(playerId);
    if (playerIt == players_.end()) {
        return {};
    }
    
    Player* player = playerIt->second.get();
    Vec2 playerPos = player->getPosition();
    
    return spatialGrid_->queryArea(playerPos, aoiRadius);
}

size_t World::getEntityCount() const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    return players_.size() + pellets_.size();
}

bool World::validateWorldState() const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    // Check all players are in valid positions
    for (const auto& pair : players_) {
        const Player* player = pair.second.get();
        if (!isValidPosition(player->getPosition())) {
            std::cerr << "Player " << pair.first << " at invalid position" << std::endl;
            return false;
        }
        
        if (player->getMass() <= 0.0f || player->getRadius() <= 0.0f) {
            std::cerr << "Player " << pair.first << " has invalid mass/radius" << std::endl;
            return false;
        }
    }
    
    // Check all pellets are in valid positions
    for (const auto& pair : pellets_) {
        const Pellet* pellet = pair.second.get();
        if (!isValidPosition(pellet->getPosition())) {
            std::cerr << "Pellet " << pair.first << " at invalid position" << std::endl;
            return false;
        }
    }
    
    return true;
}

Vec2 World::generateRandomPosition(float margin) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    std::uniform_real_distribution<float> xDist(margin, static_cast<float>(config_.width) - margin);
    std::uniform_real_distribution<float> yDist(margin, static_cast<float>(config_.height) - margin);
    
    return Vec2(xDist(rng_), yDist(rng_));
}

bool World::isValidPosition(const Vec2& position) const {
    return position.x >= 0.0f && position.x <= static_cast<float>(config_.width) &&
           position.y >= 0.0f && position.y <= static_cast<float>(config_.height);
}

Vec2 World::clampToWorldBounds(const Vec2& position) const {
    return Vec2(
        std::clamp(position.x, 0.0f, static_cast<float>(config_.width)),
        std::clamp(position.y, 0.0f, static_cast<float>(config_.height))
    );
}

Vec2 World::findValidSpawnPosition(float entityRadius, int maxAttempts) {
    for (int attempt = 0; attempt < maxAttempts; ++attempt) {
        Vec2 candidate = generateRandomPosition(entityRadius);
        
        if (!isPositionOccupied(candidate, entityRadius)) {
            return candidate;
        }
    }
    
    // Fallback to random position if no free space found
    return generateRandomPosition(entityRadius);
}

bool World::isPositionOccupied(const Vec2& position, float radius, uint32_t excludeId) const {
    // Query nearby entities
    auto nearbyEntities = spatialGrid_->queryArea(position, radius * 2.0f);
    
    for (Entity* entity : nearbyEntities) {
        if (entity->getId() == excludeId) {
            continue;
        }
        
        Vec2 entityPos = entity->getPosition();
        float entityRadius = entity->getRadius();
        
        // Check if positions would overlap
        float distance = (position - entityPos).length();
        if (distance < radius + entityRadius) {
            return true;
        }
    }
    
    return false;
}

void World::updateSpatialGrid(Entity* entity, const Vec2& oldPosition, const Vec2& newPosition) {
    // Only update if position actually changed
    if ((newPosition - oldPosition).length() > 1e-6f) {
        spatialGrid_->update(entity, oldPosition, newPosition);
    }
}

bool World::validateConfig() const {
    if (!config_.isValid()) {
        std::cerr << "Invalid world configuration" << std::endl;
        return false;
    }
    
    return true;
}

void World::logWorldState() const {
    std::cout << "World State: " << players_.size() << " players, " 
              << pellets_.size() << " pellets" << std::endl;
}

} // namespace agar