/**
 * @file aoi_manager.cpp
 * @brief Implementation of Area of Interest (AOI) management
 */

#include "spatial/aoi/aoi_manager.hpp"
#include "agar_server/math_utils.hpp"
#include <iostream>
#include <algorithm>
#include <sstream>

namespace agar {

AOIManager::AOIManager(SpatialGrid* spatialGrid, float defaultRadius)
    : spatialGrid_(spatialGrid)
    , defaultAOIRadius_(defaultRadius)
    , trackPositionChanges_(true)
{
    if (!spatialGrid_) {
        throw std::invalid_argument("AOIManager requires valid spatial grid");
    }
    
    if (defaultRadius <= 0.0f || !std::isfinite(defaultRadius)) {
        throw std::invalid_argument("AOI radius must be positive and finite");
    }
    
    std::cout << "AOI Manager initialized with default radius: " << defaultRadius << std::endl;
}

bool AOIManager::addPlayer(uint32_t playerId, const Vec2& position, float aoiRadius) {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    // Input validation
    if (playerId == 0) {
        std::cerr << "Invalid player ID: 0" << std::endl;
        return false;
    }
    
    if (!position.isValid()) {
        std::cerr << "Invalid position for player " << playerId << std::endl;
        return false;
    }
    
    // Check if player already exists
    if (playerStates_.find(playerId) != playerStates_.end()) {
        std::cerr << "Player " << playerId << " already exists in AOI manager" << std::endl;
        return false;
    }
    
    // Use default radius if not specified or invalid
    float radius = (aoiRadius > 0.0f && std::isfinite(aoiRadius)) ? aoiRadius : defaultAOIRadius_;
    
    // Create player AOI state
    auto playerState = std::make_unique<PlayerAOIState>(playerId, radius);
    playerState->lastPosition = position;
    
    // Store player state
    playerStates_[playerId] = std::move(playerState);
    
    logAOIOperation("ADD_PLAYER", playerId, "radius=" + std::to_string(radius));
    return true;
}

bool AOIManager::removePlayer(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    auto it = playerStates_.find(playerId);
    if (it == playerStates_.end()) {
        return false;
    }
    
    playerStates_.erase(it);
    logAOIOperation("REMOVE_PLAYER", playerId);
    return true;
}

bool AOIManager::updatePlayerPosition(uint32_t playerId, const Vec2& newPosition) {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    // Input validation
    if (!newPosition.isValid()) {
        std::cerr << "Invalid position update for player " << playerId << std::endl;
        return false;
    }
    
    auto it = playerStates_.find(playerId);
    if (it == playerStates_.end()) {
        std::cerr << "Player " << playerId << " not found in AOI manager" << std::endl;
        return false;
    }
    
    PlayerAOIState* playerState = it->second.get();
    playerState->lastPosition = newPosition;
    
    return true;
}

bool AOIManager::setPlayerAOIRadius(uint32_t playerId, float radius) {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    // Input validation
    if (radius <= 0.0f || !std::isfinite(radius)) {
        std::cerr << "Invalid AOI radius: " << radius << std::endl;
        return false;
    }
    
    auto it = playerStates_.find(playerId);
    if (it == playerStates_.end()) {
        return false;
    }
    
    PlayerAOIState* playerState = it->second.get();
    playerState->aoiRadius = radius;
    
    logAOIOperation("UPDATE_RADIUS", playerId, "radius=" + std::to_string(radius));
    return true;
}

std::vector<Entity*> AOIManager::calculateVisibleEntities(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    auto it = playerStates_.find(playerId);
    if (it == playerStates_.end()) {
        return {};
    }
    
    const PlayerAOIState* playerState = it->second.get();
    return getEntitiesInAOI(playerState->lastPosition, playerState->aoiRadius, playerId);
}

AOIDelta AOIManager::calculateAOIDelta(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    AOIDelta delta;
    
    auto it = playerStates_.find(playerId);
    if (it == playerStates_.end()) {
        return delta;
    }
    
    PlayerAOIState* playerState = it->second.get();
    
    // Get current visible entities
    std::vector<Entity*> currentEntities = getEntitiesInAOI(
        playerState->lastPosition, playerState->aoiRadius, playerId);
    
    // Calculate added and removed entities
    calculateAddedAndRemoved(*playerState, currentEntities, 
                            delta.addedEntities, delta.removedEntityIds);
    
    // Detect position changes if enabled
    if (trackPositionChanges_) {
        delta.updatedEntities = detectPositionChanges(*playerState, currentEntities);
    }
    
    // Update player state with current entities
    updatePlayerAOIState(playerId, currentEntities);
    
    return delta;
}

void AOIManager::updatePlayerAOIState(uint32_t playerId, const std::vector<Entity*>& visibleEntities) {
    auto it = playerStates_.find(playerId);
    if (it == playerStates_.end()) {
        return;
    }
    
    PlayerAOIState* playerState = it->second.get();
    
    // Update known entities set
    playerState->knownEntities.clear();
    for (Entity* entity : visibleEntities) {
        if (entity && entity->getId() != playerId) {
            playerState->knownEntities.insert(entity->getId());
        }
    }
    
    // Update position tracking if enabled
    if (trackPositionChanges_) {
        updateEntityPositionTracking(*playerState, visibleEntities);
    }
}

std::unordered_map<uint32_t, AOIDelta> AOIManager::calculateAllAOIDeltas() {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    std::unordered_map<uint32_t, AOIDelta> allDeltas;
    
    for (auto& pair : playerStates_) {
        uint32_t playerId = pair.first;
        AOIDelta delta = calculateAOIDelta(playerId);
        
        if (delta.hasChanges()) {
            allDeltas[playerId] = std::move(delta);
        }
    }
    
    return allDeltas;
}

std::unordered_map<uint32_t, AOIDelta> AOIManager::updateAllPlayersAOI() {
    return calculateAllAOIDeltas();
}

std::vector<Entity*> AOIManager::forceFullAOIUpdate(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    auto it = playerStates_.find(playerId);
    if (it == playerStates_.end()) {
        return {};
    }
    
    PlayerAOIState* playerState = it->second.get();
    
    // Clear known entities to force full update
    playerState->knownEntities.clear();
    playerState->entityPositions.clear();
    
    // Get all visible entities
    std::vector<Entity*> visibleEntities = getEntitiesInAOI(
        playerState->lastPosition, playerState->aoiRadius, playerId);
    
    // Update state
    updatePlayerAOIState(playerId, visibleEntities);
    
    logAOIOperation("FORCE_FULL_UPDATE", playerId, 
                   "entities=" + std::to_string(visibleEntities.size()));
    
    return visibleEntities;
}

const PlayerAOIState* AOIManager::getPlayerAOIState(uint32_t playerId) const {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    auto it = playerStates_.find(playerId);
    return (it != playerStates_.end()) ? it->second.get() : nullptr;
}

size_t AOIManager::getVisibleEntityCount(uint32_t playerId) const {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    auto it = playerStates_.find(playerId);
    return (it != playerStates_.end()) ? it->second->knownEntities.size() : 0;
}

bool AOIManager::isEntityVisibleToPlayer(uint32_t playerId, uint32_t entityId) const {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    auto it = playerStates_.find(playerId);
    if (it == playerStates_.end()) {
        return false;
    }
    
    const PlayerAOIState* playerState = it->second.get();
    return playerState->knownEntities.find(entityId) != playerState->knownEntities.end();
}

std::vector<uint32_t> AOIManager::getPlayersWhoCanSeeEntity(uint32_t entityId) const {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    std::vector<uint32_t> players;
    
    for (const auto& pair : playerStates_) {
        const PlayerAOIState* playerState = pair.second.get();
        if (playerState->knownEntities.find(entityId) != playerState->knownEntities.end()) {
            players.push_back(pair.first);
        }
    }
    
    return players;
}

std::string AOIManager::getAOIStatistics() const {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    std::ostringstream stats;
    stats << "AOI Statistics:\n";
    stats << "  Tracked players: " << playerStates_.size() << "\n";
    stats << "  Default radius: " << defaultAOIRadius_ << "\n";
    stats << "  Position tracking: " << (trackPositionChanges_ ? "enabled" : "disabled") << "\n";
    
    size_t totalKnownEntities = 0;
    for (const auto& pair : playerStates_) {
        totalKnownEntities += pair.second->knownEntities.size();
    }
    
    if (!playerStates_.empty()) {
        stats << "  Average entities per player: " 
              << (totalKnownEntities / playerStates_.size()) << "\n";
    }
    
    return stats.str();
}

bool AOIManager::validateAOIState() const {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    
    for (const auto& pair : playerStates_) {
        if (!validatePlayerState(*pair.second)) {
            return false;
        }
    }
    
    return true;
}

void AOIManager::clearAllState() {
    std::lock_guard<std::mutex> lock(aoiMutex_);
    playerStates_.clear();
    logAOIOperation("CLEAR_ALL", 0);
}

// Private helper methods

std::vector<Entity*> AOIManager::getEntitiesInAOI(const Vec2& center, float radius, uint32_t excludePlayerId) {
    if (!spatialGrid_) {
        return {};
    }
    
    // Input validation
    if (!center.isValid() || radius <= 0.0f || !std::isfinite(radius)) {
        return {};
    }
    
    // Query spatial grid
    std::vector<Entity*> entities = spatialGrid_->queryArea(center, radius);
    
    // Filter out the player themselves
    entities.erase(
        std::remove_if(entities.begin(), entities.end(),
            [excludePlayerId](Entity* entity) {
                return !entity || entity->getId() == excludePlayerId;
            }),
        entities.end()
    );
    
    return entities;
}

std::vector<Entity*> AOIManager::detectPositionChanges(PlayerAOIState& playerState, 
                                                      const std::vector<Entity*>& currentEntities) {
    std::vector<Entity*> changedEntities;
    
    for (Entity* entity : currentEntities) {
        if (!entity) continue;
        
        uint32_t entityId = entity->getId();
        Vec2 currentPos = entity->getPosition();
        
        // Check if we have a previous position recorded
        auto it = playerState.entityPositions.find(entityId);
        if (it != playerState.entityPositions.end()) {
            Vec2 lastPos = it->second;
            
            // Check if position changed significantly
            float distance = (currentPos - lastPos).length();
            if (distance > 1.0f) { // Threshold for significant movement
                changedEntities.push_back(entity);
            }
        }
    }
    
    return changedEntities;
}

void AOIManager::calculateAddedAndRemoved(const PlayerAOIState& playerState,
                                         const std::vector<Entity*>& currentEntities,
                                         std::vector<Entity*>& addedEntities,
                                         std::vector<uint32_t>& removedEntityIds) {
    // Build set of current entity IDs
    std::unordered_set<uint32_t> currentEntityIds;
    for (Entity* entity : currentEntities) {
        if (entity) {
            currentEntityIds.insert(entity->getId());
        }
    }
    
    // Find added entities (in current but not in known)
    for (Entity* entity : currentEntities) {
        if (entity && playerState.knownEntities.find(entity->getId()) == playerState.knownEntities.end()) {
            addedEntities.push_back(entity);
        }
    }
    
    // Find removed entities (in known but not in current)
    for (uint32_t knownId : playerState.knownEntities) {
        if (currentEntityIds.find(knownId) == currentEntityIds.end()) {
            removedEntityIds.push_back(knownId);
        }
    }
}

void AOIManager::updateEntityPositionTracking(PlayerAOIState& playerState, 
                                             const std::vector<Entity*>& entities) {
    // Clear old positions
    playerState.entityPositions.clear();
    
    // Record current positions
    for (Entity* entity : entities) {
        if (entity) {
            playerState.entityPositions[entity->getId()] = entity->getPosition();
        }
    }
}

bool AOIManager::validatePlayerState(const PlayerAOIState& playerState) const {
    // Validate player ID
    if (playerState.playerId == 0) {
        std::cerr << "Invalid player ID in AOI state" << std::endl;
        return false;
    }
    
    // Validate position
    if (!playerState.lastPosition.isValid()) {
        std::cerr << "Invalid position in AOI state for player " << playerState.playerId << std::endl;
        return false;
    }
    
    // Validate radius
    if (playerState.aoiRadius <= 0.0f || !std::isfinite(playerState.aoiRadius)) {
        std::cerr << "Invalid AOI radius for player " << playerState.playerId << std::endl;
        return false;
    }
    
    return true;
}

void AOIManager::logAOIOperation(const std::string& operation, uint32_t playerId, 
                                const std::string& details) const {
    std::cout << "AOI[" << operation << "] Player " << playerId;
    if (!details.empty()) {
        std::cout << " (" << details << ")";
    }
    std::cout << std::endl;
}

} // namespace agar