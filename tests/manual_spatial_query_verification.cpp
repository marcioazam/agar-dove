/**
 * @file manual_spatial_query_verification.cpp
 * @brief Manual verification for Property 9: Spatial Grid Query Correctness
 * 
 * **Feature: agar-lite-server, Property 9: Spatial Grid Query Correctness**
 * **Validates: Requirements 5.3, 5.5**
 * 
 * This program manually verifies that spatial grid area queries return all
 * entities within the queried area and only those entities, ensuring query
 * correctness for collision detection and AOI calculations.
 */

#include "../src/spatial/grid/spatial_grid.hpp"
#include "../src/core/entities/entity.hpp"
#include <iostream>
#include <memory>
#include <vector>
#include <cassert>
#include <cmath>
#include <random>
#include <unordered_set>

using namespace agar;

class PropertyTestRunner {
private:
    std::mt19937 rng_;
    
    float randomFloat(float min, float max) {
        std::uniform_real_distribution<float> dist(min, max);
        return dist(rng_);
    }
    
    int randomInt(int min, int max) {
        std::uniform_int_distribution<int> dist(min, max);
        return dist(rng_);
    }
    
    Vec2 randomPosition(Vec2 minBounds, Vec2 maxBounds) {
        return Vec2(
            randomFloat(minBounds.x, maxBounds.x),
            randomFloat(minBounds.y, maxBounds.y)
        );
    }
    
public:
    PropertyTestRunner() : rng_(std::random_device{}()) {}
    
    void testProperty9_AllReturnedEntitiesWithinArea() {
        std::cout << "Testing Property 9.1: All returned entities are within queried area...\n";
        
        int passCount = 0;
        const int iterations = 100;
        
        for (int i = 0; i < iterations; ++i) {
            // Generate random test parameters
            float cellSize = randomFloat(50.0f, 200.0f);
            Vec2 minBounds(0.0f, 0.0f);
            Vec2 maxBounds(randomFloat(1000.0f, 2000.0f), randomFloat(1000.0f, 2000.0f));
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Insert random entities
            std::vector<std::unique_ptr<Entity>> entities;
            int numEntities = randomInt(10, 30);
            
            for (int j = 0; j < numEntities; ++j) {
                Vec2 position = randomPosition(minBounds, maxBounds);
                uint32_t id = 1000 + j;
                
                if (j % 2 == 0) {
                    entities.push_back(std::make_unique<Player>(id, position));
                } else {
                    entities.push_back(std::make_unique<Pellet>(id, position));
                }
                grid.insert(entities.back().get());
            }
            
            // Query random area
            Vec2 queryCenter = randomPosition(minBounds, maxBounds);
            float queryRadius = randomFloat(100.0f, 400.0f);
            
            auto results = grid.queryArea(queryCenter, queryRadius);
            
            // Verify all returned entities are within radius
            bool allWithinRadius = true;
            for (Entity* entity : results) {
                float distance = queryCenter.distanceTo(entity->getPosition());
                if (distance > queryRadius + 0.001f) { // Small epsilon for floating point
                    allWithinRadius = false;
                    std::cout << "  FAIL: Entity " << entity->getId() 
                              << " at distance " << distance 
                              << " > radius " << queryRadius << "\n";
                    break;
                }
            }
            
            if (allWithinRadius) {
                passCount++;
            }
        }
        
        std::cout << "  Result: " << passCount << "/" << iterations << " iterations passed\n";
        assert(passCount == iterations);
        std::cout << "✓ Property 9.1 verified\n\n";
    }
    
