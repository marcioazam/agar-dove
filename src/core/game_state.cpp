/**
 * @file game_state.cpp
 * @brief Authoritative game state implementation — tick logic, collisions, snapshots.
 *
 * Extracted from server/main.cpp for modularity. Preserves exact behavior parity.
 */

#include "core/game_state.hpp"

namespace agar {

// ============================================================================
// Construction
// ============================================================================

GameState::GameState(uint16_t worldWidth, uint16_t worldHeight)
    : worldWidth_(worldWidth)
    , worldHeight_(worldHeight)
    , serverTick_(0)
    , nextPelletId_(PELLET_ID_START)
{
    std::random_device rd;
    rng_.seed(rd());
    spawnInitialPellets();
}

// ============================================================================
// Player lifecycle
// ============================================================================

void GameState::addPlayer(uint32_t playerId, const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);

    PlayerState player;
    player.id      = playerId;
    player.name    = name;
    player.x       = getRandomFloat(100.0f, worldWidth_ - 100.0f);
    player.y       = getRandomFloat(100.0f, worldHeight_ - 100.0f);
    player.targetX = 0.0f;
    player.targetY = 0.0f;
    player.radius  = 20.0f;
    player.mass    = 100.0f;
    player.active  = true;

    players_[playerId] = player;
    std::cout << "[GAME] Player " << playerId << " spawned at ("
              << player.x << ", " << player.y << ")" << std::endl;
}

void GameState::removePlayer(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(mutex_);
    players_.erase(playerId);
}

void GameState::updatePlayerInput(uint32_t playerId, float dirX, float dirY) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = players_.find(playerId);
    if (it != players_.end()) {
        it->second.targetX = dirX;
        it->second.targetY = dirY;
    }
}

std::vector<uint32_t> GameState::getActivePlayerIds() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<uint32_t> ids;
    for (const auto& [id, player] : players_) {
        if (player.active) {
            ids.push_back(id);
        }
    }
    return ids;
}

// ============================================================================
// Tick
// ============================================================================

void GameState::tick(float deltaTime) {
    std::lock_guard<std::mutex> lock(mutex_);
    serverTick_++;

    eatenPelletIds_.clear();

    const float baseSpeed = 200.0f;

    for (auto& [id, player] : players_) {
        if (!player.active) continue;

        // Speed inversely proportional to sqrt(mass)
        float speedMultiplier = 1.0f / std::sqrt(player.mass / 100.0f);
        float speed = baseSpeed * speedMultiplier * deltaTime;

        // Move
        player.x += player.targetX * speed;
        player.y += player.targetY * speed;

        // Clamp to world bounds
        player.x = std::max(player.radius, std::min(player.x, static_cast<float>(worldWidth_) - player.radius));
        player.y = std::max(player.radius, std::min(player.y, static_cast<float>(worldHeight_) - player.radius));

        // Pellet collisions
        for (auto& [pelletId, pellet] : pellets_) {
            if (!pellet.active) continue;

            float dx = player.x - pellet.x;
            float dy = player.y - pellet.y;
            float distSq = dx * dx + dy * dy;
            float eatDist = player.radius;

            if (distSq < eatDist * eatDist) {
                pellet.active = false;
                eatenPelletIds_.push_back(pelletId);

                player.mass += 1.0f;
                player.radius = 20.0f * std::sqrt(player.mass / 100.0f);
            }
        }
    }

    // Respawn eaten pellets
    for (uint32_t pelletId : eatenPelletIds_) {
        pellets_.erase(pelletId);
        spawnPelletInternal();
    }
}

// ============================================================================
// Snapshot building
// ============================================================================

SnapshotData GameState::buildSnapshotForPlayer(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(mutex_);

    SnapshotData data;
    data.delta.header.type = ProtocolMessageType::SNAPSHOT_DELTA;
    data.delta.serverTick  = static_cast<uint32_t>(serverTick_);

    // Own player state
    auto it = players_.find(playerId);
    if (it != players_.end()) {
        data.delta.playerState.id     = it->second.id;
        data.delta.playerState.type   = EntityType::PLAYER;
        data.delta.playerState.x      = it->second.x;
        data.delta.playerState.y      = it->second.y;
        data.delta.playerState.radius = it->second.radius;
    }

    bool isFirstSnapshot = (playerLastTick_.find(playerId) == playerLastTick_.end());

    if (isFirstSnapshot) {
        // Send ALL entities as added
        for (const auto& [pelletId, pellet] : pellets_) {
            if (!pellet.active) continue;
            EntityData entity;
            entity.id     = pellet.id;
            entity.type   = EntityType::PELLET;
            entity.x      = pellet.x;
            entity.y      = pellet.y;
            entity.radius = pellet.radius;
            data.addedEntities.push_back(entity);
        }

        for (const auto& [otherId, otherPlayer] : players_) {
            if (otherId == playerId || !otherPlayer.active) continue;
            EntityData entity;
            entity.id     = otherPlayer.id;
            entity.type   = EntityType::PLAYER;
            entity.x      = otherPlayer.x;
            entity.y      = otherPlayer.y;
            entity.radius = otherPlayer.radius;
            data.addedEntities.push_back(entity);
        }

        playerLastTick_[playerId] = serverTick_;
    } else {
        // Delta: removed pellets + updated players
        data.removedIds = eatenPelletIds_;

        for (const auto& [otherId, otherPlayer] : players_) {
            if (otherId == playerId || !otherPlayer.active) continue;
            EntityData entity;
            entity.id     = otherPlayer.id;
            entity.type   = EntityType::PLAYER;
            entity.x      = otherPlayer.x;
            entity.y      = otherPlayer.y;
            entity.radius = otherPlayer.radius;
            data.updatedEntities.push_back(entity);
        }
    }

    data.delta.addedCount   = static_cast<uint16_t>(data.addedEntities.size());
    data.delta.removedCount = static_cast<uint16_t>(data.removedIds.size());
    data.delta.updatedCount = static_cast<uint16_t>(data.updatedEntities.size());

    size_t totalSize = sizeof(SnapshotDelta) +
                       (data.addedEntities.size() * sizeof(EntityData)) +
                       (data.removedIds.size() * sizeof(uint32_t)) +
                       (data.updatedEntities.size() * sizeof(EntityData));
    data.delta.header.length = static_cast<uint16_t>(totalSize);

    return data;
}

// ============================================================================
// Private helpers
// ============================================================================

void GameState::spawnInitialPellets() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (uint32_t i = 0; i < PELLET_COUNT; ++i) {
        spawnPelletInternal();
    }
    std::cout << "[GAME] Spawned " << pellets_.size() << " pellets" << std::endl;
}

void GameState::spawnPelletInternal() {
    PelletState pellet;
    pellet.id     = nextPelletId_++;
    pellet.x      = getRandomFloat(50.0f, worldWidth_ - 50.0f);
    pellet.y      = getRandomFloat(50.0f, worldHeight_ - 50.0f);
    pellet.radius = 5.0f;
    pellet.active = true;
    pellets_[pellet.id] = pellet;
}

float GameState::getRandomFloat(float min, float max) {
    std::uniform_real_distribution<float> dist(min, max);
    return dist(rng_);
}

} // namespace agar
