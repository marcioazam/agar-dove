/**
 * @file test_collision_detection.cpp
 * @brief Unit tests for collision detection and pellet consumption
 * 
 * This file contains comprehensive unit tests for the collision detection
 * system, including pellet consumption, mass increase, and respawning.
 */

#include <catch2/catch_all.hpp>
#include "../src/core/world/world.hpp"
#include "../src/core/entities/entity.hpp"
#include "../include/agar_server/math_utils.hpp"
#include <vector>
#include <cmath>

using namespace agar;

TEST_CASE("Collision Detection Unit Tests", "[collision][unit]") {
    
    SECTION("Basic collision detection") {
        WorldConfig config;
        config.width = 1000;
        config.height = 1000;
        config.pelletCount = 10;
        config.cellSize = 100.0f;
        
        World world(config);
        
        // Add a player
        uint32_t playerId = 1;
        Vec2 playerPos(500.0f, 500.0f);
        Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
        
        REQUIRE(player != nullptr);
        REQUIRE(player->getPosition() == playerPos);
        
        // Get initial pellets
        auto pellets = world.getAllPellets();
        REQUIRE(pellets.size() == config.pelletCount);
        
        // Move player close to a pellet
        if (!pellets.empty()) {
            Vec2 pelletPos = pellets[0]->getPosition();
            float playerRadius = player->getRadius();
            float pelletRadius = pellets[0]->getRadius();
            
            // Position player to just touch the pellet
            Vec2 touchingPos = pelletPos + Vec2(playerRadius + pelletRadius - 0.1f, 0.0f);
            world.updatePlayerPosition(playerId, touchingPos);
            
            // Detect collisions
            auto collisions = world.detectPlayerCollisions(playerId);
            REQUIRE(collisions.size() >= 1);
            REQUIRE(std::find(collisions.begin(), collisions.end(), pellets[0]->getId()) != collisions.end());
        }
    }
    
    SECTION("Pellet consumption increases mass") {
        WorldConfig config;
        config.width = 1000;
        config.height = 1000;
        config.pelletCount = 5;
        config.pelletMass = 2.0f;
        config.baseMass = 10.0f;
        
        World world(config);
        
        // Add a player
        uint32_t playerId = 1;
        Player* player = world.addPlayer(playerId, "TestPlayer", Vec2(500.0f, 500.0f));
        REQUIRE(player != nullptr);
        
        float initialMass = player->getMass();
        float initialRadius = player->getRadius();
        
        // Get a pellet
        auto pellets = world.getAllPellets();
        REQUIRE(!pellets.empty());
        
        uint32_t pelletId = pellets[0]->getId();
        Vec2 pelletPos = pellets[0]->getPosition();
        
        // Move player to collide with pellet
        Vec2 collisionPos = pelletPos;
        world.updatePlayerPosition(playerId, collisionPos);
        
        // Consume the pellet
        bool consumed = world.consumePellet(playerId, pelletId);
        REQUIRE(consumed);
        
        // Verify mass increased
        REQUIRE(player->getMass() > initialMass);
        REQUIRE(player->getMass() == initialMass + config.pelletMass);
        
        // Verify radius increased (area-based scaling)
        REQUIRE(player->getRadius() > initialRadius);
        
        // Verify pellet still exists (respawned)
        const Pellet* respawnedPellet = world.getPellet(pelletId);
        REQUIRE(respawnedPellet != nullptr);
        
        // Verify pellet moved to new position
        REQUIRE(respawnedPellet->getPosition() != pelletPos);
    }
    
    SECTION("Multiple collision processing") {
        WorldConfig config;
        config.width = 200;
        config.height = 200;
        config.pelletCount = 20;
        config.pelletMass = 1.0f;
        config.baseMass = 10.0f;
        
        World world(config);
        
        // Add a player at center
        uint32_t playerId = 1;
        Vec2 centerPos(100.0f, 100.0f);
        Player* player = world.addPlayer(playerId, "TestPlayer", centerPos);
        REQUIRE(player != nullptr);
        
        float initialMass = player->getMass();
        
        // Process collisions (should consume multiple pellets in small world)
        uint32_t consumed = world.processPlayerCollisions(playerId);
        
        // Verify some pellets were consumed
        REQUIRE(consumed > 0);
        
        // Verify mass increased appropriately
        float expectedMass = initialMass + (consumed * config.pelletMass);
        REQUIRE(std::abs(player->getMass() - expectedMass) < 1e-6f);
        
        // Verify world state is still valid
        REQUIRE(world.validateWorldState());
    }
    
    SECTION("Collision detection with invalid entities") {
        WorldConfig config;
        config.width = 1000;
        config.height = 1000;
        config.pelletCount = 5;
        
        World world(config);
        
        // Test collision detection with non-existent player
        auto collisions = world.detectPlayerCollisions(999);
        REQUIRE(collisions.empty());
        
        // Test pellet consumption with non-existent entities
        REQUIRE_FALSE(world.consumePellet(999, 1));
        REQUIRE_FALSE(world.consumePellet(1, 999));
        
        // Test collision processing with non-existent player
        uint32_t consumed = world.processPlayerCollisions(999);
        REQUIRE(consumed == 0);
    }
    
    SECTION("Collision detection accuracy") {
        WorldConfig config;
        config.width = 1000;
        config.height = 1000;
        config.pelletCount = 1;
        
        World world(config);
        
        // Add player
        uint32_t playerId = 1;
        Vec2 playerPos(500.0f, 500.0f);
        Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
        REQUIRE(player != nullptr);
        
        // Get the pellet and move it to a known position
        auto pellets = world.getAllPellets();
        REQUIRE(pellets.size() == 1);
        
        uint32_t pelletId = pellets[0]->getId();
        Vec2 pelletPos(600.0f, 500.0f); // 100 units away horizontally
        world.respawnPellet(pelletId);
        
        float playerRadius = player->getRadius();
        float pelletRadius = pellets[0]->getRadius();
        float distance = 100.0f;
        
        // Test case 1: No collision (distance > radius sum)
        if (distance > playerRadius + pelletRadius) {
            auto collisions = world.detectPlayerCollisions(playerId);
            REQUIRE(collisions.empty());
        }
        
        // Test case 2: Collision (move player closer)
        Vec2 closePos = pelletPos - Vec2(playerRadius + pelletRadius - 1.0f, 0.0f);
        world.updatePlayerPosition(playerId, closePos);
        
        auto collisions = world.detectPlayerCollisions(playerId);
        REQUIRE(collisions.size() == 1);
        REQUIRE(collisions[0] == pelletId);
    }
    
    SECTION("Mass-radius-speed relationship after consumption") {
        WorldConfig config;
        config.width = 1000;
        config.height = 1000;
        config.pelletCount = 5;
        config.pelletMass = 5.0f;
        config.baseMass = 10.0f;
        config.baseSpeed = 200.0f;
        
        World world(config);
        
        // Add player
        uint32_t playerId = 1;
        Player* player = world.addPlayer(playerId, "TestPlayer", Vec2(500.0f, 500.0f));
        REQUIRE(player != nullptr);
        
        float initialMass = player->getMass();
        float initialRadius = player->getRadius();
        float initialMaxSpeed = player->getMaxSpeed(config.baseSpeed);
        
        // Consume a pellet by processing collisions
        uint32_t consumed = world.processPlayerCollisions(playerId);
        
        if (consumed > 0) {
            float newMass = player->getMass();
            float newRadius = player->getRadius();
            float newMaxSpeed = player->getMaxSpeed(config.baseSpeed);
            
            // Verify mass increased
            REQUIRE(newMass > initialMass);
            
            // Verify radius increased (area-based scaling)
            REQUIRE(newRadius > initialRadius);
            
            // Verify speed decreased (inverse square root relationship)
            REQUIRE(newMaxSpeed < initialMaxSpeed);
            
            // Verify mathematical relationships
            float expectedRadius = calculateRadiusFromMass(newMass);
            REQUIRE(std::abs(newRadius - expectedRadius) < 1e-6f);
            
            float expectedSpeed = calculateSpeedFromMass(newMass, config.baseSpeed);
            REQUIRE(std::abs(newMaxSpeed - expectedSpeed) < 1e-6f);
        }
    }
    
    SECTION("Pellet respawn validation") {
        WorldConfig config;
        config.width = 500;
        config.height = 500;
        config.pelletCount = 10;
        
        World world(config);
        
        auto pellets = world.getAllPellets();
        REQUIRE(pellets.size() == config.pelletCount);
        
        // Test respawning multiple pellets
        for (size_t i = 0; i < std::min(size_t(5), pellets.size()); ++i) {
            uint32_t pelletId = pellets[i]->getId();
            Vec2 oldPos = pellets[i]->getPosition();
            
            // Respawn pellet
            bool respawned = world.respawnPellet(pelletId);
            REQUIRE(respawned);
            
            // Verify pellet exists and moved
            const Pellet* respawnedPellet = world.getPellet(pelletId);
            REQUIRE(respawnedPellet != nullptr);
            
            Vec2 newPos = respawnedPellet->getPosition();
            REQUIRE(newPos != oldPos);
            
            // Verify new position is valid
            REQUIRE(world.isValidPosition(newPos));
        }
        
        // Verify world state is still valid
        REQUIRE(world.validateWorldState());
        
        // Verify pellet count is maintained
        auto newPellets = world.getAllPellets();
        REQUIRE(newPellets.size() == config.pelletCount);
    }
}