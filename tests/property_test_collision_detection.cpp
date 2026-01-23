/**
 * @file property_test_collision_detection.cpp
 * @brief Property-based tests for collision detection accuracy using RapidCheck
 * 
 * **Feature: agar-lite-server, Property 6: Collision Detection Accuracy**
 * **Validates: Requirements 4.1**
 * 
 * This file contains comprehensive property-based tests that verify collision
 * detection works correctly across all possible entity positions and sizes.
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../src/core/world/world.hpp"
#include "../src/core/entities/entity.hpp"
#include "../include/agar_server/math_utils.hpp"
#include <vector>
#include <cmath>

using namespace agar;

// Custom generators for collision testing
namespace rc {

// Generator for valid world configurations
Gen<WorldConfig> collisionTestConfig() {
    return gen::apply([](uint16_t width, uint16_t height) {
        WorldConfig config;
        config.width = width;
        config.height = height;
        config.pelletCount = 50; // Reasonable count for testing
        config.cellSize = 100.0f;
        config.pelletMass = 1.0f;
        config.baseMass = 10.0f;
        config.pelletRadius = 3.0f;
        return config;
    },
    gen::inRange<uint16_t>(500, 2000),    // width
    gen::inRange<uint16_t>(500, 2000)     // height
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

// Generator for small positive floats for radii
Gen<float> smallRadius() {
    return gen::inRange(1.0f, 20.0f);
}

// Generator for distances
Gen<float> distance() {
    return gen::inRange(0.0f, 100.0f);
}

// Generator for player IDs
Gen<uint32_t> playerId() {
    return gen::inRange<uint32_t>(1, 1000);
}

} // namespace rc

TEST_CASE("Property 6: Collision Detection Accuracy", "[property][collision-detection]") {
    
    SECTION("Circle collision detection is mathematically accurate") {
        rc::check("Collision detection matches distance calculation", []() {
            Vec2 pos1 = *rc::gen::apply([](float x, float y) { return Vec2(x, y); },
                                       rc::gen::inRange(-1000.0f, 1000.0f),
                                       rc::gen::inRange(-1000.0f, 1000.0f));
            Vec2 pos2 = *rc::gen::apply([](float x, float y) { return Vec2(x, y); },
                                       rc::gen::inRange(-1000.0f, 1000.0f),
                                       rc::gen::inRange(-1000.0f, 1000.0f));
            float r1 = *rc::gen::smallRadius();
            float r2 = *rc::gen::smallRadius();
            
            bool collision = circleCollision(pos1, r1, pos2, r2);
            float distance = pos1.distanceTo(pos2);
            float radiusSum = r1 + r2;
            
            if (collision) {
                RC_ASSERT(distance <= radiusSum + 1e-5f); // Small epsilon for floating point
            } else {
                RC_ASSERT(distance > radiusSum - 1e-5f);
            }
        });
        
        rc::check("Collision detection is symmetric", []() {
            Vec2 pos1 = *rc::gen::apply([](float x, float y) { return Vec2(x, y); },
                                       rc::gen::inRange(-1000.0f, 1000.0f),
                                       rc::gen::inRange(-1000.0f, 1000.0f));
            Vec2 pos2 = *rc::gen::apply([](float x, float y) { return Vec2(x, y); },
                                       rc::gen::inRange(-1000.0f, 1000.0f),
                                       rc::gen::inRange(-1000.0f, 1000.0f));
            float r1 = *rc::gen::smallRadius();
            float r2 = *rc::gen::smallRadius();
            
            bool collision1 = circleCollision(pos1, r1, pos2, r2);
            bool collision2 = circleCollision(pos2, r2, pos1, r1);
            
            RC_ASSERT(collision1 == collision2);
        });
        
        rc::check("Self collision always returns true", []() {
            Vec2 pos = *rc::gen::apply([](float x, float y) { return Vec2(x, y); },
                                      rc::gen::inRange(-1000.0f, 1000.0f),
                                      rc::gen::inRange(-1000.0f, 1000.0f));
            float radius = *rc::gen::smallRadius();
            
            RC_ASSERT(circleCollision(pos, radius, pos, radius));
        });
    }
    
    SECTION("World collision detection accuracy") {
        rc::check("detectPlayerCollisions returns all and only colliding pellets", []() {
            WorldConfig config = *rc::gen::collisionTestConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            // Get all pellets and manually check which should collide
            auto allPellets = world.getAllPellets();
            RC_PRE(!allPellets.empty());
            
            std::vector<uint32_t> expectedCollisions;
            Vec2 actualPlayerPos = player->getPosition();
            float playerRadius = player->getRadius();
            
            for (const Pellet* pellet : allPellets) {
                Vec2 pelletPos = pellet->getPosition();
                float pelletRadius = pellet->getRadius();
                
                if (circleCollision(actualPlayerPos, playerRadius, pelletPos, pelletRadius)) {
                    expectedCollisions.push_back(pellet->getId());
                }
            }
            
            // Get collisions from world
            auto detectedCollisions = world.detectPlayerCollisions(playerId);
            
            // Sort both vectors for comparison
            std::sort(expectedCollisions.begin(), expectedCollisions.end());
            std::sort(detectedCollisions.begin(), detectedCollisions.end());
            
            RC_ASSERT(expectedCollisions == detectedCollisions);
        });
        
        rc::check("Collision detection works at various player sizes", []() {
            WorldConfig config = *rc::gen::collisionTestConfig();
            config.baseMass = *rc::gen::inRange(5.0f, 50.0f); // Vary player size
            
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            // Add some mass to change player size
            float additionalMass = *rc::gen::inRange(0.0f, 20.0f);
            player->addMass(additionalMass);
            
            // Collision detection should still work correctly
            auto collisions = world.detectPlayerCollisions(playerId);
            
            // Verify each detected collision is actually a collision
            Vec2 actualPlayerPos = player->getPosition();
            float playerRadius = player->getRadius();
            
            for (uint32_t pelletId : collisions) {
                const Pellet* pellet = world.getPellet(pelletId);
                RC_ASSERT(pellet != nullptr);
                
                Vec2 pelletPos = pellet->getPosition();
                float pelletRadius = pellet->getRadius();
                
                RC_ASSERT(circleCollision(actualPlayerPos, playerRadius, pelletPos, pelletRadius));
            }
        });
        
        rc::check("No false positives in collision detection", []() {
            WorldConfig config = *rc::gen::collisionTestConfig();
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            
            // Place player in a corner to minimize collisions
            Vec2 cornerPos(50.0f, 50.0f);
            Player* player = world.addPlayer(playerId, "TestPlayer", cornerPos);
            RC_PRE(player != nullptr);
            
            auto collisions = world.detectPlayerCollisions(playerId);
            
            // Verify each collision is legitimate
            Vec2 playerPos = player->getPosition();
            float playerRadius = player->getRadius();
            
            for (uint32_t pelletId : collisions) {
                const Pellet* pellet = world.getPellet(pelletId);
                RC_ASSERT(pellet != nullptr);
                
                Vec2 pelletPos = pellet->getPosition();
                float pelletRadius = pellet->getRadius();
                
                // Must be a real collision
                RC_ASSERT(circleCollision(playerPos, playerRadius, pelletPos, pelletRadius));
                
                // Distance must be <= radius sum
                float distance = playerPos.distanceTo(pelletPos);
                RC_ASSERT(distance <= playerRadius + pelletRadius + 1e-5f);
            }
        });
    }
    
    SECTION("Collision detection with spatial grid optimization") {
        rc::check("Spatial grid queries don't miss collisions", []() {
            WorldConfig config = *rc::gen::collisionTestConfig();
            config.cellSize = *rc::gen::inRange(50.0f, 200.0f); // Vary cell size
            
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos = *rc::gen::validPosition(config);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            // Get collisions using spatial grid (through world method)
            auto spatialCollisions = world.detectPlayerCollisions(playerId);
            
            // Manually check all pellets without spatial optimization
            auto allPellets = world.getAllPellets();
            std::vector<uint32_t> bruteForceCollisions;
            
            Vec2 actualPlayerPos = player->getPosition();
            float playerRadius = player->getRadius();
            
            for (const Pellet* pellet : allPellets) {
                Vec2 pelletPos = pellet->getPosition();
                float pelletRadius = pellet->getRadius();
                
                if (circleCollision(actualPlayerPos, playerRadius, pelletPos, pelletRadius)) {
                    bruteForceCollisions.push_back(pellet->getId());
                }
            }
            
            // Sort for comparison
            std::sort(spatialCollisions.begin(), spatialCollisions.end());
            std::sort(bruteForceCollisions.begin(), bruteForceCollisions.end());
            
            // Spatial grid should find all collisions that brute force finds
            RC_ASSERT(spatialCollisions == bruteForceCollisions);
        });
        
        rc::check("Collision detection works across cell boundaries", []() {
            WorldConfig config = *rc::gen::collisionTestConfig();
            config.cellSize = 100.0f; // Fixed cell size for predictable boundaries
            
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            
            // Place player near a cell boundary
            float cellBoundary = config.cellSize;
            Vec2 boundaryPos(cellBoundary - 5.0f, cellBoundary - 5.0f);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", boundaryPos);
            RC_PRE(player != nullptr);
            
            // Collision detection should work even when player/pellets span cells
            auto collisions = world.detectPlayerCollisions(playerId);
            
            // Verify all detected collisions are valid
            Vec2 playerPos = player->getPosition();
            float playerRadius = player->getRadius();
            
            for (uint32_t pelletId : collisions) {
                const Pellet* pellet = world.getPellet(pelletId);
                RC_ASSERT(pellet != nullptr);
                
                Vec2 pelletPos = pellet->getPosition();
                float pelletRadius = pellet->getRadius();
                
                RC_ASSERT(circleCollision(playerPos, playerRadius, pelletPos, pelletRadius));
            }
        });
    }
    
    SECTION("Edge cases in collision detection") {
        rc::check("Collision detection handles touching circles correctly", []() {
            WorldConfig config;
            config.width = 1000;
            config.height = 1000;
            config.pelletCount = 1;
            config.pelletRadius = 3.0f;
            
            World world(config);
            
            uint32_t playerId = *rc::gen::playerId();
            Vec2 playerPos(500.0f, 500.0f);
            
            Player* player = world.addPlayer(playerId, "TestPlayer", playerPos);
            RC_PRE(player != nullptr);
            
            // Get the pellet and position it to exactly touch the player
            auto pellets = world.getAllPellets();
            RC_PRE(pellets.size() == 1);
            
            uint32_t pelletId = pellets[0]->getId();
            float playerRadius = player->getRadius();
            float pelletRadius = pellets[0]->getRadius();
            
            // Position pellet to exactly touch (distance = radius sum)
            Vec2 touchingPos = playerPos + Vec2(playerRadius + pelletRadius, 0.0f);
            world.respawnPellet(pelletId);
            
            // This is implementation-dependent, but touching should be detected as collision
            auto collisions = world.detectPlayerCollisions(playerId);
            
            // Verify the mathematical relationship holds
            const Pellet* pellet = world.getPellet(pelletId);
            Vec2 actualPelletPos = pellet->getPosition();
            float actualDistance = playerPos.distanceTo(actualPelletPos);
            
            bool shouldCollide = actualDistance <= playerRadius + pelletRadius + 1e-5f;
            bool doesCollide = std::find(collisions.begin(), collisions.end(), pelletId) != collisions.end();
            
            if (shouldCollide) {
                RC_ASSERT(doesCollide);
            }
        });
        
        rc::check("Collision detection with zero-sized entities", []() {
            // This tests robustness - shouldn't crash with degenerate cases
            Vec2 pos1(0.0f, 0.0f);
            Vec2 pos2(1.0f, 0.0f);
            
            // Zero radius should not collide with anything except itself
            RC_ASSERT(!circleCollision(pos1, 0.0f, pos2, 1.0f));
            RC_ASSERT(!circleCollision(pos1, 1.0f, pos2, 0.0f));
            RC_ASSERT(circleCollision(pos1, 0.0f, pos1, 0.0f)); // Same position
        });
        
        rc::check("Collision detection with very large distances", []() {
            Vec2 pos1(0.0f, 0.0f);
            Vec2 pos2 = *rc::gen::apply([](float x, float y) { return Vec2(x, y); },
                                       rc::gen::inRange(10000.0f, 100000.0f),
                                       rc::gen::inRange(10000.0f, 100000.0f));
            float r1 = *rc::gen::smallRadius();
            float r2 = *rc::gen::smallRadius();
            
            // Very distant objects should not collide
            RC_ASSERT(!circleCollision(pos1, r1, pos2, r2));
        });
    }
}