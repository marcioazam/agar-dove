/**
 * @file hierarchical_spatial_manager.hpp
 * @brief Enhanced spatial manager with hierarchical partitioning and cache optimization
 * 
 * Integrates cache-friendly quadtree with lock-free operations and std::span
 * memory views for optimal performance in concurrent game server environments.
 */

#pragma once

#include "spatial/spatial_manager.hpp"
#include "spatial/hierarchical/quadtree.hpp"
#include <memory>
#include <span>
#include <atomic>
#include <vector>

namespace agar::spatial {

/**
 * @brief Enhanced spatial manager with hierarchical partitioning
 * 
 * Provides cache-friendly spatial operations using quadtree partitioning
 * with lock-free concurrent access and optimized memory layouts.
 */
class HierarchicalSpatialManager : public ISpatialManager {
public:
    /**
     * @brief Construct hierarchical spatial manager
     */
    HierarchicalSpatialManager();
    
    /**
     * @brief Destructor
     */
    ~HierarchicalSpatialManager() override = default;
    
    // ISpatialManager interface implementation
    Result<void, std::string> initialize(float cellSize, const Vec2& worldMin, const Vec2& worldMax) override;
    Result<void, std::string> insertEntity(Entity* entity) override;
    Result<void, std::string> removeEntity(uint32_t entityId) override;
    Result<void, std::string> updateEntity(Entity* entity, const Vec2& oldPosition, const Vec2& newPosition) override;
    Result<std::vector<Entity*>, std::string> queryArea(const SpatialQueryParams& params) override;
    Result<std::vector<uint32_t>, std::string> detectCollisions(const CollisionParams& params) override;
    Result<bool, std::string> isPositionOccupied(const Vec2& position, float radius, uint32_t excludeEntityId = 0) override;
    Result<Vec2, std::string> findValidSpawnPosition(float radius, float margin = 0.0f, int maxAttempts = 100) override;
    Result<std::vector<Entity*>, std::string> getVisibleEntities(uint32_t playerId, float aoiRadius) override;
    SpatialStats getStats() const override;
    void clear() override;
    Result<void, std::string> validateSpatialIndex() const override;
    
    /**
     * @brief Enhanced operations with cache-friendly memory views
     */
    
    /**
     * @brief Get contiguous memory view of entities in area (cache-friendly)
     * @param center Query center
     * @param radius Query radius
     * @return Span of entities for efficient iteration
     */
    std::span<Entity* const> getEntitiesInAreaView(Vec2 center, float radius) const;
    
    /**
     * @brief Batch query multiple areas efficiently
     * @param queries Vector of query parameters
     * @return Vector of result spans for each query
     */
    std::vector<std::span<Entity* const>> batchQueryAreas(
        std::span<const SpatialQueryParams> queries) const;
    
    /**
     * @brief Get memory-optimized entity layout for cache-friendly processing
     * @return Span of all entities organized for optimal cache access
     */
    std::span<Entity* const> getCacheFriendlyEntityView() const;
    
    /**
     * @brief Advanced collision detection with spatial coherence optimization
     * @param entities Span of entities to check collisions for
     * @param results Output span for collision results
     * @return Number of collisions detected
     */
    size_t detectBatchCollisions(std::span<Entity* const> entities, 
                                std::span<std::vector<uint32_t>> results) const;
    
    /**
     * @brief Get detailed performance metrics
     */
    struct HierarchicalStats {
        SpatialStats base_stats;
        size_t quadtree_nodes;
        size_t quadtree_depth;
        float cache_hit_ratio;
        size_t lock_free_operations;
        size_t memory_fragmentation_percent;
        std::chrono::microseconds avg_query_time;
    };
    
    HierarchicalStats getHierarchicalStats() const;
    
    /**
     * @brief Optimize spatial structure for current entity distribution
     * @return Result indicating optimization success
     */
    Result<void, std::string> optimizeForCurrentDistribution();
    
    /**
     * @brief Enable/disable performance monitoring
     * @param enabled Whether to enable detailed performance tracking
     */
    void setPerformanceMonitoring(bool enabled);

private:
    // Core spatial structure
    std::unique_ptr<CacheFriendlyQuadTree> quadtree_;
    std::unique_ptr<LockFreeSpatialHash> spatial_hash_;
    
    // Entity management with cache-friendly layout
    mutable std::vector<Entity*> entity_cache_; // Cache-friendly entity storage
    mutable std::atomic<bool> cache_dirty_{true};
    mutable std::mutex cache_mutex_; // Only for cache rebuilding
    
    // Configuration
    Vec2 world_min_;
    Vec2 world_max_;
    float cell_size_;
    bool initialized_{false};
    
    // Performance monitoring
    std::atomic<bool> performance_monitoring_{false};
    mutable std::atomic<uint64_t> query_count_{0};
    mutable std::atomic<uint64_t> total_query_time_us_{0};
    mutable std::atomic<uint64_t> cache_hits_{0};
    mutable std::atomic<uint64_t> cache_misses_{0};
    
    // Statistics
    mutable SpatialStats stats_;
    mutable std::mutex stats_mutex_;
    
    /**
     * @brief Rebuild entity cache for optimal memory layout
     */
    void rebuildEntityCache() const;
    
    /**
     * @brief Update performance metrics
     */
    void updatePerformanceMetrics(std::chrono::microseconds query_time, bool cache_hit) const;
    
    /**
     * @brief Filter entities by type efficiently
     */
    std::vector<Entity*> filterEntitiesByType(std::span<Entity* const> entities, EntityType entityType) const;
    
    /**
     * @brief Check circle-circle collision with SIMD optimization
     */
    bool checkCircleCollisionSIMD(const Vec2& pos1, float radius1, const Vec2& pos2, float radius2) const;
    
    /**
     * @brief Validate query parameters
     */
    Result<void, std::string> validateQueryParams(const SpatialQueryParams& params) const;
    
    /**
     * @brief Validate collision parameters
     */
    Result<void, std::string> validateCollisionParams(const CollisionParams& params) const;
    
    /**
     * @brief Generate random position within world bounds
     */
    Vec2 generateRandomPosition(float margin) const;
};

/**
 * @brief Factory function for creating hierarchical spatial manager
 * @return Unique pointer to hierarchical spatial manager
 */
std::unique_ptr<ISpatialManager> createHierarchicalSpatialManager();

} // namespace agar::spatial