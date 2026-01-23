/**
 * @file property_test_entity_id_uniqueness.cpp
 * @brief Property-based test for entity ID uniqueness
 * 
 * **Property 4: Entity ID Uniqueness**
 * **Validates: Requirements 2.5, 3.4**
 * 
 * This property ensures that all entities in the game world have unique identifiers
 * and that ID assignment is consistent and collision-free across all entity types.
 */

#include "../src/core/world/world.hpp"
#include "../src/core/entities/entity.hpp"
#include <catch2/catch_test_macros.hpp>
#include <rapidcheck.h>
#include <set>
#include <vector>
#include <algorithm>

using namespace agar;

/**
 * @brief Generator for valid world positions
 */
struct WorldPosition {
    float x, y;
    
    static WorldPosition generate(float worldWidth, float worldHeight) {
        return {
            *rc::gen::inRange(0.0f, worldWidth),
            *rc::gen::inRange(0.0f, worldHeight)
        };
    }
};

/**
 * @brief Test scenario for entity creation and ID assignment
 */
struct EntityCreationScenario {
    size_t playerCount;
    size_t pelletCount;
    float worldWidth;
    float worldHeight;
    
    static EntityCreationScenario generate() {
        return {
            *rc::gen::inRange<size_t>(1, 100),    // 1-100 players
            *rc::gen::inRange<size_t>(10, 1000),  // 10-1000 pellets
            *rc::gen::inRange(500.0f, 5000.0f),   // World width
            *rc::gen::inRange(500.0f, 5000.0f)    // World height
        };
    }
};

namespace rc {
    template<>
    struct Arbitrary<WorldPosition> {
        static Gen<WorldPosition> arbitrary() {
            return gen::exec([]() {
                return WorldPosition::generate(2000.0f, 2000.0f);
            });
        }
    };
    
    template<>
    struct Arbitrary<EntityCreationScenario> {
        static Gen<EntityCreationScenario> arbitrary() {
            return gen::exec([]() {
                return EntityCreationScenario::generate();
            });
        }
    };
}

/**
 * @brief Property test for entity ID uniqueness during world initialization
 * **Validates: Requirements 2.5, 3.4**
 */
TEST_CASE("Property 4: Entity ID Uniqueness - World Initialization", "[property][entity_id]") {
    rc::check("All entities have unique IDs after world initialization", [](const EntityCreationScenario& scenario) {
        // Create world configuration
        World::Config config;
        config.width = scenario.worldWidth;
        config.height = scenario.worldHeight;
        config.pelletCount = static_cast<uint32_t>(scenario.pelletCount);
        config.pelletRadius = 5.0f;
        config.pelletMass = 1.0f;
        config.playerStartRadius = 10.0f;
        config.playerStartMass = 100.0f;
        
        // Create world
        World world(config);
        
        // Add players
        std::vector<uint32_t> playerIds;
        for (size_t i = 0; i < scenario.playerCount; ++i) {
            WorldPosition pos = WorldPosition::generate(scenario.worldWidth, scenario.worldHeight);
            uint32_t playerId = world.addPlayer(Vec2(pos.x, pos.y));
            
            RC_ASSERT(playerId != 0); // Valid ID assigned
            playerIds.push_back(playerId);
        }
        
        // Get all entities
        auto allPlayers = world.getAllPlayers();
        auto allPellets = world.getAllPellets();
        
        // Collect all entity IDs
        std::set<uint32_t> allIds;
        
        // Add player IDs
        for (const Player* player : allPlayers) {
            RC_ASSERT(player != nullptr);
            uint32_t id = player->getId();
            RC_ASSERT(id != 0); // Valid ID
            RC_ASSERT(allIds.find(id) == allIds.end()); // Unique ID
            allIds.insert(id);
        }
        
        // Add pellet IDs
        for (const Pellet* pellet : allPellets) {
            RC_ASSERT(pellet != nullptr);
            uint32_t id = pellet->getId();
            RC_ASSERT(id != 0); // Valid ID
            RC_ASSERT(allIds.find(id) == allIds.end()); // Unique ID
            allIds.insert(id);
        }
        
        // Verify total count matches expected
        size_t expectedCount = scenario.playerCount + scenario.pelletCount;
        RC_ASSERT(allIds.size() == expectedCount);
        
        // Verify no ID is 0 (reserved)
        RC_ASSERT(allIds.find(0) == allIds.end());
        
        return true;
    });
}

/**
 * @brief Property test for entity ID uniqueness during dynamic operations
 * **Validates: Requirements 2.5, 3.4**
 */
