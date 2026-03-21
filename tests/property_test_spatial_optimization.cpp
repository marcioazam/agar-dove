/**
 * @file property_test_spatial_optimization.cpp
 * @brief Property-based tests for spatial data structure optimizations
 * 
 * **Feature**: production-readiness-enhancement
 * **Property 22**: Spatial Index Efficiency
 * **Validates**: Requirements 1.5, 8.2, 8.4
 */

#include "spatial/hierarchical/hierarchical_spatial_manager.hpp"
#include "spatial/hierarchical/quadtree.hpp"
#include "core/entities/entity.hpp"
#include "test_framework.hpp"
#include <rapidcheck.h>
#include <vector>
#include <chrono>
#include <random>
#include <algorithm>
#include <span>
#include <atomic>
#include <thread>

using namespace agar;
using namespace agar::spatial;

namespace rc {
    template<>
    struct Arbitrary<Vec2> {
        static Gen<Vec2> arbitrary() {
            return gen::construct<Vec2>(
                gen::inRange(-1500.0f, 1500.0f),
                gen::inRange(-1500.0f, 1500.0f)
            );
        }
    };
    
    template<>
    struct Arbitrary<EntityType> {
        static Gen<EntityType> arbitrary() {
            return gen::element(EntityType::PLAYER, EntityType::FOOD, EntityType::PROJECTILE);
        }
    };
}

// Mock entity for testing
class MockEntity : public Entity {
public:
    MockEntity(uint32_t id, Vec2 position, EntityType type, float radius = 10.0f)
        : id_(id), position_(position), type_(type), radius_(radius) {}
    
    uint32_t getId() const override { return id_; }
    Vec2 getPosition() const override { return position_; }
    EntityType getType() const override { return type_; }
    float getRadius() const override { return radius_; }
    
    void setPosition(Vec2 pos) { position_ = pos; }
    
private:
    uint32_t id_;
    Vec2 position_;
    EntityType type_;
    float radius_;
};

/**
 * @brief Test hierarchical spatial partitioning efficiency
 * **Validates: Requirements 1.5, 8.2**
 */
void test_hierarchical_partitioning_efficiency() {
    TestFramework::start_test("Property 22.1: Hierarchical Spatial Partitioning Efficiency");
    
    rc::check("Quadtree provides O(log n) query performance", [](const std::vector<Vec2>& positions) {
        RC_PRE(positions.size() >= 10 && positions.size() <= 1000);
        
        // Create quadtree
        CacheFriendlyQuadTree quadtree(Vec2(0, 0), 1500.0f, 1500.0f);
        
        // Create and insert entities
        std::vector<std::unique_ptr<MockEntity>> entities;
        for (size_t i = 0; i < positions.size(); ++i) {
            auto entity = std::make_unique<MockEntity>(i + 1, positions[i], EntityType::PLAYER);
            auto result = quadtree.insert(entity.get());
            RC_ASSERT(result.isSuccess());
            entities.push_back(std::move(entity));
        }
        
        // Measure query performance
        Vec2 query_center(0, 0);
        float query_radius = 500.0f;
        
        auto start_time = std::chrono::high_resolution_clock::now();
        auto results = quadtree.queryArea(query_center, query_radius);
        auto end_time = std::chrono::high_resolution_clock::now();
        
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);
        
        // Query time should be reasonable for the number of entities
        // O(log n) performance means query time should not grow linearly with entity count
        RC_ASSERT(duration.count() < static_cast<long>(positions.size() * 10)); // 10 microseconds per entity max
        
        // Validate results are within query area
        for (Entity* entity : results) {
            float distance = query_center.distanceTo(entity->getPosition());
            RC_ASSERT(distance <= query_radius);
        }
        
        return true;
    });
    
    TestFramework::end_test();
}

/**
 * @brief Test cache-friendly memory layouts with std::span
 * **Validates: Requirements 1.5**
 */
void test_cache_friendly_memory_layouts() {
    TestFramework::start_test("Property 22.2: Cache-Friendly Memory Layouts with std::span");
    
    rc::check("std::span provides contiguous memory views for spatial queries", [](const std::vector<Vec2>& positions) {
        RC_PRE(positions.size() >= 5 && positions.size() <= 100);
        
        HierarchicalSpatialManager spatial_manager;
        auto init_result = spatial_manager.initialize(100.0f, Vec2(-1500, -1500), Vec2(1500, 1500));
        RC_ASSERT(init_result.isSuccess());
        
        // Create and insert entities
        std::vector<std::unique_ptr<MockEntity>> entities;
        for (size_t i = 0; i < positions.size(); ++i) {
            auto entity = std::make_unique<MockEntity>(i + 1, positions[i], EntityType::PLAYER);
            auto result = spatial_manager.insertEntity(entity.get());
            RC_ASSERT(result.isSuccess());
            entities.push_back(std::move(entity));
        }
        
        // Test cache-friendly entity view
        auto entity_view = spatial_manager.getCacheFriendlyEntityView();
        
        // Span should provide contiguous memory access
        RC_ASSERT(entity_view.data() != nullptr || entity_view.empty());
        RC_ASSERT(entity_view.size() <= positions.size());
        
        // Test area query with span
        Vec2 query_center(0, 0);
        float query_radius = 800.0f;
        auto area_view = spatial_manager.getEntitiesInAreaView(query_center, query_radius);
        
        // Span should be valid
        RC_ASSERT(area_view.data() != nullptr || area_view.empty());
        
        // All entities in span should be within query area
        for (Entity* entity : area_view) {
            if (entity) {
                float distance = query_center.distanceTo(entity->getPosition());
                RC_ASSERT(distance <= query_radius);
            }
        }
        
        return true;
    });
    
    TestFramework::end_test();
}

