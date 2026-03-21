/**
 * @file quadtree.hpp
 * @brief Cache-friendly hierarchical spatial partitioning using quadtree
 * 
 * Implements a lock-free quadtree with optimized memory layouts for
 * high-performance spatial queries in concurrent game server environments.
 */

#pragma once

#include "core/entities/entity.hpp"
#include "agar_server/vec2.hpp"
#include "agar_server/result.hpp"
#include <vector>
#include <array>
#include <memory>
#include <atomic>
#include <span>
#include <cstdint>
#include <algorithm>
#include <immintrin.h> // For cache prefetch hints

namespace agar::spatial {

/**
 * @brief Cache-aligned quadtree node for optimal memory access patterns
 * 
 * Uses structure-of-arrays layout and cache line alignment to minimize
 * cache misses during spatial traversal operations.
 */
struct alignas(64) QuadTreeNode {
    // Spatial bounds (cache line 1)
    Vec2 center;
    float half_width;
    float half_height;
    
    // Node metadata (cache line 1 continued)
    std::atomic<uint32_t> entity_count{0};
    std::atomic<bool> is_leaf{true};
    uint16_t depth;
    uint16_t max_entities;
    
    // Child node indices (cache line 1 continued)
    std::atomic<uint32_t> children[4]{0, 0, 0, 0}; // NW, NE, SW, SE
    
    // Entity storage (cache line 2)
    static constexpr size_t MAX_ENTITIES_PER_NODE = 8;
    std::array<std::atomic<Entity*>, MAX_ENTITIES_PER_NODE> entities;
    
    QuadTreeNode() = default;
    
    QuadTreeNode(Vec2 center, float half_width, float half_height, uint16_t depth = 0)
        : center(center), half_width(half_width), half_height(half_height), depth(depth), max_entities(MAX_ENTITIES_PER_NODE) {
        for (auto& entity : entities) {
            entity.store(nullptr, std::memory_order_relaxed);
        }
    }
    
    /**
     * @brief Check if point is within node bounds
     */
    bool contains(Vec2 point) const noexcept {
        return point.x >= (center.x - half_width) && point.x <= (center.x + half_width) &&
               point.y >= (center.y - half_height) && point.y <= (center.y + half_height);
    }
    
    /**
     * @brief Check if circle intersects with node bounds
     */
    bool intersects(Vec2 circle_center, float radius) const noexcept {
        // Find closest point on rectangle to circle center
        Vec2 closest = Vec2(
            std::clamp(circle_center.x, center.x - half_width, center.x + half_width),
            std::clamp(circle_center.y, center.y - half_height, center.y + half_height)
        );
        
        // Check if closest point is within circle
        return circle_center.distanceSquaredTo(closest) <= radius * radius;
    }
    
    /**
     * @brief Get quadrant index for a point
     */
    uint8_t getQuadrant(Vec2 point) const noexcept {
        uint8_t quadrant = 0;
        if (point.x > center.x) quadrant |= 1; // East
        if (point.y > center.y) quadrant |= 2; // South
        return quadrant;
    }
};

/**
 * @brief Lock-free hierarchical quadtree with cache-friendly memory layout
 * 
 * Provides O(log n) spatial queries with minimal cache misses and
 * lock-free concurrent access for high-performance game servers.
 */
class CacheFriendlyQuadTree {
public:
    static constexpr uint16_t MAX_DEPTH = 12;
    static constexpr uint32_t INITIAL_NODE_CAPACITY = 1024;
    
    /**
     * @brief Construct quadtree with specified bounds
     */
    explicit CacheFriendlyQuadTree(Vec2 center, float half_width, float half_height);
    
    /**
     * @brief Destructor
     */
    ~CacheFriendlyQuadTree() = default;
    
    // Non-copyable but movable
    CacheFriendlyQuadTree(const CacheFriendlyQuadTree&) = delete;
    CacheFriendlyQuadTree& operator=(const CacheFriendlyQuadTree&) = delete;
    CacheFriendlyQuadTree(CacheFriendlyQuadTree&&) = default;
    CacheFriendlyQuadTree& operator=(CacheFriendlyQuadTree&&) = default;
    
    /**
     * @brief Insert entity into quadtree (lock-free)
     */
    Result<void, std::string> insert(Entity* entity);
    
    /**
     * @brief Remove entity from quadtree (lock-free)
     */
    Result<void, std::string> remove(uint32_t entity_id);
    
    /**
     * @brief Update entity position (lock-free)
     */
    Result<void, std::string> update(Entity* entity, Vec2 old_position, Vec2 new_position);
    
    /**
     * @brief Query entities in circular area with cache-friendly traversal
     */
    std::vector<Entity*> queryArea(Vec2 center, float radius) const;
    
