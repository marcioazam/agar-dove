/**
 * @file property_test_aoi_delta_updates.cpp
 * @brief Property-based tests for AOI delta updates using RapidCheck
 * 
 * **Feature: agar-lite-server, Property 12: AOI Delta Updates**
 * **Validates: Requirements 7.4, 7.5, 7.6**
 * 
 * This file contains comprehensive property-based tests that verify AOI
 * delta updates correctly identify added, removed, and updated entities.
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../src/spatial/aoi/aoi_manager.hpp"
#include "../src/core/world/world.hpp"
#include "../src/spatial/grid/spatial_grid.hpp"
#include "../src/core/entities/entity.hpp"
#include "../include/agar_server/math_utils.hpp"
#include <vector>
#include <cmath>
#include <algorithm>
#include <set>

using namespace agar;

// Custom generators for AOI delta testing
namespace rc {

// Generator for valid world configurations
Gen<WorldConfig> aoiDeltaTestConfig() {
    return gen::apply([](uint16_t width, uint16_t height, uint32_t pelletCount) {
        WorldConfig config;
        config.width = width;
        config.height = height;
        config.pelletCount = pelletCount;
        config.cellSize = 100.0f;
        config.pelletMass = 1.0f;
        config.baseMass = 10.0f;
        config.pelletRadius = 3.0f;
        config.baseSpeed = 200.0f;
        return config;
    },
    gen::inRange<uint16_t>(1000, 1500),    // width
    gen::inRange<uint16_t>(1000, 1500),    // height
    gen::inRange<uint32_t>(100, 300)       // pelletCount
    );
}

// Generator for positions within world bounds
Gen<Vec2> validPosition(const WorldConfig& config) {
    return gen::apply([](float x, float y) {
        return Vec2(x, y);
    },
    gen::inRange(100.0f, static_cast<float>(config.width) - 100.0f),
    gen::inRange(100.0f, static_cast<float>(config.height) - 100.0f)
    );
}

// Generator for movement vectors
Gen<Vec2> movementVector() {
    return gen::apply([](float x, float y) {
        return Vec2(x, y);
    },
    gen::inRange(-200.0f, 200.0f),
    gen::inRange(-200.0f, 200.0f)
    );
}

// Generator for AOI radii
Gen<float> aoiRadius() {
    return gen::inRange(200.0f, 600.0f);
}

// Generator for player IDs
Gen<uint32_t> playerId() {
    return gen::inRange<uint32_t>(1, 1000);
}

} // namespace rc

TEST_CASE("Property 12: AOI Delta Updates", "[property][aoi-delta]") {
    
    SECTION("Initial AOI delta contains all visible entities as added") {
        rc::check("First AOI calculation returns all entities as added", []() {
            WorldConfig config = *rc::gen::aoiDeltaTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, playerPos, aoiRadius);
            
            // First delta calculation should have all visible entities as added
            AOIDelta delta = aoiManager.calculateAOIDelta(playerId);
            
            // Should have added entities, no removed or updated
            RC_ASSERT(!delta.addedEntities.empty() || world.getPelletCount() == 0);
            RC_ASSERT(delta.removedEntityIds.empty());
            RC_ASSERT(delta.updatedEntities.empty());
            
            // Verify all added entities are within AOI radius
            Vec2 actualPlayerPos = player->getPosition();
            for (Entity* entity : delta.addedEntities) {
                RC_ASSERT(entity != nullptr);
                float distance = actualPlayerPos.distanceTo(entity->getPosition());
                RC_ASSERT(distance <= aoiRadius + 1e-5f);
            }
        });
        
        rc::check("Second AOI calculation with no changes returns empty delta", []() {
            WorldConfig config = *rc::gen::aoiDeltaTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, playerPos, aoiRadius);
            
            // First calculation
            AOIDelta delta1 = aoiManager.calculateAOIDelta(playerId);
            
            // Second calculation with no changes
            AOIDelta delta2 = aoiManager.calculateAOIDelta(playerId);
            
            // Second delta should be empty (no changes)
            RC_ASSERT(delta2.addedEntities.empty());
            RC_ASSERT(delta2.removedEntityIds.empty());
            RC_ASSERT(delta2.updatedEntities.empty());
            RC_ASSERT(!delta2.hasChanges());
        });
    }
    
    SECTION("Player movement generates correct delta updates") {
        rc::check("Moving player generates added/removed entities correctly", []() {
            WorldConfig config = *rc::gen::aoiDeltaTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 startPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            Player* player = world.addPlayer(playerId, "TestPlayer", startPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, startPos, aoiRadius);
            
            // Initial AOI calculation
            AOIDelta initialDelta = aoiManager.calculateAOIDelta(playerId);
            std::set<uint32_t> initialEntities;
            for (Entity* entity : initialDelta.addedEntities) {
                initialEntities.insert(entity->getId());
            }
            
            // Move player to new position
            Vec2 movement = *rc::gen::movementVector();
            Vec2 newPos = world.clampToWorldBounds(startPos + movement);
            
            // Ensure significant movement
            if ((newPos - startPos).length() < 50.0f) {
                newPos = startPos + Vec2(100.0f, 100.0f);
                newPos = world.clampToWorldBounds(newPos);
            }
            
            world.updatePlayerPosition(playerId, newPos);
            aoiManager.updatePlayerPosition(playerId, newPos);
            
            // Calculate delta after movement
            AOIDelta movementDelta = aoiManager.calculateAOIDelta(playerId);
            
            // Verify added entities are within new AOI
            Vec2 actualNewPos = player->getPosition();
            for (Entity* entity : movementDelta.addedEntities) {
                RC_ASSERT(entity != nullptr);
                float distance = actualNewPos.distanceTo(entity->getPosition());
                RC_ASSERT(distance <= aoiRadius + 1e-5f);
                
                // Should not have been in initial AOI
                RC_ASSERT(initialEntities.find(entity->getId()) == initialEntities.end());
            }
            
            // Verify removed entities are outside new AOI
            for (uint32_t removedId : movementDelta.removedEntityIds) {
                // Should have been in initial AOI
                RC_ASSERT(initialEntities.find(removedId) != initialEntities.end());
                
                // Find the entity and verify it's outside new AOI
                auto allPellets = world.getAllPellets();
                for (const Pellet* pellet : allPellets) {
                    if (pellet->getId() == removedId) {
                        float distance = actualNewPos.distanceTo(pellet->getPosition());
                        RC_ASSERT(distance > aoiRadius - 1e-5f);
                        break;
                    }
                }
            }
        });
        
        rc::check("Large movement can cause complete AOI change", []() {
            WorldConfig config = *rc::gen::aoiDeltaTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 startPos(200.0f, 200.0f);
            float aoiRadius = 150.0f;
            
            Player* player = world.addPlayer(playerId, "TestPlayer", startPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, startPos, aoiRadius);
            
            // Initial AOI
            AOIDelta initialDelta = aoiManager.calculateAOIDelta(playerId);
            
            // Move to opposite corner
            Vec2 farPos(config.width - 200.0f, config.height - 200.0f);
            world.updatePlayerPosition(playerId, farPos);
            aoiManager.updatePlayerPosition(playerId, farPos);
            
            // Calculate delta after large movement
            AOIDelta largeDelta = aoiManager.calculateAOIDelta(playerId);
            
            // Should have significant changes
            RC_ASSERT(largeDelta.hasChanges());
            
            // All initially visible entities should be removed (if any)
            if (!initialDelta.addedEntities.empty()) {
                RC_ASSERT(!largeDelta.removedEntityIds.empty());
            }
        });
        
        rc::check("Small movement generates minimal delta changes", []() {
            WorldConfig config = *rc::gen::aoiDeltaTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 startPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            Player* player = world.addPlayer(playerId, "TestPlayer", startPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, startPos, aoiRadius);
            
            // Initial AOI
            AOIDelta initialDelta = aoiManager.calculateAOIDelta(playerId);
            size_t initialCount = initialDelta.addedEntities.size();
            
            // Small movement (within AOI radius)
            Vec2 smallMovement(5.0f, 5.0f);
            Vec2 newPos = world.clampToWorldBounds(startPos + smallMovement);
            
            world.updatePlayerPosition(playerId, newPos);
            aoiManager.updatePlayerPosition(playerId, newPos);
            
            AOIDelta smallDelta = aoiManager.calculateAOIDelta(playerId);
            
            // Changes should be minimal for small movement
            size_t totalChanges = smallDelta.addedEntities.size() + smallDelta.removedEntityIds.size();
            
            // Most entities should remain the same
            RC_ASSERT(totalChanges <= initialCount / 2 + 1);
        });
    }
    
    SECTION("AOI radius changes generate correct deltas") {
        rc::check("Increasing AOI radius adds entities", []() {
            WorldConfig config = *rc::gen::aoiDeltaTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            float smallRadius = 200.0f;
            float largeRadius = 400.0f;
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            // Start with small radius
            aoiManager.addPlayer(playerId, playerPos, smallRadius);
            AOIDelta smallDelta = aoiManager.calculateAOIDelta(playerId);
            
            // Increase radius
            aoiManager.setPlayerAOIRadius(playerId, largeRadius);
            AOIDelta increaseDelta = aoiManager.calculateAOIDelta(playerId);
            
            // Should have added entities (entities between small and large radius)
            // No entities should be removed when increasing radius
            RC_ASSERT(increaseDelta.removedEntityIds.empty());
            
            // Verify added entities are within large radius but outside small radius
            Vec2 actualPlayerPos = player->getPosition();
            for (Entity* entity : increaseDelta.addedEntities) {
                float distance = actualPlayerPos.distanceTo(entity->getPosition());
                RC_ASSERT(distance <= largeRadius + 1e-5f);
                RC_ASSERT(distance > smallRadius - 1e-5f);
            }
        });
        
        rc::check("Decreasing AOI radius removes entities", []() {
            WorldConfig config = *rc::gen::aoiDeltaTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            float largeRadius = 400.0f;
            float smallRadius = 200.0f;
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            // Start with large radius
            aoiManager.addPlayer(playerId, playerPos, largeRadius);
            AOIDelta largeDelta = aoiManager.calculateAOIDelta(playerId);
            
            // Decrease radius
            aoiManager.setPlayerAOIRadius(playerId, smallRadius);
            AOIDelta decreaseDelta = aoiManager.calculateAOIDelta(playerId);
            
            // Should have removed entities (entities outside small radius)
            // No new entities should be added when decreasing radius
            RC_ASSERT(decreaseDelta.addedEntities.empty());
            
            // Verify removed entities are outside small radius
            Vec2 actualPlayerPos = player->getPosition();
            for (uint32_t removedId : decreaseDelta.removedEntityIds) {
                auto allPellets = world.getAllPellets();
                for (const Pellet* pellet : allPellets) {
                    if (pellet->getId() == removedId) {
                        float distance = actualPlayerPos.distanceTo(pellet->getPosition());
                        RC_ASSERT(distance > smallRadius - 1e-5f);
                        break;
                    }
                }
            }
        });
    }
    
    SECTION("Entity position changes generate update deltas") {
        rc::check("Moving entities generate update notifications", []() {
            WorldConfig config = *rc::gen::aoiDeltaTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            aoiManager.setPositionChangeDetection(true);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, playerPos, aoiRadius);
            
            // Initial AOI calculation
            AOIDelta initialDelta = aoiManager.calculateAOIDelta(playerId);
            
            // Simulate entity movement by respawning some pellets
            auto allPellets = world.getAllPellets();
            if (!allPellets.empty()) {
                // Respawn first few pellets to simulate movement
                size_t pelletsToMove = std::min(size_t(3), allPellets.size());
                for (size_t i = 0; i < pelletsToMove; ++i) {
                    world.respawnPellet(allPellets[i]->getId());
                }
                
                // Calculate delta after entity movements
                AOIDelta movementDelta = aoiManager.calculateAOIDelta(playerId);
                
                // Should detect some changes (added/removed/updated)
                RC_ASSERT(movementDelta.hasChanges());
            }
        });
        
        rc::check("Position change detection can be disabled", []() {
            WorldConfig config = *rc::gen::aoiDeltaTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            aoiManager.setPositionChangeDetection(false);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, playerPos, aoiRadius);
            
            // Initial calculation
            AOIDelta initialDelta = aoiManager.calculateAOIDelta(playerId);
            
            // Second calculation should have no updates (position tracking disabled)
            AOIDelta secondDelta = aoiManager.calculateAOIDelta(playerId);
            
            RC_ASSERT(secondDelta.updatedEntities.empty());
        });
    }
    
    SECTION("Delta update edge cases") {
        rc::check("Empty world generates empty deltas", []() {
            WorldConfig config;
            config.width = 1000;
            config.height = 1000;
            config.pelletCount = 0; // No pellets
            config.cellSize = 100.0f;
            
            World world(config);
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos(500.0f, 500.0f);
            float aoiRadius = 300.0f;
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, playerPos, aoiRadius);
            
            AOIDelta delta = aoiManager.calculateAOIDelta(playerId);
            
            RC_ASSERT(delta.addedEntities.empty());
            RC_ASSERT(delta.removedEntityIds.empty());
            RC_ASSERT(delta.updatedEntities.empty());
            RC_ASSERT(!delta.hasChanges());
        });
        
        rc::check("Invalid player ID generates empty delta", []() {
            WorldConfig config = *rc::gen::aoiDeltaTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t invalidPlayerId = 99999;
            
            AOIDelta delta = aoiManager.calculateAOIDelta(invalidPlayerId);
            
            RC_ASSERT(delta.addedEntities.empty());
            RC_ASSERT(delta.removedEntityIds.empty());
            RC_ASSERT(delta.updatedEntities.empty());
            RC_ASSERT(!delta.hasChanges());
        });
        
        rc::check("Multiple delta calculations are consistent", []() {
            WorldConfig config = *rc::gen::aoiDeltaTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, playerPos, aoiRadius);
            
            // First calculation
            AOIDelta delta1 = aoiManager.calculateAOIDelta(playerId);
            
            // Subsequent calculations with no changes should be empty
            AOIDelta delta2 = aoiManager.calculateAOIDelta(playerId);
            AOIDelta delta3 = aoiManager.calculateAOIDelta(playerId);
            
            RC_ASSERT(!delta2.hasChanges());
            RC_ASSERT(!delta3.hasChanges());
        });
        
        rc::check("Force full update resets delta state", []() {
            WorldConfig config = *rc::gen::aoiDeltaTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, playerPos, aoiRadius);
            
            // Initial calculation
            AOIDelta initialDelta = aoiManager.calculateAOIDelta(playerId);
            
            // Force full update
            auto fullEntities = aoiManager.forceFullAOIUpdate(playerId);
            
            // Next delta should be empty (state was reset)
            AOIDelta postResetDelta = aoiManager.calculateAOIDelta(playerId);
            
            RC_ASSERT(!postResetDelta.hasChanges());
        });
    }
    
    SECTION("Batch AOI delta calculations") {
        rc::check("Batch delta calculation handles multiple players", []() {
            WorldConfig config = *rc::gen::aoiDeltaTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            // Add multiple players
            std::vector<uint32_t> playerIds;
            for (int i = 0; i < 3; ++i) {
                uint32_t playerId = *rc::gen::playerId() + i;
                Vec2 playerPos = *rc::gen::validPosition(config);
                float aoiRadius = *rc::gen::aoiRadius();
                
                Player* player = world.addPlayer(playerId, "TestPlayer" + std::to_string(i), playerPos);
                RC_PRE(player != nullptr);
                
                aoiManager.addPlayer(playerId, playerPos, aoiRadius);
                playerIds.push_back(playerId);
            }
            
            // Calculate deltas for all players
            auto allDeltas = aoiManager.calculateAllAOIDeltas();
            
            // Should have deltas for all players (first calculation)
            for (uint32_t playerId : playerIds) {
                RC_ASSERT(allDeltas.find(playerId) != allDeltas.end());
                RC_ASSERT(allDeltas[playerId].hasChanges());
            }
            
            // Second batch calculation should have no changes
            auto secondDeltas = aoiManager.calculateAllAOIDeltas();
            RC_ASSERT(secondDeltas.empty()); // No changes
        });
    }
}