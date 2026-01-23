/**
 * @file property_test_world_boundaries.cpp
 * @brief Property-based tests for world boundary enforcement using RapidCheck
 * 
 * **Feature: agar-lite-server, Property 1: World Boundary Enforcement**
 * **Validates: Requirements 1.3**
 * 
 * This file contains comprehensive property-based tests that verify world
 * boundary enforcement works correctly for all entities and movement operations.
 * Tests ensure entities cannot move outside the defined world boundaries.
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../src/core/world/world.hpp"
#include <vector>
#include <algorithm>
#include <cmath>

using namespace agar;

// Custom generators for world boundary testing
namespace rc {

// Generator for valid world configurations
Gen<WorldConfig> validWorldConfig() {
    return gen::apply([](uint16_t width, uint16_t height, uint32_t pelletCount, float cellSize) {
        WorldConfig config;
        config.width = width;
        config.height = height;
        config.pelletCount = pelletCount;
        config.cellSize = cellSize;
        return config;
    },
    gen::inRange<uint16_t>(100, 5000),    // width
    gen::inRange<uint16_t>(100, 5000),    // height
    gen::inRange<uint32_t>(100, 1000),    // pelletCount
    gen::inRange<float>(10.0f, 200.0f)    // cellSize
    );
}

// Generator for positions that might be outside world bounds
Gen<Vec2> anyPosition() {
    return gen::apply([](float x, float y) {
        return Vec2(x, y);
    },
    gen::inRange(-1000.0f, 6000.0f),  // x (can be outside typical world bounds)
    gen::inRange(-1000.0f, 6000.0f)   // y (can be outside typical world bounds)
    );
}

// Generator for positions inside world bounds
Gen<Vec2> insidePosition(const WorldConfig& config) {
    return gen::apply([](float x, float y) {
        return Vec2(x, y);
    },
    gen::inRange(0.0f, static_cast<float>(config.width)),
    gen::inRange(0.0f, static_cast<float>(config.height))
    );
}

// Generator for positions outside world bounds
Gen<Vec2> outsidePosition(const WorldConfig& config) {
    return gen::oneOf(
        // Left of world
        gen::apply([config](float x, float y) {
            return Vec2(x, y);
        },
        gen::inRange(-1000.0f, -1.0f),
        gen::inRange(0.0f, static_cast<float>(config.height))
        ),
        // Right of world
        gen::apply([config](float x, float y) {
            return Vec2(x, y);
        },
        gen::inRange(static_cast<float>(config.width) + 1.0f, 6000.0f),
        gen::inRange(0.0f, static_cast<float>(config.height))
        ),
        // Above world
        gen::apply([config](float x, float y) {
            return Vec2(x, y);
        },
        gen::inRange(0.0f, static_cast<float>(config.width)),
        gen::inRange(-1000.0f, -1.0f)
        ),
        // Below world
        gen::apply([config](float x, float y) {
            return Vec2(x, y);
        },
        gen::inRange(0.0f, static_cast<float>(config.width)),
        gen::inRange(static_cast<float>(config.height) + 1.0f, 6000.0f)
        )
    );
}

// Generator for movement vectors
Gen<Vec2> movementVector() {
    return gen::apply([](float dx, float dy) {
        return Vec2(dx, dy);
    },
    gen::inRange(-500.0f, 500.0f),  // dx
    gen::inRange(-500.0f, 500.0f)   // dy
    );
}

// Generator for player IDs
Gen<uint32_t> playerId() {
    return gen::inRange<uint32_t>(1, 1000);
}

} // namespace rc

TEST_CASE("Property 1: World Boundary Enforcement", "[property][world-boundaries]") {
    
    SECTION("Player positions are always within world bounds") {
        rc::check("Players cannot be positioned outside world boundaries", []() {
            WorldConfig config = *rc::gen::validWorldConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 attemptedPosition = *rc::gen::anyPosition();
            
            // Add player with attempted position
            Player* player = world.addPlayer(playerId, "TestPlayer", attemptedPosition);
            
            RC_ASSERT(player != nullptr);
            
            // Verify player position is within bounds
            Vec2 actualPosition = player->getPosition();
            RC_ASSERT(actualPosition.x >= 0.0f);
            RC_ASSERT(actualPosition.x <= static_cast<float>(config.width));
            RC_ASSERT(actualPosition.y >= 0.0f);
            RC_ASSERT(actualPosition.y <= static_cast<float>(config.height));
            
            // Verify world validation passes
            RC_ASSERT(world.validateWorldState());
        });
        
        rc::check("Player position updates are clamped to world bounds", []() {
            WorldConfig config = *rc::gen::validWorldConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            
            // Add player at valid position
            Vec2 validStart = *rc::gen::insidePosition(config);
            Player* player = world.addPlayer(playerId, "TestPlayer", validStart);
            RC_ASSERT(player != nullptr);
            
            // Try to move player outside bounds
            Vec2 outsidePosition = *rc::gen::outsidePosition(config);
            bool updated = world.updatePlayerPosition(playerId, outsidePosition);
            
            RC_ASSERT(updated);
            
            // Verify position is clamped to bounds
            Vec2 actualPosition = player->getPosition();
            RC_ASSERT(actualPosition.x >= 0.0f);
            RC_ASSERT(actualPosition.x <= static_cast<float>(config.width));
            RC_ASSERT(actualPosition.y >= 0.0f);
            RC_ASSERT(actualPosition.y <= static_cast<float>(config.height));
            
            // Verify world state remains valid
            RC_ASSERT(world.validateWorldState());
        });
    }
    
    SECTION("Pellet positions are always within world bounds") {
        rc::check("All pellets spawn within world boundaries", []() {
            WorldConfig config = *rc::gen::validWorldConfig();
            config.pelletCount = *rc::gen::inRange<uint32_t>(50, 200); // Reasonable count for testing
            
            World world(config);
            
            // Get all pellets
            auto pellets = world.getAllPellets();
            RC_ASSERT(pellets.size() == config.pelletCount);
            
            // Verify each pellet is within bounds
            for (const Pellet* pellet : pellets) {
                Vec2 position = pellet->getPosition();
                
                RC_ASSERT(position.x >= 0.0f);
                RC_ASSERT(position.x <= static_cast<float>(config.width));
                RC_ASSERT(position.y >= 0.0f);
                RC_ASSERT(position.y <= static_cast<float>(config.height));
            }
            
            // Verify world state is valid
            RC_ASSERT(world.validateWorldState());
        });
        
        rc::check("Pellet respawning maintains boundary constraints", []() {
            WorldConfig config = *rc::gen::validWorldConfig();
            config.pelletCount = *rc::gen::inRange<uint32_t>(10, 50);
            
            World world(config);
            
            auto pellets = world.getAllPellets();
            RC_PRE(!pellets.empty());
            
            // Respawn random pellets multiple times
            uint32_t respawnCount = *rc::gen::inRange<uint32_t>(5, 20);
            
            for (uint32_t i = 0; i < respawnCount; ++i) {
                // Choose random pellet
                uint32_t pelletIndex = *rc::gen::inRange<uint32_t>(0, static_cast<uint32_t>(pellets.size()) - 1);
                uint32_t pelletId = pellets[pelletIndex]->getId();
                
                // Respawn pellet
                bool respawned = world.respawnPellet(pelletId);
                RC_ASSERT(respawned);
                
                // Verify new position is within bounds
                const Pellet* pellet = world.getPellet(pelletId);
                RC_ASSERT(pellet != nullptr);
                
                Vec2 position = pellet->getPosition();
                RC_ASSERT(position.x >= 0.0f);
                RC_ASSERT(position.x <= static_cast<float>(config.width));
                RC_ASSERT(position.y >= 0.0f);
                RC_ASSERT(position.y <= static_cast<float>(config.height));
            }
            
            // Verify world state remains valid
            RC_ASSERT(world.validateWorldState());
        });
    }
    
    SECTION("Movement operations respect world boundaries") {
        rc::check("Player movement is constrained by world bounds", []() {
            WorldConfig config = *rc::gen::validWorldConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            
            // Start player at valid position
            Vec2 startPos = *rc::gen::insidePosition(config);
            Player* player = world.addPlayer(playerId, "TestPlayer", startPos);
            RC_ASSERT(player != nullptr);
            
            // Apply multiple movement operations
            uint32_t moveCount = *rc::gen::inRange<uint32_t>(5, 20);
            
            for (uint32_t i = 0; i < moveCount; ++i) {
                Vec2 currentPos = player->getPosition();
                Vec2 movement = *rc::gen::movementVector();
                Vec2 newPos = currentPos + movement;
                
                // Update position
                bool updated = world.updatePlayerPosition(playerId, newPos);
                RC_ASSERT(updated);
                
                // Verify position is within bounds
                Vec2 actualPos = player->getPosition();
                RC_ASSERT(actualPos.x >= 0.0f);
                RC_ASSERT(actualPos.x <= static_cast<float>(config.width));
                RC_ASSERT(actualPos.y >= 0.0f);
                RC_ASSERT(actualPos.y <= static_cast<float>(config.height));
            }
            
            // Verify world state is valid
            RC_ASSERT(world.validateWorldState());
        });
        
        rc::check("Boundary clamping preserves closest valid position", []() {
            WorldConfig config = *rc::gen::validWorldConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            
            // Start at center of world
            Vec2 centerPos(static_cast<float>(config.width) / 2.0f, 
                          static_cast<float>(config.height) / 2.0f);
            Player* player = world.addPlayer(playerId, "TestPlayer", centerPos);
            RC_ASSERT(player != nullptr);
            
            // Try to move to position outside bounds
            Vec2 outsidePos = *rc::gen::outsidePosition(config);
            world.updatePlayerPosition(playerId, outsidePos);
            
            Vec2 clampedPos = player->getPosition();
            
            // Verify clamped position is the closest valid position
            if (outsidePos.x < 0.0f) {
                RC_ASSERT(clampedPos.x == 0.0f);
            } else if (outsidePos.x > static_cast<float>(config.width)) {
                RC_ASSERT(clampedPos.x == static_cast<float>(config.width));
            }
            
            if (outsidePos.y < 0.0f) {
                RC_ASSERT(clampedPos.y == 0.0f);
            } else if (outsidePos.y > static_cast<float>(config.height)) {
                RC_ASSERT(clampedPos.y == static_cast<float>(config.height));
            }
        });
    }
    
    SECTION("Boundary enforcement works with different world sizes") {
        rc::check("Small worlds enforce boundaries correctly", []() {
            WorldConfig config;
            config.width = *rc::gen::inRange<uint16_t>(100, 500);
            config.height = *rc::gen::inRange<uint16_t>(100, 500);
            config.pelletCount = 50;
            config.cellSize = 50.0f;
            
            World world(config);
            
            // Add multiple players
            std::vector<uint32_t> playerIds;
            uint32_t playerCount = *rc::gen::inRange<uint32_t>(3, 10);
            
            for (uint32_t i = 0; i < playerCount; ++i) {
                uint32_t playerId = i + 1;
                Player* player = world.addPlayer(playerId, "Player" + std::to_string(i));
                RC_ASSERT(player != nullptr);
                playerIds.push_back(playerId);
            }
            
            // Move all players to extreme positions
            for (uint32_t playerId : playerIds) {
                Vec2 extremePos = *rc::gen::anyPosition();
                world.updatePlayerPosition(playerId, extremePos);
                
                Player* player = world.getPlayer(playerId);
                RC_ASSERT(player != nullptr);
                
                Vec2 actualPos = player->getPosition();
                RC_ASSERT(actualPos.x >= 0.0f);
                RC_ASSERT(actualPos.x <= static_cast<float>(config.width));
                RC_ASSERT(actualPos.y >= 0.0f);
                RC_ASSERT(actualPos.y <= static_cast<float>(config.height));
            }
            
            RC_ASSERT(world.validateWorldState());
        });
        
        rc::check("Large worlds enforce boundaries correctly", []() {
            WorldConfig config;
            config.width = *rc::gen::inRange<uint16_t>(2000, 5000);
            config.height = *rc::gen::inRange<uint16_t>(2000, 5000);
            config.pelletCount = 100;
            config.cellSize = 200.0f;
            
            World world(config);
            
            // Test boundary enforcement at large scale
            uint32_t playerId = *rc::gen::playerId();
            Player* player = world.addPlayer(playerId, "TestPlayer");
            RC_ASSERT(player != nullptr);
            
            // Try positions far outside the large world
            std::vector<Vec2> extremePositions = {
                Vec2(-10000.0f, static_cast<float>(config.height) / 2.0f),
                Vec2(static_cast<float>(config.width) + 10000.0f, static_cast<float>(config.height) / 2.0f),
                Vec2(static_cast<float>(config.width) / 2.0f, -10000.0f),
                Vec2(static_cast<float>(config.width) / 2.0f, static_cast<float>(config.height) + 10000.0f)
            };
            
            for (const Vec2& extremePos : extremePositions) {
                world.updatePlayerPosition(playerId, extremePos);
                
                Vec2 actualPos = player->getPosition();
                RC_ASSERT(actualPos.x >= 0.0f);
                RC_ASSERT(actualPos.x <= static_cast<float>(config.width));
                RC_ASSERT(actualPos.y >= 0.0f);
                RC_ASSERT(actualPos.y <= static_cast<float>(config.height));
            }
            
            RC_ASSERT(world.validateWorldState());
        });
    }
    
    SECTION("Boundary validation utilities work correctly") {
        rc::check("isValidPosition correctly identifies valid positions", []() {
            WorldConfig config = *rc::gen::validWorldConfig();
            World world(config);
            
            // Test positions inside bounds
            Vec2 insidePos = *rc::gen::insidePosition(config);
            RC_ASSERT(world.isValidPosition(insidePos));
            
            // Test positions outside bounds
            Vec2 outsidePos = *rc::gen::outsidePosition(config);
            RC_ASSERT(!world.isValidPosition(outsidePos));
            
            // Test boundary positions
            RC_ASSERT(world.isValidPosition(Vec2(0.0f, 0.0f)));
            RC_ASSERT(world.isValidPosition(Vec2(static_cast<float>(config.width), 
                                                static_cast<float>(config.height))));
        });
        
        rc::check("clampToWorldBounds produces valid positions", []() {
            WorldConfig config = *rc::gen::validWorldConfig();
            World world(config);
            
            // Test multiple random positions
            uint32_t testCount = *rc::gen::inRange<uint32_t>(10, 50);
            
            for (uint32_t i = 0; i < testCount; ++i) {
                Vec2 anyPos = *rc::gen::anyPosition();
                Vec2 clampedPos = world.clampToWorldBounds(anyPos);
                
                // Clamped position should always be valid
                RC_ASSERT(world.isValidPosition(clampedPos));
                
                // Clamped position should be within bounds
                RC_ASSERT(clampedPos.x >= 0.0f);
                RC_ASSERT(clampedPos.x <= static_cast<float>(config.width));
                RC_ASSERT(clampedPos.y >= 0.0f);
                RC_ASSERT(clampedPos.y <= static_cast<float>(config.height));
                
                // If original position was valid, clamping should not change it
                if (world.isValidPosition(anyPos)) {
                    RC_ASSERT(std::abs(clampedPos.x - anyPos.x) < 1e-6f);
                    RC_ASSERT(std::abs(clampedPos.y - anyPos.y) < 1e-6f);
                }
            }
        });
        
        rc::check("generateRandomPosition always produces valid positions", []() {
            WorldConfig config = *rc::gen::validWorldConfig();
            World world(config);
            
            // Generate many random positions
            uint32_t positionCount = *rc::gen::inRange<uint32_t>(20, 100);
            
            for (uint32_t i = 0; i < positionCount; ++i) {
                float margin = *rc::gen::inRange<float>(0.0f, 50.0f);
                Vec2 randomPos = world.generateRandomPosition(margin);
                
                // Position should be valid
                RC_ASSERT(world.isValidPosition(randomPos));
                
                // Position should respect margin
                RC_ASSERT(randomPos.x >= margin);
                RC_ASSERT(randomPos.x <= static_cast<float>(config.width) - margin);
                RC_ASSERT(randomPos.y >= margin);
                RC_ASSERT(randomPos.y <= static_cast<float>(config.height) - margin);
            }
        });
    }
    
    SECTION("Boundary enforcement maintains world consistency") {
        rc::check("World state remains consistent after boundary operations", []() {
            WorldConfig config = *rc::gen::validWorldConfig();
            World world(config);
            
            // Add multiple players and perform many operations
            std::vector<uint32_t> playerIds;
            uint32_t playerCount = *rc::gen::inRange<uint32_t>(3, 15);
            
            for (uint32_t i = 0; i < playerCount; ++i) {
                uint32_t playerId = i + 1;
                Vec2 startPos = *rc::gen::anyPosition(); // Can be outside bounds
                Player* player = world.addPlayer(playerId, "Player" + std::to_string(i), startPos);
                RC_ASSERT(player != nullptr);
                playerIds.push_back(playerId);
            }
            
            // Perform many movement operations
            uint32_t operationCount = *rc::gen::inRange<uint32_t>(20, 100);
            
            for (uint32_t i = 0; i < operationCount; ++i) {
                uint32_t playerIndex = *rc::gen::inRange<uint32_t>(0, static_cast<uint32_t>(playerIds.size()) - 1);
                uint32_t playerId = playerIds[playerIndex];
                
                Vec2 newPos = *rc::gen::anyPosition();
                world.updatePlayerPosition(playerId, newPos);
            }
            
            // Verify world state is still consistent
            RC_ASSERT(world.validateWorldState());
            
            // Verify all players are within bounds
            for (uint32_t playerId : playerIds) {
                Player* player = world.getPlayer(playerId);
                RC_ASSERT(player != nullptr);
                
                Vec2 pos = player->getPosition();
                RC_ASSERT(world.isValidPosition(pos));
            }
        });
    }
}