    /**
     * @brief Query entities in rectangular area
     */
    std::vector<Entity*> queryRect(Vec2 min_bounds, Vec2 max_bounds) const;
    
    /**
     * @brief Get contiguous memory view of all entities (for cache-friendly iteration)
     */
    std::span<Entity* const> getEntitiesView() const;
    
    /**
     * @brief Get memory usage statistics
     */
    struct MemoryStats {
        size_t total_nodes;
        size_t active_nodes;
        size_t total_entities;
        size_t memory_bytes;
        float cache_efficiency; // Estimated cache hit ratio
    };
    
    MemoryStats getMemoryStats() const;
    
    /**
     * @brief Clear all entities (lock-free)
     */
    void clear();
    
    /**
     * @brief Validate tree structure integrity
     */
    Result<void, std::string> validate() const;

private:
    // Node storage with cache-friendly layout
    std::vector<QuadTreeNode> nodes_;
    std::atomic<uint32_t> node_count_{1}; // Root node at index 0
    std::atomic<uint32_t> entity_count_{0};
    
    // Entity lookup for fast removal/updates
    mutable std::vector<std::atomic<uint32_t>> entity_to_node_; // Maps entity ID to node index
    std::atomic<uint32_t> max_entity_id_{0};
    
    // Tree configuration
    const uint16_t max_depth_;
    const uint32_t max_entities_per_node_;
    
    /**
     * @brief Allocate new node (lock-free)
     */
    uint32_t allocateNode(Vec2 center, float half_width, float half_height, uint16_t depth);
    
    /**
     * @brief Split node into quadrants (lock-free)
     */
    bool splitNode(uint32_t node_index);
    
    /**
     * @brief Insert entity into specific node (lock-free)
     */
    Result<void, std::string> insertIntoNode(uint32_t node_index, Entity* entity);
    
    /**
     * @brief Remove entity from specific node (lock-free)
     */
    bool removeFromNode(uint32_t node_index, uint32_t entity_id);
    
    /**
     * @brief Query entities in node with cache prefetching
     */
    void queryNode(uint32_t node_index, Vec2 query_center, float radius, 
                   std::vector<Entity*>& results) const;
    
    /**
     * @brief Update entity-to-node mapping
     */
    void updateEntityMapping(uint32_t entity_id, uint32_t node_index);
    
    /**
     * @brief Prefetch cache lines for node traversal
     */
    void prefetchNode(uint32_t node_index) const {
        if (node_index < nodes_.size()) {
            _mm_prefetch(reinterpret_cast<const char*>(&nodes_[node_index]), _MM_HINT_T0);
        }
    }
    
    /**
     * @brief Validate node structure recursively
     */
    Result<void, std::string> validateNode(uint32_t node_index, uint16_t expected_depth) const;
};

/**
 * @brief Lock-free spatial hash for fast entity lookup
 * 
 * Complements the quadtree with O(1) entity location for updates/removals.
 */
class LockFreeSpatialHash {
public:
    static constexpr size_t HASH_TABLE_SIZE = 8192; // Power of 2 for fast modulo
    
    explicit LockFreeSpatialHash();
    
    /**
     * @brief Insert entity-to-node mapping
     */
    void insert(uint32_t entity_id, uint32_t node_index);
    
    /**
     * @brief Remove entity mapping
     */
    void remove(uint32_t entity_id);
    
    /**
     * @brief Find node index for entity
     */
    uint32_t find(uint32_t entity_id) const;
    
    /**
     * @brief Clear all mappings
     */
    void clear();

private:
    struct HashEntry {
        std::atomic<uint32_t> entity_id{0};
        std::atomic<uint32_t> node_index{0};
        std::atomic<HashEntry*> next{nullptr};
    };
    
    std::array<std::atomic<HashEntry*>, HASH_TABLE_SIZE> table_;
    std::vector<std::unique_ptr<HashEntry>> entry_pool_;
    std::atomic<size_t> pool_index_{0};
    
    /**
     * @brief Hash function for entity IDs
     */
    size_t hash(uint32_t entity_id) const noexcept {
        // FNV-1a hash for good distribution
        constexpr uint32_t FNV_PRIME = 16777619u;
        constexpr uint32_t FNV_OFFSET = 2166136261u;
        
        uint32_t hash_val = FNV_OFFSET;
        hash_val ^= entity_id;
        hash_val *= FNV_PRIME;
        
        return hash_val & (HASH_TABLE_SIZE - 1);
    }
    
    /**
     * @brief Allocate hash entry from pool
     */
    HashEntry* allocateEntry();
};

} // namespace agar::spatial