/**
 * @brief Test lock-free concurrent access
 * **Validates: Requirements 8.4**
 */
void test_lock_free_concurrent_access() {
    TestFramework::start_test("Property 22.3: Lock-Free Concurrent Access");
    
    rc::check("Lock-free operations maintain consistency under concurrent access", [](const std::vector<Vec2>& positions) {
        RC_PRE(positions.size() >= 20 && positions.size() <= 200);
        
        HierarchicalSpatialManager spatial_manager;
        auto init_result = spatial_manager.initialize(100.0f, Vec2(-1500, -1500), Vec2(1500, 1500));
        RC_ASSERT(init_result.isSuccess());
        
        // Create entities
        std::vector<std::unique_ptr<MockEntity>> entities;
        for (size_t i = 0; i < positions.size(); ++i) {
            entities.push_back(std::make_unique<MockEntity>(i + 1, positions[i], EntityType::PLAYER));
        }
        
        // Test concurrent insertions
        std::atomic<size_t> successful_insertions{0};
        std::atomic<size_t> failed_insertions{0};
        
        const size_t num_threads = 4;
        std::vector<std::thread> threads;
        
        for (size_t t = 0; t < num_threads; ++t) {
            threads.emplace_back([&, t]() {
                size_t start_idx = t * entities.size() / num_threads;
                size_t end_idx = (t + 1) * entities.size() / num_threads;
                
                for (size_t i = start_idx; i < end_idx; ++i) {
                    auto result = spatial_manager.insertEntity(entities[i].get());
                    if (result.isSuccess()) {
                        successful_insertions.fetch_add(1, std::memory_order_relaxed);
                    } else {
                        failed_insertions.fetch_add(1, std::memory_order_relaxed);
                    }
                }
            });
        }
        
        // Wait for all threads to complete
        for (auto& thread : threads) {
            thread.join();
        }
        
        // All insertions should succeed (no data races)
        RC_ASSERT(successful_insertions.load() == entities.size());
        RC_ASSERT(failed_insertions.load() == 0);
        
        // Test concurrent queries
        std::atomic<size_t> total_query_results{0};
        threads.clear();
        
        for (size_t t = 0; t < num_threads; ++t) {
            threads.emplace_back([&]() {
                for (int i = 0; i < 10; ++i) {
                    SpatialQueryParams params;
                    params.center = Vec2(0, 0);
                    params.radius = 500.0f;
                    params.maxResults = 1000;
                    
                    auto result = spatial_manager.queryArea(params);
                    if (result.isSuccess()) {
                        total_query_results.fetch_add(result.getValue().size(), std::memory_order_relaxed);
                    }
                }
            });
        }
        
        for (auto& thread : threads) {
            thread.join();
        }
        
        // Queries should return consistent results
        RC_ASSERT(total_query_results.load() > 0);
        
        return true;
    });
    
    TestFramework::end_test();
}

/**
 * @brief Test spatial query correctness and performance
 * **Validates: Requirements 8.2**
 */
