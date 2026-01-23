/**
 * @file test_spatial_grid.cpp
 * @brief Unit tests for the SpatialGrid class
 * 
 * Tests the spatial partitioning system functionality including
 * insertion, removal, updates, and area queries.
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "../src/spatial/grid/spatial_grid.hpp"
#include "../src/core/entities/entity.hpp"
#include <memory>
#include <vector>

using namespace agar;

// Test fixture for SpatialGrid tests
class SpatialGridTestFixture {
public:
    SpatialGridTestFixture() 
        : grid(100.0f, Vec2(0.0f, 0.0f), Vec2(1000.0f, 1000.0f)) {
        
        // Create test entities
        player1 = std::make_unique<Player>(1, Vec2(100.0f, 100.0f));
        player2 = std::make_unique<Player>(2, Vec2(500.0f, 500.0f));
        pellet1 = std::make_unique<Pellet>(3, Vec2(150.0f, 150.0f));
        pellet2 = std::make_unique<Pellet>(4, Vec2(550.0f, 550.0f));
    }
    
    SpatialGrid grid;
    std::unique_ptr<Player> player1;
    std::unique_ptr<Player> player2;
    std::unique_ptr<Pellet> pellet1;
    std::unique_ptr<Pellet> pellet2;
};

TEST_CASE_METHOD(SpatialGridTestFixture, "SpatialGrid Construction", "[spatial_grid]") {
    SECTION("Valid construction parameters") {
        SpatialGrid testGrid(50.0f, Vec2(0.0f, 0.0f), Vec2(500.0f, 500.0f));
        
        REQUIRE(testGrid.getCellSize() == 50.0f);
        auto bounds = testGrid.getWorldBounds();
        REQUIRE(bounds.first == Vec2(0.0f, 0.0f));
        REQUIRE(bounds.second == Vec2(500.0f, 500.0f));
        
        auto dimensions = testGrid.getGridDimensions();
        REQUIRE(dimensions.first == 10); // 500/50 = 10
        REQUIRE(dimensions.second == 10);
    }
    
    SECTION("Invalid construction parameters are corrected") {
        // Invalid cell size
        SpatialGrid testGrid1(-10.0f, Vec2(0.0f, 0.0f), Vec2(500.0f, 500.0f));
        REQUIRE(testGrid1.getCellSize() == 100.0f); // Default value
        
        // Invalid world bounds
        SpatialGrid testGrid2(50.0f, Vec2(100.0f, 100.0f), Vec2(50.0f, 50.0f));
        auto bounds = testGrid2.getWorldBounds();
        REQUIRE(bounds.first == Vec2(0.0f, 0.0f)); // Default values
        REQUIRE(bounds.second == Vec2(3000.0f, 3000.0f));
    }
}

TEST_CASE_METHOD(SpatialGridTestFixture, "Entity Insertion and Removal", "[spatial_grid]") {
    SECTION("Insert entities") {
        grid.insert(player1.get());
        grid.insert(pellet1.get());
        
        REQUIRE(grid.getEntityCount() == 2);
        
        // Check entities are in correct cells
        auto player1Cell = grid.getEntityCell(player1->getId());
        auto pellet1Cell = grid.getEntityCell(pellet1->getId());
        
        REQUIRE(player1Cell.first == 1); // 100/100 = 1
        REQUIRE(player1Cell.second == 1);
        REQUIRE(pellet1Cell.first == 1); // 150/100 = 1
        REQUIRE(pellet1Cell.second == 1);
    }
    
    SECTION("Remove entities") {
        grid.insert(player1.get());
        grid.insert(pellet1.get());
        
        REQUIRE(grid.getEntityCount() == 2);
        
        grid.remove(player1->getId());
        REQUIRE(grid.getEntityCount() == 1);
        
        auto player1Cell = grid.getEntityCell(player1->getId());
        REQUIRE(player1Cell.first == -1); // Not found
        REQUIRE(player1Cell.second == -1);
    }
    
    SECTION("Insert null entity") {
        grid.insert(nullptr);
        REQUIRE(grid.getEntityCount() == 0);
    }
    
    SECTION("Remove non-existent entity") {
        grid.remove(999); // Non-existent ID
        REQUIRE(grid.getEntityCount() == 0);
    }
}

TEST_CASE_METHOD(SpatialGridTestFixture, "Entity Updates", "[spatial_grid]") {
    SECTION("Update entity position within same cell") {
        grid.insert(player1.get());
        
        Vec2 oldPos = player1->getPosition();
        Vec2 newPos(120.0f, 120.0f); // Still in cell (1,1)
        player1->setPosition(newPos);
        
        grid.update(player1.get(), oldPos, newPos);
        
        auto cellPos = grid.getEntityCell(player1->getId());
        REQUIRE(cellPos.first == 1);
        REQUIRE(cellPos.second == 1);
    }
    
    SECTION("Update entity position to different cell") {
        grid.insert(player1.get());
        
        Vec2 oldPos = player1->getPosition();
        Vec2 newPos(250.0f, 250.0f); // Move to cell (2,2)
        player1->setPosition(newPos);
        
        grid.update(player1.get(), oldPos, newPos);
        
        auto cellPos = grid.getEntityCell(player1->getId());
        REQUIRE(cellPos.first == 2);
        REQUIRE(cellPos.second == 2);
    }
    
    SECTION("Update non-existent entity inserts it") {
        Vec2 oldPos(0.0f, 0.0f);
        Vec2 newPos = player1->getPosition();
        
        grid.update(player1.get(), oldPos, newPos);
        
        REQUIRE(grid.getEntityCount() == 1);
        auto cellPos = grid.getEntityCell(player1->getId());
        REQUIRE(cellPos.first == 1);
        REQUIRE(cellPos.second == 1);
    }
}

TEST_CASE_METHOD(SpatialGridTestFixture, "Cell Queries", "[spatial_grid]") {
    SECTION("Query specific cell") {
        grid.insert(player1.get());
        grid.insert(pellet1.get());
        grid.insert(player2.get());
        
        // Query cell (1,1) - should contain player1 and pellet1
        auto entities = grid.queryCell(1, 1);
        REQUIRE(entities.size() == 2);
        
        // Check that both entities are present
        bool foundPlayer1 = false, foundPellet1 = false;
        for (Entity* entity : entities) {
            if (entity->getId() == player1->getId()) foundPlayer1 = true;
            if (entity->getId() == pellet1->getId()) foundPellet1 = true;
        }
        REQUIRE(foundPlayer1);
        REQUIRE(foundPellet1);
    }
    
    SECTION("Query empty cell") {
        auto entities = grid.queryCell(9, 9); // Empty cell
        REQUIRE(entities.empty());
    }
    
    SECTION("Query invalid cell") {
        auto entities = grid.queryCell(-1, -1); // Invalid coordinates
        REQUIRE(entities.empty());
        
        entities = grid.queryCell(100, 100); // Out of bounds
        REQUIRE(entities.empty());
    }
}

TEST_CASE_METHOD(SpatialGridTestFixture, "Area Queries", "[spatial_grid]") {
    SECTION("Query area containing entities") {
        grid.insert(player1.get());
        grid.insert(pellet1.get());
        grid.insert(player2.get());
        grid.insert(pellet2.get());
        
        // Query area around player1 position
        auto entities = grid.queryArea(Vec2(100.0f, 100.0f), 100.0f);
        
        // Should find player1 and pellet1 (both at ~(100,100) and ~(150,150))
        REQUIRE(entities.size() >= 2);
        
        bool foundPlayer1 = false, foundPellet1 = false;
        for (Entity* entity : entities) {
            if (entity->getId() == player1->getId()) foundPlayer1 = true;
            if (entity->getId() == pellet1->getId()) foundPellet1 = true;
        }
        REQUIRE(foundPlayer1);
        REQUIRE(foundPellet1);
    }
    
    SECTION("Query area with no entities") {
        grid.insert(player1.get());
        
        // Query far away area
        auto entities = grid.queryArea(Vec2(800.0f, 800.0f), 50.0f);
        REQUIRE(entities.empty());
    }
    
    SECTION("Query with zero radius") {
        grid.insert(player1.get());
        
        auto entities = grid.queryArea(Vec2(100.0f, 100.0f), 0.0f);
        REQUIRE(entities.empty());
    }
    
    SECTION("Query with negative radius") {
        grid.insert(player1.get());
        
        auto entities = grid.queryArea(Vec2(100.0f, 100.0f), -10.0f);
        REQUIRE(entities.empty());
    }
}

TEST_CASE_METHOD(SpatialGridTestFixture, "Grid Management", "[spatial_grid]") {
    SECTION("Clear grid") {
        grid.insert(player1.get());
        grid.insert(pellet1.get());
        
        REQUIRE(grid.getEntityCount() == 2);
        
        grid.clear();
        
        REQUIRE(grid.getEntityCount() == 0);
        auto entities = grid.getAllEntities();
        REQUIRE(entities.empty());
    }
    
    SECTION("Get all entities") {
        grid.insert(player1.get());
        grid.insert(pellet1.get());
        grid.insert(player2.get());
        
        auto entities = grid.getAllEntities();
        REQUIRE(entities.size() == 3);
        
        // Verify all entities are present
        std::vector<uint32_t> foundIds;
        for (Entity* entity : entities) {
            foundIds.push_back(entity->getId());
        }
        
        REQUIRE(std::find(foundIds.begin(), foundIds.end(), player1->getId()) != foundIds.end());
        REQUIRE(std::find(foundIds.begin(), foundIds.end(), pellet1->getId()) != foundIds.end());
        REQUIRE(std::find(foundIds.begin(), foundIds.end(), player2->getId()) != foundIds.end());
    }
}

TEST_CASE_METHOD(SpatialGridTestFixture, "Boundary Conditions", "[spatial_grid]") {
    SECTION("Entity at world boundaries") {
        auto boundaryPlayer = std::make_unique<Player>(100, Vec2(0.0f, 0.0f));
        grid.insert(boundaryPlayer.get());
        
        auto cellPos = grid.getEntityCell(boundaryPlayer->getId());
        REQUIRE(cellPos.first == 0);
        REQUIRE(cellPos.second == 0);
        
        // Test entity at max boundary
        auto maxBoundaryPlayer = std::make_unique<Player>(101, Vec2(999.9f, 999.9f));
        grid.insert(maxBoundaryPlayer.get());
        
        auto maxCellPos = grid.getEntityCell(maxBoundaryPlayer->getId());
        auto dimensions = grid.getGridDimensions();
        REQUIRE(maxCellPos.first == dimensions.first - 1);
        REQUIRE(maxCellPos.second == dimensions.second - 1);
    }
    
    SECTION("Entity outside world boundaries") {
        auto outsidePlayer = std::make_unique<Player>(102, Vec2(-100.0f, -100.0f));
        grid.insert(outsidePlayer.get());
        
        // Should be clamped to cell (0,0)
        auto cellPos = grid.getEntityCell(outsidePlayer->getId());
        REQUIRE(cellPos.first == 0);
        REQUIRE(cellPos.second == 0);
    }
}

TEST_CASE_METHOD(SpatialGridTestFixture, "Performance Characteristics", "[spatial_grid]") {
    SECTION("Large number of entities") {
        const int numEntities = 1000;
        std::vector<std::unique_ptr<Pellet>> pellets;
        
        // Insert many entities
        for (int i = 0; i < numEntities; ++i) {
            float x = static_cast<float>(i % 100) * 10.0f;
            float y = static_cast<float>(i / 100) * 10.0f;
            pellets.push_back(std::make_unique<Pellet>(1000 + i, Vec2(x, y)));
            grid.insert(pellets.back().get());
        }
        
        REQUIRE(grid.getEntityCount() == numEntities);
        
        // Test area query performance
        auto entities = grid.queryArea(Vec2(500.0f, 500.0f), 100.0f);
        
        // Should find entities efficiently without checking all 1000
        REQUIRE(entities.size() > 0);
        REQUIRE(entities.size() < numEntities); // Should be much less than total
    }
}

TEST_CASE("SpatialGrid Debug Information", "[spatial_grid]") {
    SpatialGrid grid(100.0f, Vec2(0.0f, 0.0f), Vec2(500.0f, 500.0f));
    
    auto player = std::make_unique<Player>(1, Vec2(100.0f, 100.0f));
    grid.insert(player.get());
    
    std::string debugInfo = grid.getDebugInfo();
    
    // Check that debug info contains expected information
    REQUIRE(debugInfo.find("Grid Size:") != std::string::npos);
    REQUIRE(debugInfo.find("Cell Size:") != std::string::npos);
    REQUIRE(debugInfo.find("Total Entities:") != std::string::npos);
    REQUIRE(debugInfo.find("1") != std::string::npos); // Should show 1 entity
}