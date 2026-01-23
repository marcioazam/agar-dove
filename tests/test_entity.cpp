/**
 * @file test_entity.cpp
 * @brief Unit tests for Entity base class and derived types
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "../src/core/entities/entity.hpp"
#include <cmath>
#include <limits>

using namespace agar;
using Catch::Approx;

TEST_CASE("Player entity creation and basic properties", "[entity][player]") {
    SECTION("Default player creation") {
        Player player(1, Vec2(100.0f, 200.0f));
        
        REQUIRE(player.getId() == 1);
        REQUIRE(player.getPosition().x == Approx(100.0f));
        REQUIRE(player.getPosition().y == Approx(200.0f));
        REQUIRE(player.getType() == EntityType::PLAYER);
        REQUIRE(player.getMass() == Approx(10.0f));
        REQUIRE(player.getRadius() > 0.0f);
        REQUIRE(player.getVelocity().x == Approx(0.0f));
        REQUIRE(player.getVelocity().y == Approx(0.0f));
        REQUIRE(player.getLastInputSeq() == 0);
    }
    
    SECTION("Player with custom initial mass") {
        Player player(2, Vec2(0.0f, 0.0f), 25.0f);
        
        REQUIRE(player.getMass() == Approx(25.0f));
        REQUIRE(player.getRadius() > 0.0f);
        
        // Radius should be calculated from mass using area-based scaling
        float expectedRadius = std::sqrt(25.0f / 3.14159f) * 2.0f;
        REQUIRE(player.getRadius() == Approx(expectedRadius).epsilon(0.01f));
    }
    
    SECTION("Player with invalid initial mass") {
        Player player(3, Vec2(0.0f, 0.0f), -5.0f);
        
        // Should default to 10.0f for invalid mass
        REQUIRE(player.getMass() == Approx(10.0f));
    }
    
    SECTION("Player with invalid position") {
        Player player(4, Vec2(std::numeric_limits<float>::quiet_NaN(), 100.0f));
        
        // Should default to (0, 0) for invalid position
        REQUIRE(player.getPosition().x == Approx(0.0f));
        REQUIRE(player.getPosition().y == Approx(0.0f));
    }
}

TEST_CASE("Player mass and radius calculations", "[entity][player][mass]") {
    Player player(1, Vec2(0.0f, 0.0f), 10.0f);
    
    SECTION("Adding mass increases radius") {
        float initialRadius = player.getRadius();
        player.addMass(5.0f);
        
        REQUIRE(player.getMass() == Approx(15.0f));
        REQUIRE(player.getRadius() > initialRadius);
    }
    
    SECTION("Adding zero or negative mass has no effect") {
        float initialMass = player.getMass();
        float initialRadius = player.getRadius();
        
        player.addMass(0.0f);
        REQUIRE(player.getMass() == Approx(initialMass));
        REQUIRE(player.getRadius() == Approx(initialRadius));
        
        player.addMass(-5.0f);
        REQUIRE(player.getMass() == Approx(initialMass));
        REQUIRE(player.getRadius() == Approx(initialRadius));
    }
    
    SECTION("Mass-radius relationship follows area-based scaling") {
        // Test that radius scales with square root of mass
        Player player1(1, Vec2(0.0f, 0.0f), 4.0f);
        Player player2(2, Vec2(0.0f, 0.0f), 16.0f);
        
        // Player2 has 4x the mass, so should have 2x the radius
        float ratio = player2.getRadius() / player1.getRadius();
        REQUIRE(ratio == Approx(2.0f).epsilon(0.01f));
    }
}

TEST_CASE("Player speed calculations", "[entity][player][speed]") {
    SECTION("Speed decreases with mass") {
        Player lightPlayer(1, Vec2(0.0f, 0.0f), 10.0f);
        Player heavyPlayer(2, Vec2(0.0f, 0.0f), 40.0f);
        
        float lightSpeed = lightPlayer.getMaxSpeed();
        float heavySpeed = heavyPlayer.getMaxSpeed();
        
        REQUIRE(lightSpeed > heavySpeed);
        
        // Speed should be inversely proportional to square root of mass
        float expectedRatio = std::sqrt(40.0f / 10.0f);
        float actualRatio = lightSpeed / heavySpeed;
        REQUIRE(actualRatio == Approx(expectedRatio).epsilon(0.01f));
    }
    
    SECTION("Custom base speed affects calculations") {
        Player player(1, Vec2(0.0f, 0.0f), 10.0f);
        
        float speed1 = player.getMaxSpeed(100.0f);
        float speed2 = player.getMaxSpeed(200.0f);
        
        REQUIRE(speed2 == Approx(speed1 * 2.0f));
    }
}

TEST_CASE("Player velocity management", "[entity][player][velocity]") {
    Player player(1, Vec2(0.0f, 0.0f), 10.0f);
    
    SECTION("Setting valid velocity within speed limit") {
        Vec2 velocity(50.0f, 0.0f);
        player.setVelocity(velocity);
        
        REQUIRE(player.getVelocity().x == Approx(50.0f));
        REQUIRE(player.getVelocity().y == Approx(0.0f));
    }
    
    SECTION("Velocity is clamped to max speed") {
        float maxSpeed = player.getMaxSpeed();
        Vec2 excessiveVelocity(maxSpeed * 2.0f, 0.0f);
        player.setVelocity(excessiveVelocity);
        
        REQUIRE(player.getVelocity().length() == Approx(maxSpeed).epsilon(0.01f));
        REQUIRE(player.getVelocity().x == Approx(maxSpeed).epsilon(0.01f));
        REQUIRE(player.getVelocity().y == Approx(0.0f));
    }
    
    SECTION("Invalid velocity is reset to zero") {
        Vec2 invalidVelocity(std::numeric_limits<float>::quiet_NaN(), 100.0f);
        player.setVelocity(invalidVelocity);
        
        REQUIRE(player.getVelocity().x == Approx(0.0f));
        REQUIRE(player.getVelocity().y == Approx(0.0f));
    }
}

TEST_CASE("Player position updates", "[entity][player][movement]") {
    Player player(1, Vec2(100.0f, 100.0f), 10.0f);
    Vec2 worldMin(0.0f, 0.0f);
    Vec2 worldMax(200.0f, 200.0f);
    
    SECTION("Normal movement within bounds") {
        player.setVelocity(Vec2(10.0f, 0.0f));
        player.updatePosition(1.0f, worldMin, worldMax);
        
        REQUIRE(player.getPosition().x == Approx(110.0f));
        REQUIRE(player.getPosition().y == Approx(100.0f));
    }
    
    SECTION("Movement is clamped to world boundaries") {
        player.setPosition(Vec2(190.0f, 100.0f));
        player.setVelocity(Vec2(50.0f, 0.0f));
        player.updatePosition(1.0f, worldMin, worldMax);
        
        // Should be clamped to stay within bounds considering radius
        float expectedMaxX = worldMax.x - player.getRadius();
        REQUIRE(player.getPosition().x <= expectedMaxX);
    }
    
    SECTION("Setting invalid position is ignored") {
        Vec2 originalPos = player.getPosition();
        player.setPosition(Vec2(std::numeric_limits<float>::quiet_NaN(), 50.0f));
        
        REQUIRE(player.getPosition().x == Approx(originalPos.x));
        REQUIRE(player.getPosition().y == Approx(originalPos.y));
    }
}

TEST_CASE("Player consumption logic", "[entity][player][consumption]") {
    Player player(1, Vec2(0.0f, 0.0f));
    Pellet pellet(2, Vec2(10.0f, 10.0f));
    Player otherPlayer(3, Vec2(20.0f, 20.0f));
    
    SECTION("Player can consume pellets") {
        REQUIRE(player.canConsume(pellet) == true);
    }
    
    SECTION("Player cannot consume other players") {
        REQUIRE(player.canConsume(otherPlayer) == false);
    }
}

TEST_CASE("Pellet entity creation and properties", "[entity][pellet]") {
    SECTION("Basic pellet creation") {
        Pellet pellet(100, Vec2(50.0f, 75.0f));
        
        REQUIRE(pellet.getId() == 100);
        REQUIRE(pellet.getPosition().x == Approx(50.0f));
        REQUIRE(pellet.getPosition().y == Approx(75.0f));
        REQUIRE(pellet.getType() == EntityType::PELLET);
        REQUIRE(pellet.getRadius() == Approx(3.0f));
        REQUIRE(pellet.getMass() == Approx(1.0f));
    }
    
    SECTION("Pellet with invalid position") {
        Pellet pellet(101, Vec2(std::numeric_limits<float>::infinity(), 50.0f));
        
        // Should default to (0, 0) for invalid position
        REQUIRE(pellet.getPosition().x == Approx(0.0f));
        REQUIRE(pellet.getPosition().y == Approx(0.0f));
    }
    
    SECTION("Pellet position can be updated") {
        Pellet pellet(102, Vec2(0.0f, 0.0f));
        pellet.setPosition(Vec2(100.0f, 200.0f));
        
        REQUIRE(pellet.getPosition().x == Approx(100.0f));
        REQUIRE(pellet.getPosition().y == Approx(200.0f));
    }
    
    SECTION("Setting invalid position is ignored") {
        Pellet pellet(103, Vec2(50.0f, 50.0f));
        Vec2 originalPos = pellet.getPosition();
        
        pellet.setPosition(Vec2(std::numeric_limits<float>::quiet_NaN(), 100.0f));
        
        REQUIRE(pellet.getPosition().x == Approx(originalPos.x));
        REQUIRE(pellet.getPosition().y == Approx(originalPos.y));
    }
    
    SECTION("Static constants are correct") {
        REQUIRE(Pellet::getFixedRadius() == Approx(3.0f));
        REQUIRE(Pellet::getFixedMass() == Approx(1.0f));
    }
}

TEST_CASE("Entity utility functions", "[entity][utilities]") {
    Player player(1, Vec2(0.0f, 0.0f), 10.0f);
    Pellet pellet(2, Vec2(5.0f, 0.0f));
    
    SECTION("Collision detection between entities") {
        // Move pellet close enough to collide
        pellet.setPosition(Vec2(player.getRadius() + pellet.getRadius() - 0.1f, 0.0f));
        REQUIRE(entitiesColliding(player, pellet) == true);
        
        // Move pellet far enough to not collide
        pellet.setPosition(Vec2(player.getRadius() + pellet.getRadius() + 1.0f, 0.0f));
        REQUIRE(entitiesColliding(player, pellet) == false);
    }
    
    SECTION("Distance calculation between entities") {
        pellet.setPosition(Vec2(3.0f, 4.0f));
        float distance = distanceBetweenEntities(player, pellet);
        REQUIRE(distance == Approx(5.0f)); // 3-4-5 triangle
    }
    
    SECTION("Entity bounds checking") {
        Vec2 worldMin(0.0f, 0.0f);
        Vec2 worldMax(100.0f, 100.0f);
        
        player.setPosition(Vec2(50.0f, 50.0f));
        REQUIRE(entityInBounds(player, worldMin, worldMax) == true);
        
        // Move player to edge where it would extend outside bounds
        float radius = player.getRadius();
        player.setPosition(Vec2(radius - 0.1f, 50.0f));
        REQUIRE(entityInBounds(player, worldMin, worldMax) == false);
    }
}

TEST_CASE("Entity ID generation", "[entity][id]") {
    SECTION("Generated IDs are unique and sequential") {
        uint32_t id1 = generateEntityId();
        uint32_t id2 = generateEntityId();
        uint32_t id3 = generateEntityId();
        
        REQUIRE(id1 != id2);
        REQUIRE(id2 != id3);
        REQUIRE(id1 != id3);
        
        // Should be sequential (simple implementation)
        REQUIRE(id2 == id1 + 1);
        REQUIRE(id3 == id2 + 1);
    }
}

TEST_CASE("Entity polymorphism", "[entity][polymorphism]") {
    SECTION("Entities can be used polymorphically") {
        std::unique_ptr<Entity> playerEntity = std::make_unique<Player>(1, Vec2(0.0f, 0.0f));
        std::unique_ptr<Entity> pelletEntity = std::make_unique<Pellet>(2, Vec2(10.0f, 10.0f));
        
        REQUIRE(playerEntity->getType() == EntityType::PLAYER);
        REQUIRE(pelletEntity->getType() == EntityType::PELLET);
        
        REQUIRE(playerEntity->getId() == 1);
        REQUIRE(pelletEntity->getId() == 2);
        
        // Test collision detection through base interface
        REQUIRE(entitiesColliding(*playerEntity, *pelletEntity) == false);
    }
}