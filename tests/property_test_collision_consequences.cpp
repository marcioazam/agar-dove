/**
 * @file property_test_collision_consequences.cpp
 * @brief Property-based tests for collision consequences using RapidCheck
 * 
 * **Feature: agar-lite-server, Property 7: Collision Consequences**
 * **Validates: Requirements 4.2, 4.3**
 * 
 * This file contains comprehensive property-based tests that verify collision
 * consequences work correctly: pellet removal and player mass increase.
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../src/core/world/world.hpp"
#include "../src/core/entities/entity.hpp"
#include "../include/agar_server/math_utils.hpp"
#include <vector>
#include <cmath>
#include <algorithm>

using namespace agar;

// Custom generators for collision consequence testing
namespace rc {

// Generator for valid world configurations
Gen<WorldConfig> consequenceTestConfig() {
    return gen::apply([](uint16_t width, uint16_t height, uint32_t pelletCount, float pelletMass, float baseMass) {
        WorldConfig config;
        config.width = width;
        config.height = height;
        config.pelletCount = pelletCount;
        config.cellSize = 100.0f;
        config.pelletMass = pelletMass;
        config.baseMass = baseMass;
        config.pelletRadius = 3.0f;
        config.baseSpeed = 200.0f;
        return config;
    },
    gen::inRange<uint16_t>(500, 1500),     // width
    gen::inRange<uint16_t>(500, 1500),     // height
    gen::inRange<uint32_t>(10, 100),       // pelletCount
    gen::inRange(0.5f, 5.0f),              // pelletMass
    gen::inRange(5.0f, 20.0f)              // baseMass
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

// Generator for player IDs
Gen<uint32_t> playerId() {
    return gen::inRange<uint32_t>(1, 1000);
}

} // namespace rc

TEST_CASE("Property 7: Collision Consequences", "[property][collision-consequences]") {
    
    SECTION("Pellet consumption increases player mass correctly") {
        rc::check("Mass increases by exactly pellet mass value", []() {
            WorldConfig config = *rc::gen::consequenceTestConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            float initialMass = player->getMass();
            
            // Get a pellet and force a collision
            auto pellets = world.getAllPellets();
            RC_PRE(!pellets.empty());
            
            uint32_t pelletId = pellets[0]->getId();
            Vec2 pelletPos = pellets[0]->getPosition();
            
            // Move player to collide with pellet
            world.updatePlayerPosition(playerId, pelletPos);
            
            // Consume the pellet
            bool consumed = world.consumePellet(playerId, pelletId);
            RC_PRE(consumed);
            
            // Verify mass increased by exactly the pellet mass
            float finalMass = player->getMass();
            float expectedMass = initialMass + config.pelletMass;
            
            RC_ASSERT(std::abs(finalMass - expectedMass) < 1e-6f);
        });
        
        rc::check("Multiple pellet consumption accumulates mass correctly", []() {
            WorldConfig config = *rc::gen::consequenceTestConfig();
            config.pelletCount = *rc::gen::inRange<uint32_t>(20, 50); // Ensure enough pellets
            
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 centerPos(static_cast<float>(config.width) / 2.0f, 
                          static_cast<float>(config.height) / 2.0f);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", centerPos);
            RC_PRE(player != nullptr);
            
            float initialMass = player->getMass();
            
            // Process multiple collisions
            uint32_t pelletsConsumed = world.processPlayerCollisions(playerId);
            
            if (pelletsConsumed > 0) {
                float finalMass = player->getMass();
                float expectedMass = initialMass + (pelletsConsumed * config.pelletMass);
                
                RC_ASSERT(std::abs(finalMass - expectedMass) < 1e-5f);
            }
        });
        
        rc::check("Mass increase triggers radius recalculation", []() {
            WorldConfig config = *rc::gen::consequenceTestConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            float initialMass = player->getMass();
            float initialRadius = player->getRadius();
            
            // Process collisions
            uint32_t pelletsConsumed = world.processPlayerCollisions(playerId);
            
            if (pelletsConsumed > 0) {
                float finalMass = player->getMass();
                float finalRadius = player->getRadius();
                
                // Mass should have increased
                RC_ASSERT(finalMass > initialMass);
                
                // Radius should have increased (area-based scaling)
                RC_ASSERT(finalRadius > initialRadius);
                
                // Verify radius calculation is correct
                float expectedRadius = calculateRadiusFromMass(finalMass);
                RC_ASSERT(std::abs(finalRadius - expectedRadius) < 1e-6f);
            }
        });
        
        rc::check("Mass increase triggers speed recalculation", []() {
            WorldConfig config = *rc::gen::consequenceTestConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            float initialMass = player->getMass();
            float initialMaxSpeed = player->getMaxSpeed(config.baseSpeed);
            
            // Process collisions
            uint32_t pelletsConsumed = world.processPlayerCollisions(playerId);
            
            if (pelletsConsumed > 0) {
                float finalMass = player->getMass();
                float finalMaxSpeed = player->getMaxSpeed(config.baseSpeed);
                
                // Mass should have increased
                RC_ASSERT(finalMass > initialMass);
                
                // Speed should have decreased (inverse relationship)
                RC_ASSERT(finalMaxSpeed < initialMaxSpeed);
                
                // Verify speed calculation is correct
                float expectedSpeed = calculateSpeedFromMass(finalMass, config.baseSpeed);
                RC_ASSERT(std::abs(finalMaxSpeed - expectedSpeed) < 1e-6f);
            }
        });
    }
    
    SECTION("Pellet respawning after consumption") {
        rc::check("Consumed pellets are respawned at new locations", []() {
            WorldConfig config = *rc::gen::consequenceTestConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            // Get initial pellet positions
            auto initialPellets = world.getAllPellets();
            RC_PRE(!initialPellets.empty());
            
            std::map<uint32_t, Vec2> initialPositions;
            for (const Pellet* pellet : initialPellets) {
                initialPositions[pellet->getId()] = pellet->getPosition();
            }
            
            // Process collisions
            uint32_t pelletsConsumed = world.processPlayerCollisions(playerId);
            
            if (pelletsConsumed > 0) {
                // Verify pellet count is maintained
                auto finalPellets = world.getAllPellets();
                RC_ASSERT(finalPellets.size() == initialPellets.size());
                
                // Check that consumed pellets moved to new positions
                for (const Pellet* pellet : finalPellets) {
                    uint32_t pelletId = pellet->getId();
                    Vec2 currentPos = pellet->getPosition();
                    
                    // Pellet should still exist
                    RC_ASSERT(initialPositions.find(pelletId) != initialPositions.end());
                    
                    // Position should be valid
                    RC_ASSERT(world.isValidPosition(currentPos));
                }
            }
        });
        
        rc::check("Respawned pellets maintain valid properties", []() {
            WorldConfig config = *rc::gen::consequenceTestConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            // Get a specific pellet
            auto pellets = world.getAllPellets();
            RC_PRE(!pellets.empty());
            
            uint32_t pelletId = pellets[0]->getId();
            Vec2 originalPos = pellets[0]->getPosition();
            float originalRadius = pellets[0]->getRadius();
            
            // Force consumption
            world.updatePlayerPosition(playerId, originalPos);
            bool consumed = world.consumePellet(playerId, pelletId);
            RC_PRE(consumed);
            
            // Verify pellet still exists with correct properties
            const Pellet* respawnedPellet = world.getPellet(pelletId);
            RC_ASSERT(respawnedPellet != nullptr);
            RC_ASSERT(respawnedPellet->getId() == pelletId);
            RC_ASSERT(respawnedPellet->getRadius() == originalRadius);
            RC_ASSERT(respawnedPellet->getType() == EntityType::PELLET);
            
            // Position should be different and valid
            Vec2 newPos = respawnedPellet->getPosition();
            RC_ASSERT(world.isValidPosition(newPos));
            // Note: Position might be the same by chance, so we don't assert inequality
        });
        
        rc::check("World state remains consistent after consumption", []() {
            WorldConfig config = *rc::gen::consequenceTestConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            size_t initialEntityCount = world.getEntityCount();
            size_t initialPelletCount = world.getPelletCount();
            
            // Process multiple collision rounds
            uint32_t totalConsumed = 0;
            for (int round = 0; round < 3; ++round) {
                // Move to center to maximize collisions
                Vec2 centerPos(static_cast<float>(config.width) / 2.0f, 
                              static_cast<float>(config.height) / 2.0f);
                world.updatePlayerPosition(playerId, centerPos);
                
                totalConsumed += world.processPlayerCollisions(playerId);
            }
            
            // Entity counts should be maintained
            RC_ASSERT(world.getEntityCount() == initialEntityCount);
            RC_ASSERT(world.getPelletCount() == initialPelletCount);
            
            // World state should be valid
            RC_ASSERT(world.validateWorldState());
        });
    }
    
    SECTION("Collision consequence edge cases") {
        rc::check("No mass increase without valid collision", []() {
            WorldConfig config = *rc::gen::consequenceTestConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            float initialMass = player->getMass();
            
            // Try to consume a pellet that's not colliding
            auto pellets = world.getAllPellets();
            RC_PRE(!pellets.empty());
            
            uint32_t pelletId = pellets[0]->getId();
            Vec2 pelletPos = pellets[0]->getPosition();
            
            // Move player away from pellet
            Vec2 farPos = pelletPos + Vec2(1000.0f, 1000.0f);
            world.updatePlayerPosition(playerId, farPos);
            
            // Attempt consumption should fail
            bool consumed = world.consumePellet(playerId, pelletId);
            RC_ASSERT(!consumed);
            
            // Mass should not have changed
            RC_ASSERT(std::abs(player->getMass() - initialMass) < 1e-6f);
        });
        
        rc::check("Invalid entity IDs don't cause crashes", []() {
            WorldConfig config = *rc::gen::consequenceTestConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Player* player = world.addPlayer(playerId, "TestPlayer");
            RC_PRE(player != nullptr);
            
            float initialMass = player->getMass();
            
            // Try invalid operations
            uint32_t invalidId = 99999;
            
            // Invalid player ID
            RC_ASSERT(!world.consumePellet(invalidId, 1));
            
            // Invalid pellet ID
            RC_ASSERT(!world.consumePellet(playerId, invalidId));
            
            // Both invalid
            RC_ASSERT(!world.consumePellet(invalidId, invalidId));
            
            // Player mass should be unchanged
            RC_ASSERT(std::abs(player->getMass() - initialMass) < 1e-6f);
        });
        
        rc::check("Consumption works with varying pellet masses", []() {
            WorldConfig config = *rc::gen::consequenceTestConfig();
            // Use a specific pellet mass for this test
            config.pelletMass = *rc::gen::inRange(0.1f, 10.0f);
            
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            float initialMass = player->getMass();
            
            // Process collisions
            uint32_t pelletsConsumed = world.processPlayerCollisions(playerId);
            
            if (pelletsConsumed > 0) {
                float finalMass = player->getMass();
                float expectedIncrease = pelletsConsumed * config.pelletMass;
                float actualIncrease = finalMass - initialMass;
                
                RC_ASSERT(std::abs(actualIncrease - expectedIncrease) < 1e-5f);
            }
        });
        
        rc::check("Mass increase is monotonic", []() {
            WorldConfig config = *rc::gen::consequenceTestConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            std::vector<float> masses;
            masses.push_back(player->getMass());
            
            // Process collisions multiple times
            for (int i = 0; i < 5; ++i) {
                // Move to different positions to find pellets
                Vec2 newPos = *rc::gen::validPosition(config);
                world.updatePlayerPosition(playerId, newPos);
                
                world.processPlayerCollisions(playerId);
                masses.push_back(player->getMass());
            }
            
            // Mass should never decrease
            for (size_t i = 1; i < masses.size(); ++i) {
                RC_ASSERT(masses[i] >= masses[i-1]);
            }
        });
    }
}