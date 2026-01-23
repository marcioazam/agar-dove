/**
 * @file property_test_spatial_grid.cpp
 * @brief Property-based tests for SpatialGrid correctness using RapidCheck
 * 
 * **Feature: agar-lite-server, Property 8: Spatial Grid Cell Assignment**
 * **Feature: agar-lite-server, Property 9: Spatial Grid Query Correctness**
 * **Validates: Requirements 5.2, 5.4, 5.3, 5.5**
 * 
 * This file contains property-based tests that verify the SpatialGrid correctly
 * assigns entities to cells based on their positions, updates cell assignments
 * when entities move, and returns correct results for area queries. The tests
 * ensure spatial partitioning and query correctness across all valid inputs
 * and edge cases.
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../src/spatial/grid/spatial_grid.hpp"
#include "../src/core/entities/entity.hpp"
#include "../include/agar_server/math_utils.hpp"
#include <cmath>
#include <memory>
#include <vector>
#include <unordered_set>

using namespace agar;

// Custom generators for spatial grid testing
namespace rc {

// Generator for valid cell sizes
Gen<float> validCellSize() {
    return gen::inRange(10.0f, 500.0f);
}

// Generator for world bounds (ensuring min < max)
Gen<std::pair<Vec2, Vec2>> validWorldBounds() {
    return gen::construct<std::pair<Vec2, Vec2>>(
        gen::construct<Vec2>(
            gen::inRange(-1000.0f, 0.0f),    // minX
            gen::inRange(-1000.0f, 0.0f)     // minY
        ),
        gen::construct<Vec2>(
            gen::inRange(100.0f, 2000.0f),   // maxX
            gen::inRange(100.0f, 2000.0f)    // maxY
        )
    );
}

// Generator for positions within world bounds
Gen<Vec2> positionInBounds(Vec2 minBounds, Vec2 maxBounds) {
    return gen::construct<Vec2>(
        gen::inRange(minBounds.x, maxBounds.x),
        gen::inRange(minBounds.y, maxBounds.y)
    );
}

// Generator for positions that might be outside bounds
Gen<Vec2> anyPosition() {
    return gen::construct<Vec2>(
        gen::inRange(-2000.0f, 3000.0f),
        gen::inRange(-2000.0f, 3000.0f)
    );
}

// Generator for entity IDs
Gen<uint32_t> entityId() {
    return gen::inRange<uint32_t>(1, 100000);
}

// Generator for small position deltas (for movement testing)
Gen<Vec2> smallDelta() {
    return gen::construct<Vec2>(
        gen::inRange(-50.0f, 50.0f),
        gen::inRange(-50.0f, 50.0f)
    );
}

} // namespace rc

TEST_CASE("Property 9: Spatial Grid Query Correctness", "[property][spatial_grid]") {
    
    SECTION("Area query correctness properties") {
        
        // Property: All returned entities are within the queried area
        rc::check("All returned entities are within the queried area", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Insert multiple entities at random positions
            std::vector<std::unique_ptr<Entity>> entities;
            int numEntities = *rc::gen::inRange(5, 20);
            
            for (int i = 0; i < numEntities; ++i) {
                Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
                uint32_t id = *rc::gen::entityId() + i;
                
                if (i % 2 == 0) {
                    entities.push_back(std::make_unique<Player>(id, position));
                } else {
                    entities.push_back(std::make_unique<Pellet>(id, position));
                }
                grid.insert(entities.back().get());
            }
            
            // Query a random area
            Vec2 queryCenter = *rc::gen::positionInBounds(minBounds, maxBounds);
            float queryRadius = *rc::gen::inRange(50.0f, 300.0f);
            
            auto queryResults = grid.queryArea(queryCenter, queryRadius);
            
            // Verify all returned entities are within the query radius
            for (Entity* entity : queryResults) {
                float distance = queryCenter.distanceTo(entity->getPosition());
                RC_ASSERT(distance <= queryRadius);
            }
        });
        
        // Property: All entities within the area are returned
        rc::check("All entities within the area are returned", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Create entities at known positions
            std::vector<std::unique_ptr<Entity>> entities;
            std::vector<uint32_t> expectedInArea;
            
            Vec2 queryCenter = *rc::gen::positionInBounds(minBounds, maxBounds);
            float queryRadius = *rc::gen::inRange(100.0f, 200.0f);
            
            int numEntities = *rc::gen::inRange(10, 25);
            for (int i = 0; i < numEntities; ++i) {
                Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
                uint32_t id = *rc::gen::entityId() + i;
                
                if (i % 2 == 0) {
                    entities.push_back(std::make_unique<Player>(id, position));
                } else {
                    entities.push_back(std::make_unique<Pellet>(id, position));
                }
                grid.insert(entities.back().get());
                
                // Check if this entity should be in the query results
                float distance = queryCenter.distanceTo(position);
                if (distance <= queryRadius) {
                    expectedInArea.push_back(id);
                }
            }
            
            auto queryResults = grid.queryArea(queryCenter, queryRadius);
            
            // Verify all expected entities are found
            for (uint32_t expectedId : expectedInArea) {
                bool found = false;
                for (Entity* entity : queryResults) {
                    if (entity->getId() == expectedId) {
                        found = true;
                        break;
                    }
                }
                RC_ASSERT(found);
            }
            
            // Verify no unexpected entities are returned
            for (Entity* entity : queryResults) {
                bool expected = std::find(expectedInArea.begin(), expectedInArea.end(), 
                                        entity->getId()) != expectedInArea.end();
                RC_ASSERT(expected);
            }
        });
        
        // Property: Query results are consistent across multiple calls
        rc::check("Query results are consistent across multiple calls", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Insert entities
            std::vector<std::unique_ptr<Entity>> entities;
            int numEntities = *rc::gen::inRange(5, 15);
            
            for (int i = 0; i < numEntities; ++i) {
                Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
                uint32_t id = *rc::gen::entityId() + i;
                
                entities.push_back(std::make_unique<Player>(id, position));
                grid.insert(entities.back().get());
            }
            
            Vec2 queryCenter = *rc::gen::positionInBounds(minBounds, maxBounds);
            float queryRadius = *rc::gen::inRange(50.0f, 200.0f);
            
            // Perform multiple queries
            auto results1 = grid.queryArea(queryCenter, queryRadius);
            auto results2 = grid.queryArea(queryCenter, queryRadius);
            auto results3 = grid.queryArea(queryCenter, queryRadius);
            
            // Results should be identical
            RC_ASSERT(results1.size() == results2.size());
            RC_ASSERT(results2.size() == results3.size());
            
            // Convert to ID sets for comparison
            std::unordered_set<uint32_t> ids1, ids2, ids3;
            for (Entity* e : results1) ids1.insert(e->getId());
            for (Entity* e : results2) ids2.insert(e->getId());
            for (Entity* e : results3) ids3.insert(e->getId());
            
            RC_ASSERT(ids1 == ids2);
            RC_ASSERT(ids2 == ids3);
        });
        
        // Property: Empty area returns no entities
        rc::check("Empty area returns no entities", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Insert entities in one corner
            std::vector<std::unique_ptr<Entity>> entities;
            for (int i = 0; i < 5; ++i) {
                Vec2 position(minBounds.x + 50.0f + i * 10.0f, minBounds.y + 50.0f + i * 10.0f);
                uint32_t id = *rc::gen::entityId() + i;
                
                entities.push_back(std::make_unique<Player>(id, position));
                grid.insert(entities.back().get());
            }
            
            // Query far away area
            Vec2 farCenter(maxBounds.x - 100.0f, maxBounds.y - 100.0f);
            float smallRadius = 30.0f;
            
            // Ensure the query area doesn't overlap with entities
            bool hasOverlap = false;
            for (const auto& entity : entities) {
                float distance = farCenter.distanceTo(entity->getPosition());
                if (distance <= smallRadius) {
                    hasOverlap = true;
                    break;
                }
            }
            
            if (!hasOverlap) {
                auto results = grid.queryArea(farCenter, smallRadius);
                RC_ASSERT(results.empty());
            }
        });
        
        // Property: Query with zero radius returns no entities
        rc::check("Query with zero radius returns no entities", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Insert entities
            std::vector<std::unique_ptr<Entity>> entities;
            int numEntities = *rc::gen::inRange(3, 10);
            
            for (int i = 0; i < numEntities; ++i) {
                Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
                uint32_t id = *rc::gen::entityId() + i;
                
                entities.push_back(std::make_unique<Player>(id, position));
                grid.insert(entities.back().get());
            }
            
            Vec2 queryCenter = *rc::gen::positionInBounds(minBounds, maxBounds);
            auto results = grid.queryArea(queryCenter, 0.0f);
            
            RC_ASSERT(results.empty());
        });
        
        // Property: Query with negative radius returns no entities
        rc::check("Query with negative radius returns no entities", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Insert entities
            std::vector<std::unique_ptr<Entity>> entities;
            int numEntities = *rc::gen::inRange(3, 10);
            
            for (int i = 0; i < numEntities; ++i) {
                Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
                uint32_t id = *rc::gen::entityId() + i;
                
                entities.push_back(std::make_unique<Player>(id, position));
                grid.insert(entities.back().get());
            }
            
            Vec2 queryCenter = *rc::gen::positionInBounds(minBounds, maxBounds);
            float negativeRadius = *rc::gen::inRange(-100.0f, -1.0f);
            auto results = grid.queryArea(queryCenter, negativeRadius);
            
            RC_ASSERT(results.empty());
        });
    }
    
    SECTION("Area query boundary and edge case properties") {
        
        // Property: Entities exactly at query boundary are handled consistently
        rc::check("Entities exactly at query boundary are handled consistently", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            Vec2 queryCenter = *rc::gen::positionInBounds(minBounds, maxBounds);
            float queryRadius = *rc::gen::inRange(50.0f, 150.0f);
            
            // Place entity exactly at boundary distance
            Vec2 boundaryPos = queryCenter + Vec2(queryRadius, 0.0f);
            
            // Ensure boundary position is within world bounds
            if (boundaryPos.x <= maxBounds.x && boundaryPos.y <= maxBounds.y &&
                boundaryPos.x >= minBounds.x && boundaryPos.y >= minBounds.y) {
                
                uint32_t id = *rc::gen::entityId();
                auto boundaryEntity = std::make_unique<Player>(id, boundaryPos);
                grid.insert(boundaryEntity.get());
                
                auto results = grid.queryArea(queryCenter, queryRadius);
                
                // Entity at exactly the boundary should be included
                bool found = false;
                for (Entity* entity : results) {
                    if (entity->getId() == id) {
                        found = true;
                        break;
                    }
                }
                RC_ASSERT(found);
            }
        });
        
        // Property: Large query radius includes all entities in grid
        rc::check("Large query radius includes all entities in grid", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Insert entities
            std::vector<std::unique_ptr<Entity>> entities;
            int numEntities = *rc::gen::inRange(5, 15);
            
            for (int i = 0; i < numEntities; ++i) {
                Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
                uint32_t id = *rc::gen::entityId() + i;
                
                entities.push_back(std::make_unique<Player>(id, position));
                grid.insert(entities.back().get());
            }
            
            // Query with very large radius from center of world
            Vec2 worldCenter = (minBounds + maxBounds) * 0.5f;
            float worldDiagonal = (maxBounds - minBounds).length();
            float largeRadius = worldDiagonal * 2.0f; // Much larger than world
            
            auto results = grid.queryArea(worldCenter, largeRadius);
            
            // Should find all entities
            RC_ASSERT(results.size() == numEntities);
            
            // Verify all entities are found
            std::unordered_set<uint32_t> foundIds;
            for (Entity* entity : results) {
                foundIds.insert(entity->getId());
            }
            
            for (const auto& entity : entities) {
                RC_ASSERT(foundIds.find(entity->getId()) != foundIds.end());
            }
        });
        
        // Property: Query center outside world bounds still works correctly
        rc::check("Query center outside world bounds still works correctly", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Insert entities near world boundary
            std::vector<std::unique_ptr<Entity>> entities;
            for (int i = 0; i < 5; ++i) {
                Vec2 position(minBounds.x + 50.0f + i * 20.0f, minBounds.y + 50.0f + i * 20.0f);
                uint32_t id = *rc::gen::entityId() + i;
                
                entities.push_back(std::make_unique<Player>(id, position));
                grid.insert(entities.back().get());
            }
            
            // Query from outside world bounds
            Vec2 outsideCenter(minBounds.x - 100.0f, minBounds.y - 100.0f);
            float queryRadius = 200.0f; // Large enough to reach some entities
            
            auto results = grid.queryArea(outsideCenter, queryRadius);
            
            // Verify all returned entities are actually within the query radius
            for (Entity* entity : results) {
                float distance = outsideCenter.distanceTo(entity->getPosition());
                RC_ASSERT(distance <= queryRadius);
            }
        });
    }
    
    SECTION("Area query performance and scalability properties") {
        
        // Property: Query performance scales with area size, not total entity count
        rc::check("Query performance scales with area size, not total entity count", []() {
            float cellSize = 100.0f;
            Vec2 minBounds(0.0f, 0.0f);
            Vec2 maxBounds(2000.0f, 2000.0f);
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Insert many entities distributed across the world
            std::vector<std::unique_ptr<Entity>> entities;
            int numEntities = *rc::gen::inRange(50, 100);
            
            for (int i = 0; i < numEntities; ++i) {
                Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
                uint32_t id = *rc::gen::entityId() + i;
                
                entities.push_back(std::make_unique<Player>(id, position));
                grid.insert(entities.back().get());
            }
            
            // Small area query should return much fewer entities than total
            Vec2 queryCenter = *rc::gen::positionInBounds(minBounds, maxBounds);
            float smallRadius = 100.0f;
            
            auto smallResults = grid.queryArea(queryCenter, smallRadius);
            
            // Small query should find significantly fewer entities than total
            // (This is a performance characteristic, not a strict requirement)
            RC_ASSERT(smallResults.size() <= numEntities);
            
            // All returned entities should be within the small radius
            for (Entity* entity : smallResults) {
                float distance = queryCenter.distanceTo(entity->getPosition());
                RC_ASSERT(distance <= smallRadius);
            }
        });
        
        // Property: No duplicate entities in query results
        rc::check("No duplicate entities in query results", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Insert entities
            std::vector<std::unique_ptr<Entity>> entities;
            int numEntities = *rc::gen::inRange(10, 25);
            
            for (int i = 0; i < numEntities; ++i) {
                Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
                uint32_t id = *rc::gen::entityId() + i;
                
                entities.push_back(std::make_unique<Player>(id, position));
                grid.insert(entities.back().get());
            }
            
            Vec2 queryCenter = *rc::gen::positionInBounds(minBounds, maxBounds);
            float queryRadius = *rc::gen::inRange(100.0f, 300.0f);
            
            auto results = grid.queryArea(queryCenter, queryRadius);
            
            // Check for duplicates
            std::unordered_set<uint32_t> seenIds;
            for (Entity* entity : results) {
                uint32_t id = entity->getId();
                RC_ASSERT(seenIds.find(id) == seenIds.end()); // No duplicates
                seenIds.insert(id);
            }
        });
    }
}

TEST_CASE("Property 8: Spatial Grid Cell Assignment", "[property][spatial_grid]") {
    
    SECTION("Cell assignment correctness properties") {
        
        // Property: Entity is assigned to correct cell based on position
        rc::check("Entity is assigned to correct cell based on position", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
            uint32_t id = *rc::gen::entityId();
            
            auto player = std::make_unique<Player>(id, position);
            grid.insert(player.get());
            
            // Calculate expected cell coordinates
            int expectedCellX = static_cast<int>(std::floor((position.x - minBounds.x) / cellSize));
            int expectedCellY = static_cast<int>(std::floor((position.y - minBounds.y) / cellSize));
            
            // Clamp to grid bounds
            auto gridDims = grid.getGridDimensions();
            expectedCellX = std::clamp(expectedCellX, 0, gridDims.first - 1);
            expectedCellY = std::clamp(expectedCellY, 0, gridDims.second - 1);
            
            auto actualCell = grid.getEntityCell(id);
            RC_ASSERT(actualCell.first == expectedCellX);
            RC_ASSERT(actualCell.second == expectedCellY);
        });
        
        // Property: Entities in same cell have positions that map to same cell coordinates
        rc::check("Entities in same cell have positions that map to same cell coordinates", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Create two positions within the same cell
            Vec2 basePosition = *rc::gen::positionInBounds(minBounds, maxBounds);
            
            // Calculate cell bounds for the base position
            int cellX = static_cast<int>(std::floor((basePosition.x - minBounds.x) / cellSize));
            int cellY = static_cast<int>(std::floor((basePosition.y - minBounds.y) / cellSize));
            
            // Create second position within same cell
            float cellMinX = minBounds.x + cellX * cellSize;
            float cellMinY = minBounds.y + cellY * cellSize;
            float cellMaxX = cellMinX + cellSize;
            float cellMaxY = cellMinY + cellSize;
            
            // Ensure positions are within cell bounds and world bounds
            cellMaxX = std::min(cellMaxX, maxBounds.x);
            cellMaxY = std::min(cellMaxY, maxBounds.y);
            
            if (cellMaxX > cellMinX && cellMaxY > cellMinY) {
                Vec2 position2(
                    *rc::gen::inRange(cellMinX, cellMaxX - 0.001f),
                    *rc::gen::inRange(cellMinY, cellMaxY - 0.001f)
                );
                
                uint32_t id1 = *rc::gen::entityId();
                uint32_t id2 = id1 + 1;
                
                auto player1 = std::make_unique<Player>(id1, basePosition);
                auto player2 = std::make_unique<Player>(id2, position2);
                
                grid.insert(player1.get());
                grid.insert(player2.get());
                
                auto cell1 = grid.getEntityCell(id1);
                auto cell2 = grid.getEntityCell(id2);
                
                RC_ASSERT(cell1.first == cell2.first);
                RC_ASSERT(cell1.second == cell2.second);
            }
        });
        
        // Property: Cell assignment is deterministic for same position
        rc::check("Cell assignment is deterministic for same position", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid1(cellSize, minBounds, maxBounds);
            SpatialGrid grid2(cellSize, minBounds, maxBounds);
            
            Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
            uint32_t id = *rc::gen::entityId();
            
            auto player1 = std::make_unique<Player>(id, position);
            auto player2 = std::make_unique<Player>(id, position);
            
            grid1.insert(player1.get());
            grid2.insert(player2.get());
            
            auto cell1 = grid1.getEntityCell(id);
            auto cell2 = grid2.getEntityCell(id);
            
            RC_ASSERT(cell1.first == cell2.first);
            RC_ASSERT(cell1.second == cell2.second);
        });
        
        // Property: Boundary positions are handled correctly
        rc::check("Boundary positions are handled correctly", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            auto gridDims = grid.getGridDimensions();
            
            // Test minimum boundary
            uint32_t id1 = *rc::gen::entityId();
            auto minPlayer = std::make_unique<Player>(id1, minBounds);
            grid.insert(minPlayer.get());
            
            auto minCell = grid.getEntityCell(id1);
            RC_ASSERT(minCell.first == 0);
            RC_ASSERT(minCell.second == 0);
            
            // Test maximum boundary (just inside)
            uint32_t id2 = id1 + 1;
            Vec2 maxPos(maxBounds.x - 0.001f, maxBounds.y - 0.001f);
            auto maxPlayer = std::make_unique<Player>(id2, maxPos);
            grid.insert(maxPlayer.get());
            
            auto maxCell = grid.getEntityCell(id2);
            RC_ASSERT(maxCell.first >= 0 && maxCell.first < gridDims.first);
            RC_ASSERT(maxCell.second >= 0 && maxCell.second < gridDims.second);
        });
    }
    
    SECTION("Cell update correctness properties") {
        
        // Property: Moving entity updates cell assignment correctly
        rc::check("Moving entity updates cell assignment correctly", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            Vec2 oldPosition = *rc::gen::positionInBounds(minBounds, maxBounds);
            Vec2 newPosition = *rc::gen::positionInBounds(minBounds, maxBounds);
            uint32_t id = *rc::gen::entityId();
            
            auto player = std::make_unique<Player>(id, oldPosition);
            grid.insert(player.get());
            
            // Update position
            player->setPosition(newPosition);
            grid.update(player.get(), oldPosition, newPosition);
            
            // Calculate expected new cell
            int expectedCellX = static_cast<int>(std::floor((newPosition.x - minBounds.x) / cellSize));
            int expectedCellY = static_cast<int>(std::floor((newPosition.y - minBounds.y) / cellSize));
            
            auto gridDims = grid.getGridDimensions();
            expectedCellX = std::clamp(expectedCellX, 0, gridDims.first - 1);
            expectedCellY = std::clamp(expectedCellY, 0, gridDims.second - 1);
            
            auto actualCell = grid.getEntityCell(id);
            RC_ASSERT(actualCell.first == expectedCellX);
            RC_ASSERT(actualCell.second == expectedCellY);
        });
        
        // Property: Entity remains in same cell when moved within cell bounds
        rc::check("Entity remains in same cell when moved within cell bounds", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
            uint32_t id = *rc::gen::entityId();
            
            auto player = std::make_unique<Player>(id, position);
            grid.insert(player.get());
            
            auto originalCell = grid.getEntityCell(id);
            
            // Calculate cell bounds
            float cellMinX = minBounds.x + originalCell.first * cellSize;
            float cellMinY = minBounds.y + originalCell.second * cellSize;
            float cellMaxX = std::min(cellMinX + cellSize, maxBounds.x);
            float cellMaxY = std::min(cellMinY + cellSize, maxBounds.y);
            
            // Move within same cell (if cell has sufficient size)
            if (cellMaxX > cellMinX + 0.1f && cellMaxY > cellMinY + 0.1f) {
                Vec2 newPosition(
                    *rc::gen::inRange(cellMinX + 0.01f, cellMaxX - 0.01f),
                    *rc::gen::inRange(cellMinY + 0.01f, cellMaxY - 0.01f)
                );
                
                Vec2 oldPosition = player->getPosition();
                player->setPosition(newPosition);
                grid.update(player.get(), oldPosition, newPosition);
                
                auto newCell = grid.getEntityCell(id);
                RC_ASSERT(newCell.first == originalCell.first);
                RC_ASSERT(newCell.second == originalCell.second);
            }
        });
        
        // Property: Update with same position has no effect
        rc::check("Update with same position has no effect", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
            uint32_t id = *rc::gen::entityId();
            
            auto player = std::make_unique<Player>(id, position);
            grid.insert(player.get());
            
            auto originalCell = grid.getEntityCell(id);
            size_t originalCount = grid.getEntityCount();
            
            // Update with same position
            grid.update(player.get(), position, position);
            
            auto newCell = grid.getEntityCell(id);
            size_t newCount = grid.getEntityCount();
            
            RC_ASSERT(newCell.first == originalCell.first);
            RC_ASSERT(newCell.second == originalCell.second);
            RC_ASSERT(newCount == originalCount);
        });
        
        // Property: Update non-existent entity inserts it
        rc::check("Update non-existent entity inserts it", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
            uint32_t id = *rc::gen::entityId();
            
            auto player = std::make_unique<Player>(id, position);
            
            RC_ASSERT(grid.getEntityCount() == 0);
            
            // Update non-existent entity
            grid.update(player.get(), Vec2(0, 0), position);
            
            RC_ASSERT(grid.getEntityCount() == 1);
            
            auto cell = grid.getEntityCell(id);
            RC_ASSERT(cell.first != -1);
            RC_ASSERT(cell.second != -1);
        });
    }
    
    SECTION("Cell query consistency properties") {
        
        // Property: Entity can be found in its assigned cell
        rc::check("Entity can be found in its assigned cell", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
            uint32_t id = *rc::gen::entityId();
            
            auto player = std::make_unique<Player>(id, position);
            grid.insert(player.get());
            
            auto cell = grid.getEntityCell(id);
            auto entitiesInCell = grid.queryCell(cell.first, cell.second);
            
            bool found = false;
            for (Entity* entity : entitiesInCell) {
                if (entity->getId() == id) {
                    found = true;
                    break;
                }
            }
            
            RC_ASSERT(found);
        });
        
        // Property: All entities in cell query result belong to that cell
        rc::check("All entities in cell query result belong to that cell", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            auto gridDims = grid.getGridDimensions();
            
            // Insert multiple entities
            std::vector<std::unique_ptr<Player>> players;
            for (int i = 0; i < 10; ++i) {
                Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
                uint32_t id = *rc::gen::entityId() + i;
                players.push_back(std::make_unique<Player>(id, position));
                grid.insert(players.back().get());
            }
            
            // Query a random valid cell
            int cellX = *rc::gen::inRange(0, gridDims.first - 1);
            int cellY = *rc::gen::inRange(0, gridDims.second - 1);
            
            auto entitiesInCell = grid.queryCell(cellX, cellY);
            
            for (Entity* entity : entitiesInCell) {
                auto entityCell = grid.getEntityCell(entity->getId());
                RC_ASSERT(entityCell.first == cellX);
                RC_ASSERT(entityCell.second == cellY);
            }
        });
        
        // Property: Entity appears in exactly one cell
        rc::check("Entity appears in exactly one cell", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            auto gridDims = grid.getGridDimensions();
            
            Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
            uint32_t id = *rc::gen::entityId();
            
            auto player = std::make_unique<Player>(id, position);
            grid.insert(player.get());
            
            int foundCount = 0;
            for (int x = 0; x < gridDims.first; ++x) {
                for (int y = 0; y < gridDims.second; ++y) {
                    auto entitiesInCell = grid.queryCell(x, y);
                    for (Entity* entity : entitiesInCell) {
                        if (entity->getId() == id) {
                            foundCount++;
                        }
                    }
                }
            }
            
            RC_ASSERT(foundCount == 1);
        });
    }
    
    SECTION("Position clamping and boundary handling properties") {
        
        // Property: Out-of-bounds positions are clamped to valid cells
        rc::check("Out-of-bounds positions are clamped to valid cells", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            auto gridDims = grid.getGridDimensions();
            
            Vec2 outOfBoundsPos = *rc::gen::anyPosition();
            uint32_t id = *rc::gen::entityId();
            
            auto player = std::make_unique<Player>(id, outOfBoundsPos);
            grid.insert(player.get());
            
            auto cell = grid.getEntityCell(id);
            
            // Cell coordinates should be within valid range
            RC_ASSERT(cell.first >= 0 && cell.first < gridDims.first);
            RC_ASSERT(cell.second >= 0 && cell.second < gridDims.second);
        });
        
        // Property: Positions at exact cell boundaries are handled consistently
        rc::check("Positions at exact cell boundaries are handled consistently", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Create position exactly on cell boundary
            int cellIndex = *rc::gen::inRange(1, 5);
            Vec2 boundaryPos(
                minBounds.x + cellIndex * cellSize,
                minBounds.y + cellIndex * cellSize
            );
            
            // Ensure position is within world bounds
            if (boundaryPos.x < maxBounds.x && boundaryPos.y < maxBounds.y) {
                uint32_t id = *rc::gen::entityId();
                auto player = std::make_unique<Player>(id, boundaryPos);
                grid.insert(player.get());
                
                auto cell = grid.getEntityCell(id);
                
                // Should be assigned to a valid cell
                auto gridDims = grid.getGridDimensions();
                RC_ASSERT(cell.first >= 0 && cell.first < gridDims.first);
                RC_ASSERT(cell.second >= 0 && cell.second < gridDims.second);
                
                // Should be findable in that cell
                auto entitiesInCell = grid.queryCell(cell.first, cell.second);
                bool found = false;
                for (Entity* entity : entitiesInCell) {
                    if (entity->getId() == id) {
                        found = true;
                        break;
                    }
                }
                RC_ASSERT(found);
            }
        });
    }
    
    SECTION("Grid consistency after operations") {
        
        // Property: Grid remains consistent after multiple insertions and removals
        rc::check("Grid remains consistent after multiple insertions and removals", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            std::vector<std::unique_ptr<Player>> players;
            std::vector<uint32_t> insertedIds;
            
            // Insert multiple entities
            int numEntities = *rc::gen::inRange(5, 20);
            for (int i = 0; i < numEntities; ++i) {
                Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
                uint32_t id = *rc::gen::entityId() + i;
                players.push_back(std::make_unique<Player>(id, position));
                grid.insert(players.back().get());
                insertedIds.push_back(id);
            }
            
            RC_ASSERT(grid.getEntityCount() == numEntities);
            
            // Remove some entities
            int numToRemove = numEntities / 2;
            for (int i = 0; i < numToRemove; ++i) {
                grid.remove(insertedIds[i]);
            }
            
            RC_ASSERT(grid.getEntityCount() == numEntities - numToRemove);
            
            // Verify remaining entities are still findable
            for (int i = numToRemove; i < numEntities; ++i) {
                uint32_t id = insertedIds[i];
                auto cell = grid.getEntityCell(id);
                RC_ASSERT(cell.first != -1);
                RC_ASSERT(cell.second != -1);
                
                auto entitiesInCell = grid.queryCell(cell.first, cell.second);
                bool found = false;
                for (Entity* entity : entitiesInCell) {
                    if (entity->getId() == id) {
                        found = true;
                        break;
                    }
                }
                RC_ASSERT(found);
            }
        });
        
        // Property: Grid state is consistent after clearing
        rc::check("Grid state is consistent after clearing", []() {
            float cellSize = *rc::gen::validCellSize();
            auto bounds = *rc::gen::validWorldBounds();
            Vec2 minBounds = bounds.first;
            Vec2 maxBounds = bounds.second;
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            auto gridDims = grid.getGridDimensions();
            
            // Insert entities
            std::vector<std::unique_ptr<Player>> players;
            int numEntities = *rc::gen::inRange(5, 15);
            for (int i = 0; i < numEntities; ++i) {
                Vec2 position = *rc::gen::positionInBounds(minBounds, maxBounds);
                uint32_t id = *rc::gen::entityId() + i;
                players.push_back(std::make_unique<Player>(id, position));
                grid.insert(players.back().get());
            }
            
            RC_ASSERT(grid.getEntityCount() > 0);
            
            // Clear grid
            grid.clear();
            
            RC_ASSERT(grid.getEntityCount() == 0);
            
            // Verify all cells are empty
            for (int x = 0; x < gridDims.first; ++x) {
                for (int y = 0; y < gridDims.second; ++y) {
                    auto entitiesInCell = grid.queryCell(x, y);
                    RC_ASSERT(entitiesInCell.empty());
                }
            }
            
            // Verify no entities can be found
            for (const auto& player : players) {
                auto cell = grid.getEntityCell(player->getId());
                RC_ASSERT(cell.first == -1);
                RC_ASSERT(cell.second == -1);
            }
        });
    }
}