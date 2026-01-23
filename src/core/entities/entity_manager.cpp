/**
 * @file entity_manager.cpp
 * @brief Implementation of entity lifecycle management
 */

#include "core/entity_manager.hpp"
#include "math.hpp"
#include <iostream>
#include <algorithm>
#include <chrono>

namespace agar {

EntityManager::EntityManager() 
    : nextEntityId_(1) {
    std::cout << "EntityManager initialized" << std::endl;
}

EntityManager::~EntityManager() {
    clearAllEntities();
    std::cout << "EntityManager destroyed" << std::endl;
}

Result<Player*, std::string> EntityManager::createPlayer(const EntityCreationParams& params) {
    // Validate parameters
    auto validationResult = validateCreationParams(params);
    if (!validationResult.isSuccess()) {
        return Result<Player*, std::string>::failure(validationResult.getError());
    }
    
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    
    // Check if ID is already in use
    if (isEntityIdInUse(params.id)) {
        return Result<Player*, std::string>::failure("Player ID already in use: " + std::to_string(params.id));
    }
    
    // Create player
    auto player = std::make_unique<Player>(params.id, params.position);
    player->setMass(params.mass);
    
    // Store player
    Player* playerPtr = player.get();
    players_[params.id] = std::move(player);
    
    // Update statistics
    updateStatsOnCreation(EntityType::PLAYER);
    
    std::cout << "Player " << params.id << " (" << params.name << ") created at (" 
              << params.position.x << ", " << params.position.y << ")" << std::endl;
    
    return Result<Player*, std::string>::success(playerPtr);
}

Result<Pellet*, std::string> EntityManager::createPellet(const EntityCreationParams& params) {
    // Validate parameters
    auto validationResult = validateCreationParams(params);
    if (!validationResult.isSuccess()) {
        return Result<Pellet*, std::string>::failure(validationResult.getError());
    }
    
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    
    // Check if ID is already in use
    if (isEntityIdInUse(params.id)) {
        return Result<Pellet*, std::string>::failure("Pellet ID already in use: " + std::to_string(params.id));
    }
    
    // Create pellet
    auto pellet = std::make_unique<Pellet>(params.id, params.position);
    
    // Store pellet
    Pellet* pelletPtr = pellet.get();
    pellets_[params.id] = std::move(pellet);
    
    // Update statistics
    updateStatsOnCreation(EntityType::PELLET);
    
    return Result<Pellet*, std::string>::success(pelletPtr);
}

Result<void, std::string> EntityManager::removeEntity(uint32_t entityId) {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    
    // Try to remove from players
    auto playerIt = players_.find(entityId);
    if (playerIt != players_.end()) {
        players_.erase(playerIt);
        updateStatsOnDestruction(EntityType::PLAYER);
        std::cout << "Player " << entityId << " removed" << std::endl;
        return Result<void, std::string>::success();
    }
    
    // Try to remove from pellets
    auto pelletIt = pellets_.find(entityId);
    if (pelletIt != pellets_.end()) {
        pellets_.erase(pelletIt);
        updateStatsOnDestruction(EntityType::PELLET);
        return Result<void, std::string>::success();
    }
    
    return Result<void, std::string>::failure("Entity not found: " + std::to_string(entityId));
}

Entity* EntityManager::getEntity(uint32_t entityId) {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    
    // Check players first
    auto playerIt = players_.find(entityId);
    if (playerIt != players_.end()) {
        return playerIt->second.get();
    }
    
    // Check pellets
    auto pelletIt = pellets_.find(entityId);
    if (pelletIt != pellets_.end()) {
        return pelletIt->second.get();
    }
    
    return nullptr;
}

const Entity* EntityManager::getEntity(uint32_t entityId) const {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    
    // Check players first
    auto playerIt = players_.find(entityId);
    if (playerIt != players_.end()) {
        return playerIt->second.get();
    }
    
    // Check pellets
    auto pelletIt = pellets_.find(entityId);
    if (pelletIt != pellets_.end()) {
        return pelletIt->second.get();
    }
    
    return nullptr;
}

Player* EntityManager::getPlayer(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    auto it = players_.find(playerId);
    return (it != players_.end()) ? it->second.get() : nullptr;
}

const Player* EntityManager::getPlayer(uint32_t playerId) const {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    auto it = players_.find(playerId);
    return (it != players_.end()) ? it->second.get() : nullptr;
}

Pellet* EntityManager::getPellet(uint32_t pelletId) {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    auto it = pellets_.find(pelletId);
    return (it != pellets_.end()) ? it->second.get() : nullptr;
}

const Pellet* EntityManager::getPellet(uint32_t pelletId) const {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    auto it = pellets_.find(pelletId);
    return (it != pellets_.end()) ? it->second.get() : nullptr;
}

std::vector<Player*> EntityManager::getAllPlayers() {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    std::vector<Player*> result;
    result.reserve(players_.size());
    
    for (auto& pair : players_) {
        result.push_back(pair.second.get());
    }
    
    return result;
}

std::vector<const Player*> EntityManager::getAllPlayers() const {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    std::vector<const Player*> result;
    result.reserve(players_.size());
    
    for (const auto& pair : players_) {
        result.push_back(pair.second.get());
    }
    
    return result;
}

std::vector<Pellet*> EntityManager::getAllPellets() {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    std::vector<Pellet*> result;
    result.reserve(pellets_.size());
    
    for (auto& pair : pellets_) {
        result.push_back(pair.second.get());
    }
    
    return result;
}

std::vector<const Pellet*> EntityManager::getAllPellets() const {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    std::vector<const Pellet*> result;
    result.reserve(pellets_.size());
    
    for (const auto& pair : pellets_) {
        result.push_back(pair.second.get());
    }
    
    return result;
}

std::vector<Entity*> EntityManager::getAllEntities() {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    std::vector<Entity*> result;
    result.reserve(players_.size() + pellets_.size());
    
    for (auto& pair : players_) {
        result.push_back(pair.second.get());
    }
    
    for (auto& pair : pellets_) {
        result.push_back(pair.second.get());
    }
    
    return result;
}

std::vector<const Entity*> EntityManager::getAllEntities() const {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    std::vector<const Entity*> result;
    result.reserve(players_.size() + pellets_.size());
    
    for (const auto& pair : players_) {
        result.push_back(pair.second.get());
    }
    
    for (const auto& pair : pellets_) {
        result.push_back(pair.second.get());
    }
    
    return result;
}

Result<void, std::string> EntityManager::updateEntityPosition(uint32_t entityId, const Vec2& newPosition) {
    if (!newPosition.isValid()) {
        return Result<void, std::string>::failure("Invalid position");
    }
    
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    
    Entity* entity = nullptr;
    
    // Find entity
    auto playerIt = players_.find(entityId);
    if (playerIt != players_.end()) {
        entity = playerIt->second.get();
    } else {
        auto pelletIt = pellets_.find(entityId);
        if (pelletIt != pellets_.end()) {
            entity = pelletIt->second.get();
        }
    }
    
    if (!entity) {
        return Result<void, std::string>::failure("Entity not found: " + std::to_string(entityId));
    }
    
    Vec2 oldPosition = entity->getPosition();
    entity->setPosition(newPosition);
    
    // Notify callback if set
    notifyUpdateCallback(entity, oldPosition, newPosition);
    
    return Result<void, std::string>::success();
}

Result<void, std::string> EntityManager::respawnPellet(uint32_t pelletId, const Vec2& newPosition) {
    if (!newPosition.isValid()) {
        return Result<void, std::string>::failure("Invalid position");
    }
    
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    
    auto pelletIt = pellets_.find(pelletId);
    if (pelletIt == pellets_.end()) {
        return Result<void, std::string>::failure("Pellet not found: " + std::to_string(pelletId));
    }
    
    Pellet* pellet = pelletIt->second.get();
    Vec2 oldPosition = pellet->getPosition();
    pellet->setPosition(newPosition);
    
    // Update statistics
    {
        std::lock_guard<std::mutex> statsLock(statsMutex_);
        stats_.pelletsRespawned++;
    }
    
    // Notify callback if set
    notifyUpdateCallback(pellet, oldPosition, newPosition);
    
    return Result<void, std::string>::success();
}

size_t EntityManager::getEntityCount() const {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    return players_.size() + pellets_.size();
}

EntityLifecycleStats EntityManager::getStats() const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    EntityLifecycleStats stats = stats_;
    stats.activeEntities = getEntityCount();
    return stats;
}