    void testProperty9_AllEntitiesWithinAreaReturned() {
        std::cout << "Testing Property 9.2: All entities within area are returned...\n";
        
        int passCount = 0;
        const int iterations = 100;
        
        for (int i = 0; i < iterations; ++i) {
            float cellSize = randomFloat(50.0f, 150.0f);
            Vec2 minBounds(0.0f, 0.0f);
            Vec2 maxBounds(1500.0f, 1500.0f);
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Create entities and track which should be in query results
            std::vector<std::unique_ptr<Entity>> entities;
            std::vector<uint32_t> expectedInArea;
            
            Vec2 queryCenter = randomPosition(minBounds, maxBounds);
            float queryRadius = randomFloat(150.0f, 300.0f);
            
            int numEntities = randomInt(15, 35);
            for (int j = 0; j < numEntities; ++j) {
                Vec2 position = randomPosition(minBounds, maxBounds);
                uint32_t id = 2000 + j;
                
                entities.push_back(std::make_unique<Player>(id, position));
                grid.insert(entities.back().get());
                
                // Check if entity should be in results
                float distance = queryCenter.distanceTo(position);
                if (distance <= queryRadius) {
                    expectedInArea.push_back(id);
                }
            }
            
            auto results = grid.queryArea(queryCenter, queryRadius);
            
            // Verify all expected entities are found
            bool allExpectedFound = true;
            for (uint32_t expectedId : expectedInArea) {
                bool found = false;
                for (Entity* entity : results) {
                    if (entity->getId() == expectedId) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    allExpectedFound = false;
                    std::cout << "  FAIL: Expected entity " << expectedId << " not found in results\n";
                    break;
                }
            }
            
            // Verify no unexpected entities
            bool noUnexpected = true;
            for (Entity* entity : results) {
                bool expected = false;
                for (uint32_t expectedId : expectedInArea) {
                    if (entity->getId() == expectedId) {
                        expected = true;
                        break;
                    }
                }
                if (!expected) {
                    noUnexpected = false;
                    std::cout << "  FAIL: Unexpected entity " << entity->getId() << " in results\n";
                    break;
                }
            }
            
            if (allExpectedFound && noUnexpected) {
                passCount++;
            }
        }
        
        std::cout << "  Result: " << passCount << "/" << iterations << " iterations passed\n";
        assert(passCount == iterations);
        std::cout << "✓ Property 9.2 verified\n\n";
    }
    
    void testProperty9_QueryConsistency() {
        std::cout << "Testing Property 9.3: Query results are consistent across calls...\n";
        
        int passCount = 0;
        const int iterations = 50;
        
        for (int i = 0; i < iterations; ++i) {
            float cellSize = randomFloat(75.0f, 125.0f);
            Vec2 minBounds(0.0f, 0.0f);
            Vec2 maxBounds(1000.0f, 1000.0f);
            
            SpatialGrid grid(cellSize, minBounds, maxBounds);
            
            // Insert entities
            std::vector<std::unique_ptr<Entity>> entities;
            int numEntities = randomInt(10, 20);
            
            for (int j = 0; j < numEntities; ++j) {
                Vec2 position = randomPosition(minBounds, maxBounds);
                uint32_t id = 3000 + j;
                
                entities.push_back(std::make_unique<Player>(id, position));
                grid.insert(entities.back().get());
            }
            
            Vec2 queryCenter = randomPosition(minBounds, maxBounds);
            float queryRadius = randomFloat(100.0f, 250.0f);
            
            // Perform multiple queries
            auto results1 = grid.queryArea(queryCenter, queryRadius);
            auto results2 = grid.queryArea(queryCenter, queryRadius);
            auto results3 = grid.queryArea(queryCenter, queryRadius);
            
            // Convert to ID sets for comparison
            auto toIdSet = [](const std::vector<Entity*>& entities) {
                std::unordered_set<uint32_t> ids;
                for (Entity* e : entities) {
                    ids.insert(e->getId());
                }
                return ids;
            };
            
            auto ids1 = toIdSet(results1);
            auto ids2 = toIdSet(results2);
            auto ids3 = toIdSet(results3);
            
            bool consistent = (ids1 == ids2) && (ids2 == ids3) && 
                             (results1.size() == results2.size()) && 
                             (results2.size() == results3.size());
            
            if (consistent) {
                passCount++;
            } else {
                std::cout << "  FAIL: Inconsistent results - sizes: " 
                          << results1.size() << ", " << results2.size() << ", " << results3.size() << "\n";
            }
        }
        
        std::cout << "  Result: " << passCount << "/" << iterations << " iterations passed\n";
        assert(passCount == iterations);
        std::cout << "✓ Property 9.3 verified\n\n";
    }
    
