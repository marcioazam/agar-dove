/**
 * @file manual_spatial_grid_test.cpp
 * @brief Manual verification program for SpatialGrid functionality
 * 
 * This program provides a simple way to verify SpatialGrid implementation
 * without requiring the full test framework setup.
 */

#include "../src/spatial/grid/spatial_grid.hpp"
#include "../src/core/entities/entity.hpp"
#include <iostream>
#include <memory>
#include <vector>
#include <cassert>

using namespace agar;

void testBasicOperations() {
    std::cout << "Testing basic SpatialGrid operations...\n";
    
    // Create grid: 100x100 cell size, 1000x1000 world
    SpatialGrid grid(100.0f, Vec2(0.0f, 0.0f), Vec2(1000.0f, 1000.0f));
    
    // Verify grid properties
    assert(grid.getCellSize() == 100.0f);
    auto bounds = grid.getWorldBounds();
    assert(bounds.first == Vec2(0.0f, 0.0f));
    assert(bounds.second == Vec2(1000.0f, 1000.0f));
    
    auto dimensions = grid.getGridDimensions();
    assert(dimensions.first == 10); // 1000/100 = 10
    assert(dimensions.second == 10);
    
    std::cout << "✓ Grid construction and properties correct\n";
    
    // Test entity insertion
    auto player1 = std::make_unique<Player>(1, Vec2(150.0f, 150.0f));
    auto pellet1 = std::make_unique<Pellet>(2, Vec2(250.0f, 250.0f));
    
    grid.insert(player1.get());
    grid.insert(pellet1.get());
    
    assert(grid.getEntityCount() == 2);
    std::cout << "✓ Entity insertion works\n";
    
    // Test cell assignment
    auto player1Cell = grid.getEntityCell(player1->getId());
    auto pellet1Cell = grid.getEntityCell(pellet1->getId());
    
    assert(player1Cell.first == 1); // 150/100 = 1
    assert(player1Cell.second == 1);
    assert(pellet1Cell.first == 2); // 250/100 = 2
    assert(pellet1Cell.second == 2);
    
    std::cout << "✓ Cell assignment correct\n";
    
    // Test entity removal
    grid.remove(player1->getId());
    assert(grid.getEntityCount() == 1);
    
    auto removedCell = grid.getEntityCell(player1->getId());
    assert(removedCell.first == -1); // Not found
    assert(removedCell.second == -1);
    
    std::cout << "✓ Entity removal works\n";
}

void testAreaQueries() {
    std::cout << "\nTesting area queries...\n";
    
    SpatialGrid grid(100.0f, Vec2(0.0f, 0.0f), Vec2(1000.0f, 1000.0f));
    
    // Create entities at known positions
    auto player1 = std::make_unique<Player>(1, Vec2(100.0f, 100.0f));
    auto player2 = std::make_unique<Player>(2, Vec2(500.0f, 500.0f));
    auto pellet1 = std::make_unique<Pellet>(3, Vec2(120.0f, 120.0f));
    auto pellet2 = std::make_unique<Pellet>(4, Vec2(520.0f, 520.0f));
    
    grid.insert(player1.get());
    grid.insert(player2.get());
    grid.insert(pellet1.get());
    grid.insert(pellet2.get());
    
    // Query area around player1 (should find player1 and pellet1)
    auto nearPlayer1 = grid.queryArea(Vec2(100.0f, 100.0f), 50.0f);
    
    bool foundPlayer1 = false, foundPellet1 = false;
    for (Entity* entity : nearPlayer1) {
        if (entity->getId() == player1->getId()) foundPlayer1 = true;
        if (entity->getId() == pellet1->getId()) foundPellet1 = true;
    }
    
    assert(foundPlayer1);
    assert(foundPellet1);
    assert(nearPlayer1.size() == 2);
    
    std::cout << "✓ Area query finds correct entities\n";
    
    // Query empty area
    auto emptyArea = grid.queryArea(Vec2(800.0f, 800.0f), 50.0f);
    assert(emptyArea.empty());
    
    std::cout << "✓ Empty area query works\n";
}

void testEntityUpdates() {
    std::cout << "\nTesting entity updates...\n";
    
    SpatialGrid grid(100.0f, Vec2(0.0f, 0.0f), Vec2(1000.0f, 1000.0f));
    
    auto player = std::make_unique<Player>(1, Vec2(150.0f, 150.0f));
    grid.insert(player.get());
    
    // Verify initial cell
    auto initialCell = grid.getEntityCell(player->getId());
    assert(initialCell.first == 1);
    assert(initialCell.second == 1);
    
    // Move to different cell
    Vec2 oldPos = player->getPosition();
    Vec2 newPos(350.0f, 350.0f);
    player->setPosition(newPos);
    
    grid.update(player.get(), oldPos, newPos);
    
    // Verify new cell
    auto newCell = grid.getEntityCell(player->getId());
    assert(newCell.first == 3); // 350/100 = 3
    assert(newCell.second == 3);
    
    std::cout << "✓ Entity position updates work\n";
}