TEST_CASE("Property 4: Entity ID Uniqueness - Dynamic Operations", "[property][entity_id]") {
    rc::check("Entity IDs remain unique during add/remove operations", [](const std::vector<WorldPosition>& positions) {
        RC_PRE(positions.size() >= 2 && positions.size() <= 50);
        
        // Create world
        World::Config config;
        config.width = 2000.0f;
        config.height = 2000.0f;
        config.pelletCount = 100;
        
        World world(config);
        
        std::set<uint32_t> assignedIds;
        std::vector<uint32_t> playerIds;
        
        // Phase 1: Add players and track IDs
        for (const auto& pos : positions) {
            uint32_t playerId = world.addPlayer(Vec2(pos.x, pos.y));
            
            RC_ASSERT(playerId != 0); // Valid ID
            RC_ASSERT(assignedIds.find(playerId) == assignedIds.end()); // Unique ID
            
            assignedIds.insert(playerId);
            playerIds.push_back(playerId);
        }
        
        // Phase 2: Remove some players
        size_t removeCount = positions.size() / 2;
        std::set<uint32_t> removedIds;
        
        for (size_t i = 0; i < removeCount; ++i) {
            uint32_t playerId = playerIds[i];
            bool removed = world.removePlayer(playerId);
            
            RC_ASSERT(removed); // Player should exist and be removable
            removedIds.insert(playerId);
        }
        
        // Phase 3: Add new players and verify no ID reuse
        for (size_t i = 0; i < removeCount; ++i) {
            WorldPosition newPos = WorldPosition::generate(2000.0f, 2000.0f);
            uint32_t newPlayerId = world.addPlayer(Vec2(newPos.x, newPos.y));
            
            RC_ASSERT(newPlayerId != 0); // Valid ID
            RC_ASSERT(assignedIds.find(newPlayerId) == assignedIds.end()); // New unique ID
            
            assignedIds.insert(newPlayerId);
        }
        
        // Phase 4: Verify all current entities have unique IDs
        auto currentPlayers = world.getAllPlayers();
        auto currentPellets = world.getAllPellets();
        
        std::set<uint32_t> currentIds;
        
        for (const Player* player : currentPlayers) {
            uint32_t id = player->getId();
            RC_ASSERT(id != 0);
            RC_ASSERT(currentIds.find(id) == currentIds.end());
            currentIds.insert(id);
        }
        
        for (const Pellet* pellet : currentPellets) {
            uint32_t id = pellet->getId();
            RC_ASSERT(id != 0);
            RC_ASSERT(currentIds.find(id) == currentIds.end());
            currentIds.insert(id);
        }
        
        return true;
    });
}

/**
 * @brief Property test for entity ID consistency across operations
 * **Validates: Requirements 2.5, 3.4**
 */
TEST_CASE("Property 4: Entity ID Uniqueness - ID Consistency", "[property][entity_id]") {
    rc::check("Entity IDs remain consistent across lookups and operations", [](const std::vector<WorldPosition>& positions) {
        RC_PRE(positions.size() >= 1 && positions.size() <= 20);
        
        // Create world
        World::Config config;
        config.width = 2000.0f;
        config.height = 2000.0f;
        config.pelletCount = 50;
        
        World world(config);
        
        std::vector<uint32_t> playerIds;
        
        // Add players
        for (const auto& pos : positions) {
            uint32_t playerId = world.addPlayer(Vec2(pos.x, pos.y));
            RC_ASSERT(playerId != 0);
            playerIds.push_back(playerId);
        }
        
        // Test ID consistency through multiple operations
        for (uint32_t playerId : playerIds) {
            // Get player by ID
            const Player* player = world.getPlayer(playerId);
            RC_ASSERT(player != nullptr);
            
            // Verify ID matches
            RC_ASSERT(player->getId() == playerId);
            
            // Update player position
            Vec2 newPos = Vec2(player->getPosition().x + 10.0f, player->getPosition().y + 10.0f);
            bool updated = world.updatePlayerPosition(playerId, newPos);
            RC_ASSERT(updated);
            
            // Verify ID still matches after update
            const Player* updatedPlayer = world.getPlayer(playerId);
            RC_ASSERT(updatedPlayer != nullptr);
            RC_ASSERT(updatedPlayer->getId() == playerId);
            
            // Verify position was updated
            Vec2 actualPos = updatedPlayer->getPosition();
            RC_ASSERT(std::abs(actualPos.x - newPos.x) < 0.001f);
            RC_ASSERT(std::abs(actualPos.y - newPos.y) < 0.001f);
        }
        
        return true;
    });
}

