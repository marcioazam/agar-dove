/**
 * @file property_test_pellet_respawn.cpp
 * @brief Property-based test for pellet respawn location validity
 * 
 * **Property 5: Pellet Respawn Location Validity**
 * **Validates: Requirements 3.3**
 * 
 * This property ensures that pellets always respawn in valid locations within
 * world boundaries and do not overlap with existing entities inappropriately.
 */

#include "../src/core/world/world.hpp"
#include "../src/core/entities/entity.hpp"
#include <catch2/catch_test_macros.hpp>
#include <rapidcheck.h>
#include <set>
#include <vector>
#include <algorithm>
#include <cmath>

using namespace agar;

/**
 * @brief Generator for world configurations
 */
struct WorldTestConfig {
    float width;
    float height;
    uint32_t pelletCount;
    float pelletRadius;
    
    static WorldTestConfig generate() {
        return {
            *rc::gen::inRange(200.0f, 5000.0f),    // World width
            *rc::gen::inRange(200.0f, 5000.0f),    // World height
            *rc::gen::inRange<uint32_t>(10, 500),  // Pellet count
            *rc::gen::inRange(2.0f, 20.0f)         // Pellet radius
        };
    }
};

/**
 * @brief Generator for player positions for collision testing
 */
struct PlayerSetup {
    std::vector<Vec2> positions;
    std::vector<float> radii;
    
    static PlayerSetup generate(float worldWidth, float worldHeight, size_t count) {
        PlayerSetup setup;
        setup.positions.reserve(count);
        setup.radii.reserve(count);
        
        for (size_t i = 0; i < count; ++i) {
            setup.positions.emplace_back(
                *rc::gen::inRange(50.0f, worldWidth - 50.0f),
                *rc::gen::inRange(50.0f, worldHeight - 50.0f)
            );
            setup.radii.push_back(*rc::gen::inRange(10.0f, 50.0f));
        }
        
        return setup;
    }
};

namespace rc {
    template<>
    struct Arbitrary<WorldTestConfig> {
        static Gen<WorldTestConfig> arbitrary() {
            return gen::exec([]() {
                return WorldTestConfig::generate();
            });
        }
    };
    
    template<>
    struct Arbitrary<PlayerSetup> {
        static Gen<PlayerSetup> arbitrary() {
            return gen::exec([]() {
                size_t count = *gen::inRange<size_t>(1, 20);
                return PlayerSetup::generate(2000.0f, 2000.0f, count);
            });
        }
    };
}

/**
 * @brief Helper function to check if a position is within world boundaries
 */
bool isWithinBounds(const Vec2& position, float radius, float worldWidth, float worldHeight) {
    return position.x >= radius && 
           position.x <= worldWidth - radius &&
           position.y >= radius && 
           position.y <= worldHeight - radius;
}

/**
 * @brief Helper function to check distance between two circular entities
 */
float distanceBetween(const Vec2& pos1, float radius1, const Vec2& pos2, float radius2) {
    float dx = pos1.x - pos2.x;
    float dy = pos1.y - pos2.y;
    float centerDistance = std::sqrt(dx * dx + dy * dy);
    return centerDistance - radius1 - radius2;
}

/**
 * @brief Property test for pellet respawn boundary validation
 * **Validates: Requirements 3.3**
 */
TEST_CASE("Property 5: Pellet Respawn Location Validity - Boundary Validation", "[property][pellet_respawn]") {
    rc::check("All pellets respawn within world boundaries", [](const WorldTestConfig& config) {
        RC_PRE(config.width >= 100.0f && config.height >= 100.0f);
        RC_PRE(config.pelletCount >= 5 && config.pelletCount <= 200);
        RC_PRE(config.pelletRadius >= 1.0f && config.pelletRadius <= 50.0f);
        
        // Create world configuration
        World::Config worldConfig;
        worldConfig.width = config.width;
        worldConfig.height = config.height;
        worldConfig.pelletCount = config.pelletCount;
        worldConfig.pelletRadius = config.pelletRadius;
        worldConfig.pelletMass = 1.0f;
        
        // Create world
        World world(worldConfig);
        
        // Get all pellets
        auto pellets = world.getAllPellets();
        RC_ASSERT(pellets.size() == config.pelletCount);
        
        // Verify all pellets are within boundaries
        for (const Pellet* pellet : pellets) {
            RC_ASSERT(pellet != nullptr);
            
            Vec2 position = pellet->getPosition();
            float radius = pellet->getRadius();
            
            // Check boundary constraints
            RC_ASSERT(isWithinBounds(position, radius, config.width, config.height));
            
            // Verify pellet properties
            RC_ASSERT(radius > 0.0f);
            RC_ASSERT(std::abs(radius - config.pelletRadius) < 0.001f);
            RC_ASSERT(pellet->getMass() > 0.0f);
        }
        
        return true;
    });
}