void EntityManager::setUpdateCallback(EntityUpdateCallback callback) {
    std::lock_guard<std::mutex> lock(callbackMutex_);
    updateCallback_ = std::move(callback);
}

Result<void, std::string> EntityManager::validateEntities() const {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    
    // Validate all players
    for (const auto& pair : players_) {
        const Player* player = pair.second.get();
        
        if (player->getId() != pair.first) {
            return Result<void, std::string>::failure("Player ID mismatch: " + std::to_string(pair.first));
        }
        
        if (!player->getPosition().isValid()) {
            return Result<void, std::string>::failure("Player has invalid position: " + std::to_string(pair.first));
        }
        
        if (player->getMass() <= 0.0f || player->getRadius() <= 0.0f) {
            return Result<void, std::string>::failure("Player has invalid mass/radius: " + std::to_string(pair.first));
        }
    }
    
    // Validate all pellets
    for (const auto& pair : pellets_) {
        const Pellet* pellet = pair.second.get();
        
        if (pellet->getId() != pair.first) {
            return Result<void, std::string>::failure("Pellet ID mismatch: " + std::to_string(pair.first));
        }
        
        if (!pellet->getPosition().isValid()) {
            return Result<void, std::string>::failure("Pellet has invalid position: " + std::to_string(pair.first));
        }
        
        if (pellet->getRadius() <= 0.0f) {
            return Result<void, std::string>::failure("Pellet has invalid radius: " + std::to_string(pair.first));
        }
    }
    
    return Result<void, std::string>::success();
}

