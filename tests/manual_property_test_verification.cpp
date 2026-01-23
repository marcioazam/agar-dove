/**
 * @file manual_property_test_verification.cpp
 * @brief Manual verification of property test logic for spatial grid
 * 
 * This program manually tests the core logic used in the property-based tests
 * to ensure correctness before running the full property test suite.
 */

#include "../src/spatial/grid/spatial_grid.hpp"
#include "../src/core/entities/entity.hpp"
#include <iostream>
#include <memory>
#include <cassert>
#include <cmath>

using namespace agar;

void testCellAssignmentLogic() {
    std::cout << "Testing cell assignment logic...\n";
    
    // Test case 1: Basic cell assignment
    float cellSize = 100.0f;
    Vec2 minBounds(0.0f, 0.0f);
    Vec2 maxBounds(1000.0f, 1000.0f);
    
    SpatialGrid grid(cellSize, minBounds, maxBounds);
    
    // Test position (150, 250) should be in cell (1, 2)
    Vec2 position(150.0f, 250.0f);
    uint32_t id = 1;
    
    auto player = std::make_unique<Player>(id, position);
    grid.insert(player.get());
    
    // Calculate expected cell coordinates (same logic as property test)
    int expectedCellX = static_cast<int>(std::floor((position.x - minBounds.x) / cellSize));
    int expectedCellY = static_cast<int>(std::floor((position.y - minBounds.y) / cellSize));
    
    auto gridDims = grid.getGridDimensions();
    expectedCellX = std::clamp(expectedCellX, 0, gridDims.first - 1);
    expectedCellY = std::clamp(expectedCellY, 0, gridDims.second - 1);
    
    auto actualCell = grid.getEntityCell(id);
    
    std::cout << "Position: (" << position.x << ", " << position.y << ")\n";
    std::cout << "Expected cell: (" << expectedCellX << ", " << expectedCellY << ")\n";
    std::cout << "Actual cell: (" << actualCell.first << ", " << actualCell.second << ")\n";
    
    assert(actualCell.first == expectedCellX);
    assert(actualCell.second == expectedCellY);
    
    std::cout << "✓ Basic cell assignment test passed\n\n";
}

void testBoundaryConditions() {
    std::cout << "Testing boundary conditions...\n";
    
    float cellSize = 100.0f;
    Vec2 minBounds(-500.0f, -500.0f);
    Vec2 maxBounds(500.0f, 500.0f);
    
    SpatialGrid grid(cellSize, minBounds, maxBounds);
    auto gridDims = grid.getGridDimensions();
    
    // Test minimum boundary
    Vec2 minPos = minBounds;
    uint32_t id1 = 1;
    auto minPlayer = std::make_unique<Player>(id1, minPos);
    grid.insert(minPlayer.get());
    
    auto minCell = grid.getEntityCell(id1);
    std::cout << "Min boundary position: (" << minPos.x << ", " << minPos.y << ")\n";
    std::cout << "Min boundary cell: (" << minCell.first << ", " << minCell.second << ")\n";
    
    assert(minCell.first == 0);
    assert(minCell.second == 0);
    
    // Test maximum boundary (just inside)
    Vec2 maxPos(maxBounds.x - 0.001f, maxBounds.y - 0.001f);
    uint32_t id2 = 2;
    auto maxPlayer = std::make_unique<Player>(id2, maxPos);
    grid.insert(maxPlayer.get());
    
    auto maxCell = grid.getEntityCell(id2);
    std::cout << "Max boundary position: (" << maxPos.x << ", " << maxPos.y << ")\n";
    std::cout << "Max boundary cell: (" << maxCell.first << ", " << maxCell.second << ")\n";
    
    assert(maxCell.first >= 0 && maxCell.first < gridDims.first);
    assert(maxCell.second >= 0 && maxCell.second < gridDims.second);
    
    std::cout << "✓ Boundary conditions test passed\n\n";
}