    void testProperty9_EdgeCases() {
        std::cout << "Testing Property 9.4: Edge cases (zero/negative radius, empty areas)...\n";
        
        SpatialGrid grid(100.0f, Vec2(0.0f, 0.0f), Vec2(1000.0f, 1000.0f));
        
        // Insert some entities
        auto player1 = std::make_unique<Player>(1, Vec2(100.0f, 100.0f));
        auto player2 = std::make_unique<Player>(2, Vec2(500.0f, 500.0f));
        grid.insert(player1.get());
        grid.insert(player2.get());
        
        // Test zero radius
        auto zeroResults = grid.queryArea(Vec2(100.0f, 100.0f), 0.0f);
        assert(zeroResults.empty());
        std::cout << "  ✓ Zero radius returns empty results\n";
        
        // Test negative radius
        auto negativeResults = grid.queryArea(Vec2(100.0f, 100.0f), -50.0f);
        assert(negativeResults.empty());
        std::cout << "  ✓ Negative radius returns empty results\n";
        
        // Test empty area (far from entities)
        auto emptyResults = grid.queryArea(Vec2(900.0f, 900.0f), 50.0f);
        assert(emptyResults.empty());
        std::cout << "  ✓ Empty area returns no entities\n";
        
        // Test boundary case - entity exactly at radius distance
        auto boundaryResults = grid.queryArea(Vec2(100.0f, 100.0f), 0.0f);
        assert(boundaryResults.empty()); // Zero radius should return nothing
        
        boundaryResults = grid.queryArea(Vec2(100.0f, 100.0f), 1.0f);
        assert(boundaryResults.size() == 1); // Should find the entity at (100,100)
        std::cout << "  ✓ Boundary cases handled correctly\n";
        
        std::cout << "✓ Property 9.4 verified\n\n";
    }
    
    void testProperty9_LargeRadius() {
        std::cout << "Testing Property 9.5: Large radius includes all entities...\n";
        
        SpatialGrid grid(100.0f, Vec2(0.0f, 0.0f), Vec2(1000.0f, 1000.0f));
        
        // Insert entities across the world
        std::vector<std::unique_ptr<Entity>> entities;
        for (int i = 0; i < 20; ++i) {
            Vec2 position = randomPosition(Vec2(0.0f, 0.0f), Vec2(1000.0f, 1000.0f));
            uint32_t id = 4000 + i;
            
            entities.push_back(std::make_unique<Player>(id, position));
            grid.insert(entities.back().get());
        }
        
        // Query with very large radius from world center
        Vec2 worldCenter(500.0f, 500.0f);
        float largeRadius = 2000.0f; // Much larger than world diagonal
        
        auto results = grid.queryArea(worldCenter, largeRadius);
        
        // Should find all entities
        assert(results.size() == entities.size());
        
        // Verify all entities are found
        std::unordered_set<uint32_t> foundIds;
        for (Entity* entity : results) {
            foundIds.insert(entity->getId());
        }
        
        for (const auto& entity : entities) {
            assert(foundIds.find(entity->getId()) != foundIds.end());
        }
        
        std::cout << "  ✓ Large radius found all " << entities.size() << " entities\n";
        std::cout << "✓ Property 9.5 verified\n\n";
    }
    
    void runAllTests() {
        std::cout << "=== Property 9: Spatial Grid Query Correctness Verification ===\n\n";
        
        testProperty9_AllReturnedEntitiesWithinArea();
        testProperty9_AllEntitiesWithinAreaReturned();
        testProperty9_QueryConsistency();
        testProperty9_EdgeCases();
        testProperty9_LargeRadius();
        
        std::cout << "=== All Property 9 Tests Passed! ===\n";
        std::cout << "Spatial grid query correctness verified across 100+ test cases.\n";
        std::cout << "Requirements 5.3 and 5.5 validated successfully.\n";
    }
};

int main() {
    try {
        PropertyTestRunner runner;
        runner.runAllTests();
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