void testCellQueries() {
    std::cout << "\nTesting cell queries...\n";
    
    SpatialGrid grid(100.0f, Vec2(0.0f, 0.0f), Vec2(1000.0f, 1000.0f));
    
    // Place multiple entities in same cell
    auto player1 = std::make_unique<Player>(1, Vec2(150.0f, 150.0f)); // Cell (1,1)
    auto player2 = std::make_unique<Player>(2, Vec2(180.0f, 180.0f)); // Cell (1,1)
    auto pellet1 = std::make_unique<Pellet>(3, Vec2(350.0f, 350.0f)); // Cell (3,3)
    
    grid.insert(player1.get());
    grid.insert(player2.get());
    grid.insert(pellet1.get());
    
    // Query cell (1,1) - should have 2 entities
    auto cell11 = grid.queryCell(1, 1);
    assert(cell11.size() == 2);
    
    // Query cell (3,3) - should have 1 entity
    auto cell33 = grid.queryCell(3, 3);
    assert(cell33.size() == 1);
    assert(cell33[0]->getId() == pellet1->getId());
    
    // Query empty cell
    auto emptyCell = grid.queryCell(9, 9);
    assert(emptyCell.empty());
    
    std::cout << "✓ Cell queries work correctly\n";
}

void testBoundaryConditions() {
    std::cout << "\nTesting boundary conditions...\n";
    
    SpatialGrid grid(100.0f, Vec2(0.0f, 0.0f), Vec2(1000.0f, 1000.0f));
    
    // Test entity at world boundary
    auto boundaryPlayer = std::make_unique<Player>(1, Vec2(0.0f, 0.0f));
    grid.insert(boundaryPlayer.get());
    
    auto boundaryCell = grid.getEntityCell(boundaryPlayer->getId());
    assert(boundaryCell.first == 0);
    assert(boundaryCell.second == 0);
    
    // Test entity outside world (should be clamped)
    auto outsidePlayer = std::make_unique<Player>(2, Vec2(-100.0f, -100.0f));
    grid.insert(outsidePlayer.get());
    
    auto outsideCell = grid.getEntityCell(outsidePlayer->getId());
    assert(outsideCell.first == 0); // Clamped to 0
    assert(outsideCell.second == 0);
    
    std::cout << "✓ Boundary conditions handled correctly\n";
}

void testInvalidInputs() {
    std::cout << "\nTesting invalid inputs...\n";
    
    // Test invalid construction parameters
    SpatialGrid invalidGrid(-10.0f, Vec2(100.0f, 100.0f), Vec2(50.0f, 50.0f));
    assert(invalidGrid.getCellSize() == 100.0f); // Should use default
    
    auto bounds = invalidGrid.getWorldBounds();
    assert(bounds.first == Vec2(0.0f, 0.0f)); // Should use defaults
    assert(bounds.second == Vec2(3000.0f, 3000.0f));
    
    SpatialGrid grid(100.0f, Vec2(0.0f, 0.0f), Vec2(1000.0f, 1000.0f));
    
    // Test null entity insertion
    grid.insert(nullptr);
    assert(grid.getEntityCount() == 0);
    
    // Test removal of non-existent entity
    grid.remove(999);
    assert(grid.getEntityCount() == 0);
    
    // Test invalid cell queries
    auto invalidCell = grid.queryCell(-1, -1);
    assert(invalidCell.empty());
    
    invalidCell = grid.queryCell(100, 100);
    assert(invalidCell.empty());
    
    // Test invalid area queries
    auto invalidArea = grid.queryArea(Vec2(100.0f, 100.0f), -10.0f);
    assert(invalidArea.empty());
    
    invalidArea = grid.queryArea(Vec2(100.0f, 100.0f), 0.0f);
    assert(invalidArea.empty());
    
    std::cout << "✓ Invalid inputs handled correctly\n";
}

int main() {
    std::cout << "=== Manual SpatialGrid Verification ===\n\n";
    
    try {
        testBasicOperations();
        testAreaQueries();
        testEntityUpdates();
        testCellQueries();
        testBoundaryConditions();
        testInvalidInputs();
        
        std::cout << "\n=== All Tests Passed! ===\n";
        std::cout << "SpatialGrid implementation is working correctly.\n";
        
        // Print some debug information
        SpatialGrid debugGrid(100.0f, Vec2(0.0f, 0.0f), Vec2(1000.0f, 1000.0f));
        auto player = std::make_unique<Player>(1, Vec2(150.0f, 150.0f));
        debugGrid.insert(player.get());
        
        std::cout << "\nDebug Information:\n";
        std::cout << debugGrid.getDebugInfo() << "\n";
        
        return 0;
    }
    catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << "\n";
        return 1;
    }
    catch (...) {
        std::cerr << "Test failed with unknown exception\n";
        return 1;
    }
}