Result<void, std::string> EntityManager::initializePellets(uint32_t count, 
                                                          std::function<Vec2()> positionGenerator) {
    if (!positionGenerator) {
        return Result<void, std::string>::failure("Position generator is null");
    }
    
    std::cout << "Initializing " << count << " pellets..." << std::endl;
    
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t pelletId = getNextEntityId();
        Vec2 position = positionGenerator();
        
        EntityCreationParams params;
        params.id = pelletId;
        params.position = position;
        params.mass = 1.0f; // Default pellet mass
        
        auto result = createPellet(params);
        if (!result.isSuccess()) {
            return Result<void, std::string>::failure("Failed to create pellet " + std::to_string(i) + ": " + result.getError());
        }
    }
    
    std::cout << "Initialized " << count << " pellets successfully" << std::endl;
    return Result<void, std::string>::success();
}

void EntityManager::clearAllEntities() {
    std::lock_guard<std::mutex> lock(entitiesMutex_);
    
    size_t playerCount = players_.size();
    size_t pelletCount = pellets_.size();
    
    players_.clear();
    pellets_.clear();
    
    // Reset statistics
    {
        std::lock_guard<std::mutex> statsLock(statsMutex_);
        stats_.reset();
    }
    
    std::cout << "Cleared " << playerCount << " players and " << pelletCount << " pellets" << std::endl;
}

uint32_t EntityManager::getNextEntityId() {
    return nextEntityId_.fetch_add(1);
}

// Private methods

Result<void, std::string> EntityManager::validateCreationParams(const EntityCreationParams& params) const {
    if (!params.isValid()) {
        return Result<void, std::string>::failure("Invalid creation parameters");
    }
    
    if (params.id == 0) {
        return Result<void, std::string>::failure("Entity ID cannot be zero");
    }
    
    if (!params.position.isValid()) {
        return Result<void, std::string>::failure("Invalid position");
    }
    
    if (params.mass <= 0.0f) {
        return Result<void, std::string>::failure("Mass must be positive");
    }
    
    return Result<void, std::string>::success();
}

bool EntityManager::isEntityIdInUse(uint32_t entityId) const {
    return players_.find(entityId) != players_.end() || 
           pellets_.find(entityId) != pellets_.end();
}

void EntityManager::updateStatsOnCreation(EntityType entityType) {
    std::lock_guard<std::mutex> lock(statsMutex_);
    
    if (entityType == EntityType::PLAYER) {
        stats_.playersCreated++;
    } else if (entityType == EntityType::PELLET) {
        stats_.pelletsCreated++;
    }
}

void EntityManager::updateStatsOnDestruction(EntityType entityType) {
    std::lock_guard<std::mutex> lock(statsMutex_);
    
    if (entityType == EntityType::PLAYER) {
        stats_.playersDestroyed++;
    } else if (entityType == EntityType::PELLET) {
        stats_.pelletsDestroyed++;
    }
}

void EntityManager::notifyUpdateCallback(Entity* entity, const Vec2& oldPosition, const Vec2& newPosition) {
    std::lock_guard<std::mutex> lock(callbackMutex_);
    if (updateCallback_) {
        updateCallback_(entity, oldPosition, newPosition);
    }
}

} // namespace agar