void testCellUpdateLogic() {
    std::cout << "Testing cell update logic...\n";
    
    float cellSize = 100.0f;
    Vec2 minBounds(0.0f, 0.0f);
    Vec2 maxBounds(1000.0f, 1000.0f);
    
    SpatialGrid grid(cellSize, minBounds, maxBounds);
    
    // Start in cell (1, 1)
    Vec2 oldPosition(150.0f, 150.0f);
    uint32_t id = 1;
    
    auto player = std::make_unique<Player>(id, oldPosition);
    grid.insert(player.get());
    
    auto initialCell = grid.getEntityCell(id);
    std::cout << "Initial position: (" << oldPosition.x << ", " << oldPosition.y << ")\n";
    std::cout << "Initial cell: (" << initialCell.first << ", " << initialCell.second << ")\n";
    
    // Move to cell (3, 3)
    Vec2 newPosition(350.0f, 350.0f);
    player->setPosition(newPosition);
    grid.update(player.get(), oldPosition, newPosition);
    
    // Calculate expected new cell
    int expectedCellX = static_cast<int>(std::floor((newPosition.x - minBounds.x) / cellSize));
    int expectedCellY = static_cast<int>(std::floor((newPosition.y - minBounds.y) / cellSize));
    
    auto gridDims = grid.getGridDimensions();
    expectedCellX = std::clamp(expectedCellX, 0, gridDims.first - 1);
    expectedCellY = std::clamp(expectedCellY, 0, gridDims.second - 1);
    
    auto newCell = grid.getEntityCell(id);
    std::cout << "New position: (" << newPosition.x << ", " << newPosition.y << ")\n";
    std::cout << "Expected new cell: (" << expectedCellX << ", " << expectedCellY << ")\n";
    std::cout << "Actual new cell: (" << newCell.first << ", " << newCell.second << ")\n";
    
    assert(newCell.first == expectedCellX);
    assert(newCell.second == expectedCellY);
    
    std::cout << "✓ Cell update logic test passed\n\n";
}

void testCellQueryConsistency() {
    std::cout << "Testing cell query consistency...\n";
    
    float cellSize = 100.0f;
    Vec2 minBounds(0.0f, 0.0f);
    Vec2 maxBounds(1000.0f, 1000.0f);
    
    SpatialGrid grid(cellSize, minBounds, maxBounds);
    
    Vec2 position(150.0f, 150.0f);
    uint32_t id = 1;
    
    auto player = std::make_unique<Player>(id, position);
    grid.insert(player.get());
    
    auto cell = grid.getEntityCell(id);
    auto entitiesInCell = grid.queryCell(cell.first, cell.second);
    
    std::cout << "Entity position: (" << position.x << ", " << position.y << ")\n";
    std::cout << "Entity cell: (" << cell.first << ", " << cell.second << ")\n";
    std::cout << "Entities found in cell: " << entitiesInCell.size() << "\n";
    
    bool found = false;
    for (Entity* entity : entitiesInCell) {
        if (entity->getId() == id) {
            found = true;
            std::cout << "Found entity " << id << " in its assigned cell\n";
            break;
        }
    }
    
    assert(found);
    std::cout << "✓ Cell query consistency test passed\n\n";
}

void testOutOfBoundsHandling() {
    std::cout << "Testing out-of-bounds handling...\n";
    
    float cellSize = 100.0f;
    Vec2 minBounds(0.0f, 0.0f);
    Vec2 maxBounds(1000.0f, 1000.0f);
    
    SpatialGrid grid(cellSize, minBounds, maxBounds);
    auto gridDims = grid.getGridDimensions();
    
    // Test position outside bounds
    Vec2 outOfBoundsPos(-100.0f, -100.0f);
    uint32_t id = 1;
    
    auto player = std::make_unique<Player>(id, outOfBoundsPos);
    grid.insert(player.get());
    
    auto cell = grid.getEntityCell(id);
    
    std::cout << "Out-of-bounds position: (" << outOfBoundsPos.x << ", " << outOfBoundsPos.y << ")\n";
    std::cout << "Clamped cell: (" << cell.first << ", " << cell.second << ")\n";
    std::cout << "Grid dimensions: " << gridDims.first << "x" << gridDims.second << "\n";
    
    // Cell coordinates should be within valid range
    assert(cell.first >= 0 && cell.first < gridDims.first);
    assert(cell.second >= 0 && cell.second < gridDims.second);
    
    std::cout << "✓ Out-of-bounds handling test passed\n\n";
}

int main() {
    std::cout << "=== Manual Property Test Logic Verification ===\n\n";
    
    try {
        testCellAssignmentLogic();
        testBoundaryConditions();
        testCellUpdateLogic();
        testCellQueryConsistency();
        testOutOfBoundsHandling();
        
        std::cout << "=== All Verification Tests Passed! ===\n";
        std::cout << "Property test logic is correct and ready for RapidCheck testing.\n";
        
        return 0;
    }
    catch (const std::exception& e) {
        std::cerr << "Verification failed with exception: " << e.what() << "\n";
        return 1;
    }
    catch (...) {
        std::cerr << "Verification failed with unknown exception\n";
        return 1;
    }
}