/**
 * @brief Property test for entity ID bounds and validity
 * **Validates: Requirements 2.5, 3.4**
 */
TEST_CASE("Property 4: Entity ID Uniqueness - ID Bounds", "[property][entity_id]") {
    rc::check("Entity IDs are within valid bounds and non-zero", [](size_t entityCount) {
        RC_PRE(entityCount >= 1 && entityCount <= 1000);
        
        // Create world
        World::Config config;
        config.width = 5000.0f;
        config.height = 5000.0f;
        config.pelletCount = static_cast<uint32_t>(entityCount / 2);
        
        World world(config);
        
        std::set<uint32_t> allIds;
        
        // Add players up to remaining count
        size_t playerCount = entityCount - config.pelletCount;
        for (size_t i = 0; i < playerCount; ++i) {
            WorldPosition pos = WorldPosition::generate(5000.0f, 5000.0f);
            uint32_t playerId = world.addPlayer(Vec2(pos.x, pos.y));
            
            // Verify ID bounds
            RC_ASSERT(playerId > 0); // Must be positive
            RC_ASSERT(playerId <= UINT32_MAX); // Within uint32_t range
            
            allIds.insert(playerId);
        }
        
        // Get all entities and verify their IDs
        auto allPlayers = world.getAllPlayers();
        auto allPellets = world.getAllPellets();
        
        for (const Player* player : allPlayers) {
            uint32_t id = player->getId();
            RC_ASSERT(id > 0);
            RC_ASSERT(id <= UINT32_MAX);
        }
        
        for (const Pellet* pellet : allPellets) {
            uint32_t id = pellet->getId();
            RC_ASSERT(id > 0);
            RC_ASSERT(id <= UINT32_MAX);
        }
        
        // Verify total unique IDs matches entity count
        size_t totalEntities = allPlayers.size() + allPellets.size();
        RC_ASSERT(totalEntities == entityCount);
        
        return true;
    });
}

/**
 * @brief Property test for entity ID uniqueness under concurrent-like operations
 * **Validates: Requirements 2.5, 3.4**
 */
TEST_CASE("Property 4: Entity ID Uniqueness - Rapid Operations", "[property][entity_id]") {
    rc::check("Entity IDs remain unique under rapid add/remove operations", [](const std::vector<bool>& operations) {
        RC_PRE(operations.size() >= 10 && operations.size() <= 100);
        
        // Create world
        World::Config config;
        config.width = 2000.0f;
        config.height = 2000.0f;
        config.pelletCount = 20;
        
        World world(config);
        
        std::set<uint32_t> allAssignedIds;
        std::vector<uint32_t> activePlayerIds;
        
        // Perform rapid operations based on boolean sequence
        for (bool shouldAdd : operations) {
            if (shouldAdd || activePlayerIds.empty()) {
                // Add player
                WorldPosition pos = WorldPosition::generate(2000.0f, 2000.0f);
                uint32_t playerId = world.addPlayer(Vec2(pos.x, pos.y));
                
                RC_ASSERT(playerId != 0);
                RC_ASSERT(allAssignedIds.find(playerId) == allAssignedIds.end()); // Never reuse IDs
                
                allAssignedIds.insert(playerId);
                activePlayerIds.push_back(playerId);
            } else {
                // Remove player
                if (!activePlayerIds.empty()) {
                    size_t index = *rc::gen::inRange<size_t>(0, activePlayerIds.size());
                    uint32_t playerId = activePlayerIds[index];
                    
                    bool removed = world.removePlayer(playerId);
                    RC_ASSERT(removed);
                    
                    activePlayerIds.erase(activePlayerIds.begin() + index);
                }
            }
        }
        
        // Final verification: all remaining entities have unique IDs
        auto finalPlayers = world.getAllPlayers();
        auto finalPellets = world.getAllPellets();
        
        std::set<uint32_t> finalIds;
        
        for (const Player* player : finalPlayers) {
            uint32_t id = player->getId();
            RC_ASSERT(id != 0);
            RC_ASSERT(finalIds.find(id) == finalIds.end());
            finalIds.insert(id);
        }
        
        for (const Pellet* pellet : finalPellets) {
            uint32_t id = pellet->getId();
            RC_ASSERT(id != 0);
            RC_ASSERT(finalIds.find(id) == finalIds.end());
            finalIds.insert(id);
        }
        
        return true;
    });
}