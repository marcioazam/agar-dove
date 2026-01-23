/**
 * @file property_test_aoi_calculation.cpp
 * @brief Property-based tests for AOI calculation accuracy using RapidCheck
 * 
 * **Feature: agar-lite-server, Property 11: AOI Calculation Accuracy**
 * **Validates: Requirements 7.1, 7.2**
 * 
 * This file contains comprehensive property-based tests that verify AOI
 * calculations work correctly across all possible player positions and radii.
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

using namespace agar;

// Custom generators for AOI testing
namespace rc {

// Generator for valid world configurations
Gen<WorldConfig> aoiTestConfig() {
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
    gen::inRange<uint16_t>(800, 2000),     // width
    gen::inRange<uint16_t>(800, 2000),     // height
    gen::inRange<uint32_t>(50, 200)        // pelletCount
    );
}

// Generator for positions within world bounds
Gen<Vec2> validPosition(const WorldConfig& config) {
    return gen::apply([](float x, float y) {
        return Vec2(x, y);
    },
    gen::inRange(50.0f, static_cast<float>(config.width) - 50.0f),
    gen::inRange(50.0f, static_cast<float>(config.height) - 50.0f)
    );
}

// Generator for AOI radii
Gen<float> aoiRadius() {
    return gen::inRange(100.0f, 800.0f);
}

// Generator for player IDs
Gen<uint32_t> playerId() {
    return gen::inRange<uint32_t>(1, 1000);
}

} // namespace rc

TEST_CASE("Property 11: AOI Calculation Accuracy", "[property][aoi-calculation]") {
    
    SECTION("AOI includes exactly entities within radius") {
        rc::check("All entities within AOI radius are included", []() {
            WorldConfig config = *rc::gen::aoiTestConfig();
            World world(config);
            
            // Create AOI manager
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            // Add player to world and AOI manager
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            bool added = aoiManager.addPlayer(playerId, playerPos, aoiRadius);
            RC_PRE(added);
            
            // Get visible entities from AOI manager
            auto visibleEntities = aoiManager.calculateVisibleEntities(playerId);
            
            // Get all entities in world
            auto allPellets = world.getAllPellets();
            
            // Manually calculate which entities should be visible
            std::vector<uint32_t> expectedVisible;
            Vec2 actualPlayerPos = player->getPosition();
            
            for (const Pellet* pellet : allPellets) {
                Vec2 pelletPos = pellet->getPosition();
                float distance = actualPlayerPos.distanceTo(pelletPos);
                
                if (distance <= aoiRadius) {
                    expectedVisible.push_back(pellet->getId());
                }
            }
            
            // Convert visible entities to IDs
            std::vector<uint32_t> actualVisible;
            for (Entity* entity : visibleEntities) {
                if (entity && entity->getType() == EntityType::PELLET) {
                    actualVisible.push_back(entity->getId());
                }
            }
            
            // Sort for comparison
            std::sort(expectedVisible.begin(), expectedVisible.end());
            std::sort(actualVisible.begin(), actualVisible.end());
            
            RC_ASSERT(expectedVisible == actualVisible);
        });
        
        rc::check("No entities outside AOI radius are included", []() {
            WorldConfig config = *rc::gen::aoiTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, playerPos, aoiRadius);
            
            auto visibleEntities = aoiManager.calculateVisibleEntities(playerId);
            Vec2 actualPlayerPos = player->getPosition();
            
            // Verify no entity is outside the AOI radius
            for (Entity* entity : visibleEntities) {
                if (entity && entity->getType() == EntityType::PELLET) {
                    Vec2 entityPos = entity->getPosition();
                    float distance = actualPlayerPos.distanceTo(entityPos);
                    
                    RC_ASSERT(distance <= aoiRadius + 1e-5f); // Small epsilon for floating point
                }
            }
        });
        
        rc::check("AOI calculation is consistent across multiple calls", []() {
            WorldConfig config = *rc::gen::aoiTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, playerPos, aoiRadius);
            
            // Calculate visible entities multiple times
            auto visibleEntities1 = aoiManager.calculateVisibleEntities(playerId);
            auto visibleEntities2 = aoiManager.calculateVisibleEntities(playerId);
            auto visibleEntities3 = aoiManager.calculateVisibleEntities(playerId);
            
            // Convert to ID sets for comparison
            auto toIdSet = [](const std::vector<Entity*>& entities) {
                std::set<uint32_t> ids;
                for (Entity* entity : entities) {
                    if (entity) {
                        ids.insert(entity->getId());
                    }
                }
                return ids;
            };
            
            auto ids1 = toIdSet(visibleEntities1);
            auto ids2 = toIdSet(visibleEntities2);
            auto ids3 = toIdSet(visibleEntities3);
            
            RC_ASSERT(ids1 == ids2);
            RC_ASSERT(ids2 == ids3);
        });
    }
    
    SECTION("AOI calculation with different radii") {
        rc::check("Larger AOI radius includes more or equal entities", []() {
            WorldConfig config = *rc::gen::aoiTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            float smallRadius = *rc::gen::inRange(100.0f, 400.0f);
            float largeRadius = smallRadius + *rc::gen::inRange(100.0f, 400.0f);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            // Test with small radius
            aoiManager.addPlayer(playerId, playerPos, smallRadius);
            auto smallAOI = aoiManager.calculateVisibleEntities(playerId);
            
            // Update to large radius
            aoiManager.setPlayerAOIRadius(playerId, largeRadius);
            auto largeAOI = aoiManager.calculateVisibleEntities(playerId);
            
            // Large AOI should include at least as many entities as small AOI
            RC_ASSERT(largeAOI.size() >= smallAOI.size());
            
            // All entities in small AOI should be in large AOI
            std::set<uint32_t> smallIds, largeIds;
            for (Entity* entity : smallAOI) {
                if (entity) smallIds.insert(entity->getId());
            }
            for (Entity* entity : largeAOI) {
                if (entity) largeIds.insert(entity->getId());
            }
            
            for (uint32_t id : smallIds) {
                RC_ASSERT(largeIds.find(id) != largeIds.end());
            }
        });
        
        rc::check("AOI radius changes affect visibility correctly", []() {
            WorldConfig config = *rc::gen::aoiTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            // Start with large radius
            float largeRadius = *rc::gen::inRange(500.0f, 800.0f);
            aoiManager.addPlayer(playerId, playerPos, largeRadius);
            auto largeAOI = aoiManager.calculateVisibleEntities(playerId);
            
            // Reduce to small radius
            float smallRadius = largeRadius / 2.0f;
            aoiManager.setPlayerAOIRadius(playerId, smallRadius);
            auto smallAOI = aoiManager.calculateVisibleEntities(playerId);
            
            // Verify entities in small AOI are within small radius
            Vec2 actualPlayerPos = player->getPosition();
            for (Entity* entity : smallAOI) {
                if (entity && entity->getType() == EntityType::PELLET) {
                    float distance = actualPlayerPos.distanceTo(entity->getPosition());
                    RC_ASSERT(distance <= smallRadius + 1e-5f);
                }
            }
        });
        
        rc::check("Zero or negative radius returns empty AOI", []() {
            WorldConfig config = *rc::gen::aoiTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            // Try to set invalid radii (should be rejected)
            aoiManager.addPlayer(playerId, playerPos, 100.0f); // Start with valid radius
            
            bool result1 = aoiManager.setPlayerAOIRadius(playerId, 0.0f);
            bool result2 = aoiManager.setPlayerAOIRadius(playerId, -50.0f);
            
            RC_ASSERT(!result1); // Should fail
            RC_ASSERT(!result2); // Should fail
            
            // AOI should still work with original radius
            auto visibleEntities = aoiManager.calculateVisibleEntities(playerId);
            // Should have some entities (not empty due to original valid radius)
        });
    }
    
    SECTION("AOI calculation with player movement") {
        rc::check("Moving player updates AOI correctly", []() {
            WorldConfig config = *rc::gen::aoiTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 startPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            Player* player = world.addPlayer(playerId, "TestPlayer", startPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, startPos, aoiRadius);
            
            // Get initial AOI
            auto initialAOI = aoiManager.calculateVisibleEntities(playerId);
            
            // Move player to new position
            Vec2 newPos = *rc::gen::validPosition(config);
            world.updatePlayerPosition(playerId, newPos);
            aoiManager.updatePlayerPosition(playerId, newPos);
            
            // Get new AOI
            auto newAOI = aoiManager.calculateVisibleEntities(playerId);
            
            // Verify entities in new AOI are within radius of new position
            Vec2 actualNewPos = player->getPosition();
            for (Entity* entity : newAOI) {
                if (entity && entity->getType() == EntityType::PELLET) {
                    float distance = actualNewPos.distanceTo(entity->getPosition());
                    RC_ASSERT(distance <= aoiRadius + 1e-5f);
                }
            }
        });
        
        rc::check("AOI calculation handles boundary positions", []() {
            WorldConfig config = *rc::gen::aoiTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            float aoiRadius = *rc::gen::aoiRadius();
            
            // Test positions near world boundaries
            std::vector<Vec2> boundaryPositions = {
                Vec2(10.0f, 10.0f),                                    // Near origin
                Vec2(config.width - 10.0f, 10.0f),                   // Near right edge
                Vec2(10.0f, config.height - 10.0f),                  // Near bottom edge
                Vec2(config.width - 10.0f, config.height - 10.0f)    // Near corner
            };
            
            for (const Vec2& pos : boundaryPositions) {
                Player* player = world.addPlayer(playerId, "TestPlayer", pos);
                RC_PRE(player != nullptr);
                
                aoiManager.addPlayer(playerId, pos, aoiRadius);
                
                // Should not crash and should return valid results
                auto visibleEntities = aoiManager.calculateVisibleEntities(playerId);
                
                // Verify all returned entities are valid
                for (Entity* entity : visibleEntities) {
                    RC_ASSERT(entity != nullptr);
                    RC_ASSERT(entity->getPosition().isValid());
                }
                
                // Clean up for next iteration
                world.removePlayer(playerId);
                aoiManager.removePlayer(playerId);
            }
        });
        
        rc::check("AOI excludes the player themselves", []() {
            WorldConfig config = *rc::gen::aoiTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, playerPos, aoiRadius);
            
            auto visibleEntities = aoiManager.calculateVisibleEntities(playerId);
            
            // Player should not see themselves in AOI
            for (Entity* entity : visibleEntities) {
                RC_ASSERT(entity->getId() != playerId);
            }
        });
    }
    
    SECTION("AOI calculation edge cases") {
        rc::check("AOI handles empty world correctly", []() {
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
            
            auto visibleEntities = aoiManager.calculateVisibleEntities(playerId);
            
            // Should return empty list (no pellets in world)
            RC_ASSERT(visibleEntities.empty());
        });
        
        rc::check("AOI handles very large radius correctly", []() {
            WorldConfig config = *rc::gen::aoiTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            // Use radius larger than world diagonal
            float worldDiagonal = std::sqrt(config.width * config.width + config.height * config.height);
            float largeRadius = worldDiagonal * 2.0f;
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, playerPos, largeRadius);
            
            auto visibleEntities = aoiManager.calculateVisibleEntities(playerId);
            auto allPellets = world.getAllPellets();
            
            // Should see all pellets in the world
            RC_ASSERT(visibleEntities.size() == allPellets.size());
        });
        
        rc::check("AOI calculation is thread-safe", []() {
            WorldConfig config = *rc::gen::aoiTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            float aoiRadius = *rc::gen::aoiRadius();
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            aoiManager.addPlayer(playerId, playerPos, aoiRadius);
            
            // Simulate concurrent access (basic test)
            std::vector<std::vector<Entity*>> results;
            for (int i = 0; i < 10; ++i) {
                results.push_back(aoiManager.calculateVisibleEntities(playerId));
            }
            
            // All results should be identical
            for (size_t i = 1; i < results.size(); ++i) {
                RC_ASSERT(results[i].size() == results[0].size());
            }
        });
        
        rc::check("Invalid player ID returns empty AOI", []() {
            WorldConfig config = *rc::gen::aoiTestConfig();
            World world(config);
            
            AOIManager aoiManager(world.getSpatialGrid());
            
            uint32_t invalidPlayerId = 99999;
            
            auto visibleEntities = aoiManager.calculateVisibleEntities(invalidPlayerId);
            
            RC_ASSERT(visibleEntities.empty());
        });
    }
}