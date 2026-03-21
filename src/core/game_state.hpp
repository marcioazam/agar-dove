/**
 * @file game_state.hpp
 * @brief Server-side game state manager — players, pellets, tick logic.
 *
 * Extracted from the monolithic server/main.cpp to improve modularity.
 * Manages the authoritative game simulation: player movement, pellet
 * spawning/consumption, collision detection, and snapshot building.
 *
 * This is the ACTIVE game logic used by the running server. The modular
 * WorldManager in src/core/world/ is architecturally superior but not yet
 * integrated (see ADR-005). This class preserves exact behavior parity.
 *
 * Thread-safety: All public methods are mutex-protected.
 *
 * @see docs/adr/adr-005-entity-system-unification.md — migration plan
 * @see src/core/world/world_manager.hpp — target modular replacement
 */

#pragma once

#include "network/protocol/protocol.hpp"  // SnapshotDelta, EntityData, EntityType, etc.
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <random>
#include <cmath>
#include <iostream>

namespace agar {

// ============================================================================
// Entity state structs (inline, pending migration to Entity hierarchy)
// ============================================================================

/**
 * @brief Server-side player state (authoritative).
 * @note Will be replaced by core/entities/Player when WorldManager is integrated.
 */
struct PlayerState {
    uint32_t id;
    std::string name;
    float x, y;
    float targetX, targetY;  // Normalized direction from client input
    float radius;
    float mass;
    bool active;

    PlayerState() : id(0), x(0), y(0), targetX(0), targetY(0),
                   radius(20.0f), mass(100.0f), active(false) {}
};

/**
 * @brief Server-side pellet state.
 * @note Will be replaced by core/entities/Pellet when WorldManager is integrated.
 */
struct PelletState {
    uint32_t id;
    float x, y;
    float radius;
    bool active;

    PelletState() : id(0), x(0), y(0), radius(5.0f), active(true) {}
};

// ============================================================================
// GameState
// ============================================================================

/**
 * @brief Snapshot data built for a specific player each tick.
 */
struct SnapshotData {
    SnapshotDelta delta;
    std::vector<EntityData> addedEntities;
    std::vector<uint32_t> removedIds;
    std::vector<EntityData> updatedEntities;
};

/**
 * @brief Authoritative game state manager.
 *
 * Owns all player and pellet state. Each tick: moves players based on
 * input direction, checks pellet collisions, respawns eaten pellets,
 * and builds per-player snapshot deltas for network transmission.
 */
class GameState {
public:
    static constexpr uint32_t PELLET_COUNT    = 500;
    static constexpr uint32_t PELLET_ID_START = 100000;

    /**
     * @brief Construct game state with world dimensions.
     * @param worldWidth  World width in game units.
     * @param worldHeight World height in game units.
     */
    GameState(uint16_t worldWidth, uint16_t worldHeight);

    // -- Player lifecycle ----------------------------------------------------

    /** @brief Add a new player at a random position. */
    void addPlayer(uint32_t playerId, const std::string& name);

    /** @brief Remove player from the game. */
    void removePlayer(uint32_t playerId);

    /** @brief Update player's desired movement direction. */
    void updatePlayerInput(uint32_t playerId, float dirX, float dirY);

    /** @brief Get IDs of all active players. */
    std::vector<uint32_t> getActivePlayerIds();

    // -- Tick ----------------------------------------------------------------

    /**
     * @brief Advance game state by one tick.
     * @param deltaTime Seconds since last tick.
     *
     * Moves players, checks collisions, respawns pellets.
     */
    void tick(float deltaTime);

    // -- Snapshot building ---------------------------------------------------

    /**
     * @brief Build snapshot delta for a specific player.
     *
     * First snapshot includes all entities as "added".
     * Subsequent snapshots include only changes (removed/updated).
     */
    SnapshotData buildSnapshotForPlayer(uint32_t playerId);

    // -- Accessors -----------------------------------------------------------

    uint64_t getServerTick() const { return serverTick_; }

private:
    void spawnInitialPellets();
    void spawnPelletInternal();
    float getRandomFloat(float min, float max);

    uint16_t worldWidth_;
    uint16_t worldHeight_;
    uint64_t serverTick_;
    uint32_t nextPelletId_;

    std::unordered_map<uint32_t, PlayerState> players_;
    std::unordered_map<uint32_t, PelletState> pellets_;
    std::unordered_map<uint32_t, uint64_t> playerLastTick_;
    std::vector<uint32_t> eatenPelletIds_;

    std::mutex mutex_;
    std::mt19937 rng_;
};

} // namespace agar