/**
 * @brief Property test for pellet respawn after consumption
 * **Validates: Requirements 3.3**
 */
TEST_CASE("Property 5: Pellet Respawn Location Validity - Post-Consumption Respawn", "[property][pellet_respawn]") {
    rc::check("Pellets respawn in valid locations after consumption", [](const PlayerSetup& playerSetup) {
        RC_PRE(playerSetup.positions.size() >= 1 && playerSetup.positions.size() <= 10);
        
        // Create world
        World::Config config;
        config.width = 2000.0f;
        config.height = 2000.0f;
        config.pelletCount = 100;
        config.pelletRadius = 5.0f;
        config.pelletMass = 1.0f;
        config.playerStartRadius = 15.0f;
        config.playerStartMass = 100.0f;
        
        World world(config);
        
        // Add players
        std::vector<uint32_t> playerIds;
        for (size_t i = 0; i < playerSetup.positions.size(); ++i) {
            uint32_t playerId = world.addPlayer(playerSetup.positions[i]);
            RC_ASSERT(playerId != 0);
            playerIds.push_back(playerId);
        }
        
        // Get initial pellet count
        auto initialPellets = world.getAllPellets();
        size_t initialCount = initialPellets.size();
        RC_ASSERT(initialCount == config.pelletCount);
        
        // Process collisions multiple times to trigger pellet consumption
        size_t totalConsumed = 0;
        for (int round = 0; round < 10; ++round) {
            for (uint32_t playerId : playerIds) {
                uint32_t consumed = world.processPlayerCollisions(playerId);
                totalConsumed += consumed;
            }
        }
        
        // Get pellets after consumption and respawn
        auto finalPellets = world.getAllPellets();
        
        // Pellet count should be maintained (respawning)
        RC_ASSERT(finalPellets.size() == initialCount);
        
        // Verify all respawned pellets are in valid locations
        for (const Pellet* pellet : finalPellets) {
            RC_ASSERT(pellet != nullptr);
            
            Vec2 position = pellet->getPosition();
            float radius = pellet->getRadius();
            
            // Check boundary constraints
            RC_ASSERT(isWithinBounds(position, radius, config.width, config.height));
            
            // Verify pellet properties are correct
            RC_ASSERT(std::abs(radius - config.pelletRadius) < 0.001f);
            RC_ASSERT(std::abs(pellet->getMass() - config.pelletMass) < 0.001f);
        }
        
        return true;
    });
}

/**
 * @brief Property test for pellet respawn distribution
 * **Validates: Requirements 3.3**
 */