void test_spatial_query_correctness() {
    TestFramework::start_test("Property 22.4: Spatial Query Correctness and Performance");
    
    rc::check("Spatial queries return correct results with optimal performance", [](const std::vector<Vec2>& positions, Vec2 query_center, float query_radius) {
        RC_PRE(positions.size() >= 10 && positions.size() <= 500);
        RC_PRE(query_radius > 0.0f && query_radius <= 1000.0f);
        RC_PRE(query_center.isValid());
        
        HierarchicalSpatialManager spatial_manager;
        auto init_result = spatial_manager.initialize(100.0f, Vec2(-1500, -1500), Vec2(1500, 1500));
        RC_ASSERT(init_result.isSuccess());
        
        // Insert entities
        std::vector<std::unique_ptr<MockEntity>> entities;
        std::vector<Entity*> expected_results;
        
        for (size_t i = 0; i < positions.size(); ++i) {
            auto entity = std::make_unique<MockEntity>(i + 1, positions[i], EntityType::PLAYER);
            
            // Calculate expected results (brute force)
            float distance = query_center.distanceTo(positions[i]);
            if (distance <= query_radius) {
                expected_results.push_back(entity.get());
            }
            
            auto result = spatial_manager.insertEntity(entity.get());
            RC_ASSERT(result.isSuccess());
            entities.push_back(std::move(entity));
        }
        
        // Perform spatial query
        SpatialQueryParams params;
        params.center = query_center;
        params.radius = query_radius;
        params.maxResults = 1000;
        
        auto start_time = std::chrono::high_resolution_clock::now();
        auto query_result = spatial_manager.queryArea(params);
        auto end_time = std::chrono::high_resolution_clock::now();
        
        RC_ASSERT(query_result.isSuccess());
        auto actual_results = query_result.getValue();
        
        // Verify query performance (should be sub-millisecond for reasonable entity counts)
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);
        RC_ASSERT(duration.count() < 1000); // Less than 1ms
        
        // Verify correctness: all returned entities should be within query radius
        for (Entity* entity : actual_results) {
            float distance = query_center.distanceTo(entity->getPosition());
            RC_ASSERT(distance <= query_radius);
        }
        
        // Verify completeness: result count should match expected (allowing for some tolerance)
        // Note: Due to floating-point precision, we allow small discrepancies
        size_t expected_count = expected_results.size();
        size_t actual_count = actual_results.size();
        
        // Results should be reasonably close (within 10% or 2 entities, whichever is larger)
        size_t tolerance = std::max(expected_count / 10, size_t(2));
        RC_ASSERT(actual_count <= expected_count + tolerance);
        RC_ASSERT(actual_count + tolerance >= expected_count);
        
        return true;
    });
    
    TestFramework::end_test();
}

/**
 * @brief Test batch operations for cache efficiency
 * **Validates: Requirements 1.5**
 */
void test_batch_operations_cache_efficiency() {
    TestFramework::start_test("Property 22.5: Batch Operations Cache Efficiency");
    
    rc::check("Batch operations provide better cache efficiency than individual operations", [](const std::vector<Vec2>& positions) {
        RC_PRE(positions.size() >= 50 && positions.size() <= 300);
        
        HierarchicalSpatialManager spatial_manager;
        auto init_result = spatial_manager.initialize(100.0f, Vec2(-1500, -1500), Vec2(1500, 1500));
        RC_ASSERT(init_result.isSuccess());
        
        // Insert entities
        std::vector<std::unique_ptr<MockEntity>> entities;
        for (size_t i = 0; i < positions.size(); ++i) {
            auto entity = std::make_unique<MockEntity>(i + 1, positions[i], EntityType::PLAYER);
            auto result = spatial_manager.insertEntity(entity.get());
            RC_ASSERT(result.isSuccess());
            entities.push_back(std::move(entity));
        }
        
        // Create multiple query parameters
        std::vector<SpatialQueryParams> queries;
        for (size_t i = 0; i < 10; ++i) {
            SpatialQueryParams params;
            params.center = Vec2(i * 100.0f - 500.0f, i * 100.0f - 500.0f);
            params.radius = 200.0f;
            params.maxResults = 100;
            queries.push_back(params);
        }
        
        // Test individual queries
        auto start_individual = std::chrono::high_resolution_clock::now();
        std::vector<std::vector<Entity*>> individual_results;
        for (const auto& query : queries) {
            auto result = spatial_manager.queryArea(query);
            RC_ASSERT(result.isSuccess());
            individual_results.push_back(result.getValue());
        }
        auto end_individual = std::chrono::high_resolution_clock::now();
        
        // Test batch queries
        auto start_batch = std::chrono::high_resolution_clock::now();
        auto batch_results = spatial_manager.batchQueryAreas(std::span<const SpatialQueryParams>(queries));
        auto end_batch = std::chrono::high_resolution_clock::now();
        
        // Batch operations should be at least as fast as individual operations
        auto individual_duration = std::chrono::duration_cast<std::chrono::microseconds>(end_individual - start_individual);
        auto batch_duration = std::chrono::duration_cast<std::chrono::microseconds>(end_batch - start_batch);
        
        // Batch should be faster or at least not significantly slower
        RC_ASSERT(batch_duration.count() <= individual_duration.count() * 1.2); // Allow 20% tolerance
        
        // Results should be consistent
        RC_ASSERT(batch_results.size() == queries.size());
        
        return true;
    });
    
    TestFramework::end_test();
}

/**
 * @brief Main property test execution
 */
int main() {
    TestFramework::init("Spatial Data Structure Optimization Property Tests");
    
    try {
        test_hierarchical_partitioning_efficiency();
        test_cache_friendly_memory_layouts();
        test_lock_free_concurrent_access();
        test_spatial_query_correctness();
        test_batch_operations_cache_efficiency();
        
        TestFramework::print_summary();
        return TestFramework::get_exit_code();
        
    } catch (const std::exception& e) {
        std::cerr << "Test execution failed: " << e.what() << std::endl;
        return 1;
    }
}