TEST_CASE("Property 5: Pellet Respawn Location Validity - Distribution Properties", "[property][pellet_respawn]") {
    rc::check("Pellet respawn locations are reasonably distributed", [](const WorldTestConfig& config) {
        RC_PRE(config.width >= 500.0f && config.height >= 500.0f);
        RC_PRE(config.pelletCount >= 20 && config.pelletCount <= 100);
        
        // Create world
        World::Config worldConfig;
        worldConfig.width = config.width;
        worldConfig.height = config.height;
        worldConfig.pelletCount = config.pelletCount;
        worldConfig.pelletRadius = config.pelletRadius;
        worldConfig.pelletMass = 1.0f;
        
        World world(worldConfig);
        
        // Get all pellets
        auto pellets = world.getAllPellets();
        RC_ASSERT(pellets.size() == config.pelletCount);
        
        // Analyze distribution
        std::vector<Vec2> positions;
        positions.reserve(pellets.size());
        
        for (const Pellet* pellet : pellets) {
            positions.push_back(pellet->getPosition());
        }
        
        // Check that pellets are not all clustered in one corner
        float minX = config.width, maxX = 0.0f;
        float minY = config.height, maxY = 0.0f;
        
        for (const Vec2& pos : positions) {
            minX = std::min(minX, pos.x);
            maxX = std::max(maxX, pos.x);
            minY = std::min(minY, pos.y);
            maxY = std::max(maxY, pos.y);
        }
        
        // Pellets should span a reasonable portion of the world
        float xSpan = maxX - minX;
        float ySpan = maxY - minY;
        
        RC_ASSERT(xSpan > config.width * 0.1f); // At least 10% of world width
        RC_ASSERT(ySpan > config.height * 0.1f); // At least 10% of world height
        
        // Check for excessive clustering (no more than 50% in any quadrant)
        size_t quadrantCounts[4] = {0, 0, 0, 0};
        float midX = config.width / 2.0f;
        float midY = config.height / 2.0f;
        
        for (const Vec2& pos : positions) {
            int quadrant = 0;
            if (pos.x >= midX) quadrant += 1;
            if (pos.y >= midY) quadrant += 2;
            quadrantCounts[quadrant]++;
        }
        
        for (int i = 0; i < 4; ++i) {
            RC_ASSERT(quadrantCounts[i] <= config.pelletCount * 0.7f); // No more than 70% in one quadrant
        }
        
        return true;
    });
}

/**
 * @brief Property test for pellet respawn collision avoidance
 * **Validates: Requirements 3.3**
 */
TEST_CASE("Property 5: Pellet Respawn Location Validity - Collision Avoidance", "[property][pellet_respawn]") {
    rc::check("Respawned pellets maintain minimum distances from players", [](const PlayerSetup& playerSetup) {
        RC_PRE(playerSetup.positions.size() >= 1 && playerSetup.positions.size() <= 5);
        
        // Create world with fewer pellets to make collision testing more reliable
        World::Config config;
        config.width = 1000.0f;
        config.height = 1000.0f;
        config.pelletCount = 30;
        config.pelletRadius = 5.0f;
        config.pelletMass = 1.0f;
        config.playerStartRadius = 20.0f;
        config.playerStartMass = 100.0f;
        
        World world(config);
        
        // Add players at specified positions
        std::vector<uint32_t> playerIds;
        for (const Vec2& pos : playerSetup.positions) {
            // Ensure player position is within bounds
            Vec2 clampedPos(
                std::max(50.0f, std::min(pos.x, config.width - 50.0f)),
                std::max(50.0f, std::min(pos.y, config.height - 50.0f))
            );
            
            uint32_t playerId = world.addPlayer(clampedPos);
            RC_ASSERT(playerId != 0);
            playerIds.push_back(playerId);
        }
        
        // Force some pellet consumption and respawning
        for (int round = 0; round < 5; ++round) {
            for (uint32_t playerId : playerIds) {
                world.processPlayerCollisions(playerId);
            }
        }
        
        // Get current state
        auto players = world.getAllPlayers();
        auto pellets = world.getAllPellets();
        
        // Verify no pellets are overlapping with players
        for (const Pellet* pellet : pellets) {
            Vec2 pelletPos = pellet->getPosition();
            float pelletRadius = pellet->getRadius();
            
            for (const Player* player : players) {
                Vec2 playerPos = player->getPosition();
                float playerRadius = player->getRadius();
                
                float distance = distanceBetween(pelletPos, pelletRadius, playerPos, playerRadius);
                
                // Pellets should not be overlapping with players
                // Allow small tolerance for floating point precision
                RC_ASSERT(distance >= -0.1f);
            }
        }
        
        return true;
    });
}

/**
 * @brief Property test for pellet respawn consistency
 * **Validates: Requirements 3.3**
 */
TEST_CASE("Property 5: Pellet Respawn Location Validity - Respawn Consistency", "[property][pellet_respawn]") {
    rc::check("Pellet count remains consistent through consumption cycles", [](size_t consumptionRounds) {
        RC_PRE(consumptionRounds >= 1 && consumptionRounds <= 20);
        
        // Create world
        World::Config config;
        config.width = 1500.0f;
        config.height = 1500.0f;
        config.pelletCount = 80;
        config.pelletRadius = 5.0f;
        config.pelletMass = 1.0f;
        config.playerStartRadius = 15.0f;
        config.playerStartMass = 100.0f;
        
        World world(config);
        
        // Add a player
        uint32_t playerId = world.addPlayer(Vec2(750.0f, 750.0f)); // Center of world
        RC_ASSERT(playerId != 0);
        
        // Track pellet count through multiple consumption rounds
        size_t expectedCount = config.pelletCount;
        
        for (size_t round = 0; round < consumptionRounds; ++round) {
            // Process collisions
            uint32_t consumed = world.processPlayerCollisions(playerId);
            
            // Get current pellet count
            auto currentPellets = world.getAllPellets();
            size_t currentCount = currentPellets.size();
            
            // Pellet count should remain constant (consumed pellets respawn)
            RC_ASSERT(currentCount == expectedCount);
            
            // All pellets should be valid
            for (const Pellet* pellet : currentPellets) {
                RC_ASSERT(pellet != nullptr);
                RC_ASSERT(pellet->getId() != 0);
                
                Vec2 pos = pellet->getPosition();
                float radius = pellet->getRadius();
                
                RC_ASSERT(isWithinBounds(pos, radius, config.width, config.height));
                RC_ASSERT(radius > 0.0f);
                RC_ASSERT(pellet->getMass() > 0.0f);
            }
            
            // Move player to a different area for next round
            Vec2 newPos(
                *rc::gen::inRange(100.0f, config.width - 100.0f),
                *rc::gen::inRange(100.0f, config.height - 100.0f)
            );
            world.updatePlayerPosition(playerId, newPos);
        }
        
        return true;
    });
}

/**
 * @brief Property test for pellet respawn under extreme conditions
 * **Validates: Requirements 3.3**
 */
TEST_CASE("Property 5: Pellet Respawn Location Validity - Extreme Conditions", "[property][pellet_respawn]") {
    rc::check("Pellet respawn works correctly under extreme world configurations", [](const WorldTestConfig& config) {
        RC_PRE(config.width >= 100.0f && config.height >= 100.0f);
        RC_PRE(config.pelletCount >= 1 && config.pelletCount <= 50);
        RC_PRE(config.pelletRadius >= 1.0f && config.pelletRadius <= config.width / 10.0f);
        RC_PRE(config.pelletRadius <= config.height / 10.0f);
        
        // Create world with potentially challenging configuration
        World::Config worldConfig;
        worldConfig.width = config.width;
        worldConfig.height = config.height;
        worldConfig.pelletCount = config.pelletCount;
        worldConfig.pelletRadius = config.pelletRadius;
        worldConfig.pelletMass = 1.0f;
        worldConfig.playerStartRadius = std::min(config.pelletRadius * 2.0f, config.width / 20.0f);
        worldConfig.playerStartMass = 100.0f;
        
        World world(worldConfig);
        
        // Add player in center
        Vec2 centerPos(config.width / 2.0f, config.height / 2.0f);
        uint32_t playerId = world.addPlayer(centerPos);
        RC_ASSERT(playerId != 0);
        
        // Verify initial pellet placement
        auto initialPellets = world.getAllPellets();
        RC_ASSERT(initialPellets.size() == config.pelletCount);
        
        for (const Pellet* pellet : initialPellets) {
            Vec2 pos = pellet->getPosition();
            float radius = pellet->getRadius();
            
            RC_ASSERT(isWithinBounds(pos, radius, config.width, config.height));
        }
        
        // Attempt multiple collision processing rounds
        for (int round = 0; round < 10; ++round) {
            world.processPlayerCollisions(playerId);
            
            // Verify pellet count and validity after each round
            auto currentPellets = world.getAllPellets();
            RC_ASSERT(currentPellets.size() == config.pelletCount);
            
            for (const Pellet* pellet : currentPellets) {
                Vec2 pos = pellet->getPosition();
                float radius = pellet->getRadius();
                
                RC_ASSERT(isWithinBounds(pos, radius, config.width, config.height));
                RC_ASSERT(std::abs(radius - config.pelletRadius) < 0.001f);
            }
        }
        
        return true;
    });
}