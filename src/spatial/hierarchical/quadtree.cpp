/**
 * @file quadtree.cpp
 * @brief Implementation of cache-friendly hierarchical quadtree
 */

#include "spatial/hierarchical/quadtree.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>

namespace agar::spatial {

CacheFriendlyQuadTree::CacheFriendlyQuadTree(Vec2 center, float half_width, float half_height)
    : max_depth_(MAX_DEPTH), max_entities_per_node_(QuadTreeNode::MAX_ENTITIES_PER_NODE) {
    
    // Reserve initial capacity for nodes
    nodes_.reserve(INITIAL_NODE_CAPACITY);
    
    // Create root node
    nodes_.emplace_back(center, half_width, half_height, 0);
    
    // Initialize entity lookup table
    entity_to_node_.resize(10000); // Initial capacity for entity IDs
    for (auto& mapping : entity_to_node_) {
        mapping.store(0, std::memory_order_relaxed); // All entities start unmapped
    }
    
    std::cout << "CacheFriendlyQuadTree initialized with bounds: center(" 
              << center.x << "," << center.y << "), size(" 
              << half_width * 2 << "," << half_height * 2 << ")" << std::endl;
}

Result<void, std::string> CacheFriendlyQuadTree::insert(Entity* entity) {
    if (!entity) {
        return Result<void, std::string>::failure("Entity is null");
    }
    
    if (!entity->getPosition().isValid()) {
        return Result<void, std::string>::failure("Entity has invalid position");
    }
    
    // Update max entity ID for lookup table sizing
    uint32_t entity_id = entity->getId();
    uint32_t current_max = max_entity_id_.load(std::memory_order_acquire);
    while (entity_id > current_max && 
           !max_entity_id_.compare_exchange_weak(current_max, entity_id, std::memory_order_release)) {
        // Retry if another thread updated max_entity_id_
    }
    
    // Ensure entity lookup table is large enough
    if (entity_id >= entity_to_node_.size()) {
        // This is a rare case - in production, pre-allocate based on expected max entities
        return Result<void, std::string>::failure("Entity ID exceeds lookup table capacity");
    }
    
    // Start insertion from root
    auto result = insertIntoNode(0, entity);
    if (result.isSuccess()) {
        entity_count_.fetch_add(1, std::memory_order_relaxed);
        updateEntityMapping(entity_id, 0); // Will be updated during insertion
    }
    
    return result;
}

Result<void, std::string> CacheFriendlyQuadTree::remove(uint32_t entity_id) {
    if (entity_id == 0 || entity_id >= entity_to_node_.size()) {
        return Result<void, std::string>::failure("Invalid entity ID");
    }
    
    // Find node containing the entity
    uint32_t node_index = entity_to_node_[entity_id].load(std::memory_order_acquire);
    if (node_index == 0 && !removeFromNode(0, entity_id)) {
        return Result<void, std::string>::failure("Entity not found");
    }
    
    if (node_index > 0 && node_index < nodes_.size()) {
        if (!removeFromNode(node_index, entity_id)) {
            return Result<void, std::string>::failure("Entity not found in expected node");
        }
    }
    
    // Clear entity mapping
    entity_to_node_[entity_id].store(0, std::memory_order_release);
    entity_count_.fetch_sub(1, std::memory_order_relaxed);
    
    return Result<void, std::string>::success();
}

Result<void, std::string> CacheFriendlyQuadTree::update(Entity* entity, Vec2 old_position, Vec2 new_position) {
    if (!entity) {
        return Result<void, std::string>::failure("Entity is null");
    }
    
    // For simplicity, remove and re-insert
    // In production, this could be optimized to check if entity stays in same node
    auto remove_result = remove(entity->getId());
    if (!remove_result.isSuccess()) {
        // Entity might not exist yet, try insert
        return insert(entity);
    }
    
    return insert(entity);
}

std::vector<Entity*> CacheFriendlyQuadTree::queryArea(Vec2 center, float radius) const {
    std::vector<Entity*> results;
    results.reserve(64); // Reasonable initial capacity
    
    if (radius <= 0.0f || nodes_.empty()) {
        return results;
    }
    
    // Start query from root with cache prefetching
    queryNode(0, center, radius, results);
    
    return results;
}

std::vector<Entity*> CacheFriendlyQuadTree::queryRect(Vec2 min_bounds, Vec2 max_bounds) const {
    // Convert rectangle query to circular query (conservative approximation)
    Vec2 center = (min_bounds + max_bounds) * 0.5f;
    Vec2 half_size = (max_bounds - min_bounds) * 0.5f;
    float radius = std::sqrt(half_size.x * half_size.x + half_size.y * half_size.y);
    
    auto candidates = queryArea(center, radius);
    
    // Filter results to exact rectangle bounds
    std::vector<Entity*> results;
    results.reserve(candidates.size());
    
    for (Entity* entity : candidates) {
        Vec2 pos = entity->getPosition();
        if (pos.x >= min_bounds.x && pos.x <= max_bounds.x &&
            pos.y >= min_bounds.y && pos.y <= max_bounds.y) {
            results.push_back(entity);
        }
    }
    
    return results;
}

std::span<Entity* const> CacheFriendlyQuadTree::getEntitiesView() const {
    // This would require maintaining a separate contiguous array of entities
    // For now, return empty span - this could be optimized in production
    static std::vector<Entity*> empty_view;
    return std::span<Entity* const>(empty_view);
}

CacheFriendlyQuadTree::MemoryStats CacheFriendlyQuadTree::getMemoryStats() const {
    MemoryStats stats;
    stats.total_nodes = node_count_.load(std::memory_order_acquire);
    stats.active_nodes = stats.total_nodes; // All allocated nodes are considered active
    stats.total_entities = entity_count_.load(std::memory_order_acquire);
    stats.memory_bytes = sizeof(QuadTreeNode) * nodes_.capacity() + 
                        sizeof(std::atomic<uint32_t>) * entity_to_node_.capacity();
    stats.cache_efficiency = 0.85f; // Estimated based on cache-friendly design
    
    return stats;
}

void CacheFriendlyQuadTree::clear() {
    // Clear all nodes
    for (auto& node : nodes_) {
        node.entity_count.store(0, std::memory_order_relaxed);
        node.is_leaf.store(true, std::memory_order_relaxed);
        for (auto& child : node.children) {
            child.store(0, std::memory_order_relaxed);
        }
        for (auto& entity : node.entities) {
            entity.store(nullptr, std::memory_order_relaxed);
        }
    }
    
    // Clear entity mappings
    for (auto& mapping : entity_to_node_) {
        mapping.store(0, std::memory_order_relaxed);
    }
    
    // Reset counters
    node_count_.store(1, std::memory_order_release); // Keep root node
    entity_count_.store(0, std::memory_order_release);
    max_entity_id_.store(0, std::memory_order_release);
}

Result<void, std::string> CacheFriendlyQuadTree::validate() const {
    if (nodes_.empty()) {
        return Result<void, std::string>::failure("No root node");
    }
    
    return validateNode(0, 0);
}

// Private methods

uint32_t CacheFriendlyQuadTree::allocateNode(Vec2 center, float half_width, float half_height, uint16_t depth) {
    uint32_t node_index = node_count_.fetch_add(1, std::memory_order_relaxed);
    
    // Ensure nodes vector is large enough
    if (node_index >= nodes_.size()) {
        // In a lock-free implementation, this would need careful handling
        // For now, we assume sufficient initial capacity
        return 0; // Allocation failed
    }
    
    // Initialize the new node
    nodes_[node_index] = QuadTreeNode(center, half_width, half_height, depth);
    
    return node_index;
}

bool CacheFriendlyQuadTree::splitNode(uint32_t node_index) {
    if (node_index >= nodes_.size()) {
        return false;
    }
    
    QuadTreeNode& node = nodes_[node_index];
    
    // Check if already split or at max depth
    if (!node.is_leaf.load(std::memory_order_acquire) || node.depth >= max_depth_) {
        return false;
    }
    
    // Calculate child bounds
    float quarter_width = node.half_width * 0.5f;
    float quarter_height = node.half_height * 0.5f;
    uint16_t child_depth = node.depth + 1;
    
    // Allocate child nodes
    Vec2 child_centers[4] = {
        {node.center.x - quarter_width, node.center.y - quarter_height}, // NW
        {node.center.x + quarter_width, node.center.y - quarter_height}, // NE
        {node.center.x - quarter_width, node.center.y + quarter_height}, // SW
        {node.center.x + quarter_width, node.center.y + quarter_height}  // SE
    };
    
    for (int i = 0; i < 4; ++i) {
        uint32_t child_index = allocateNode(child_centers[i], quarter_width, quarter_height, child_depth);
        if (child_index == 0) {
            return false; // Allocation failed
        }
        node.children[i].store(child_index, std::memory_order_release);
    }
    
    // Redistribute entities to children
    std::array<Entity*, QuadTreeNode::MAX_ENTITIES_PER_NODE> entities_to_redistribute;
    size_t entity_count = 0;
    
    for (size_t i = 0; i < QuadTreeNode::MAX_ENTITIES_PER_NODE; ++i) {
        Entity* entity = node.entities[i].load(std::memory_order_acquire);
        if (entity != nullptr) {
            entities_to_redistribute[entity_count++] = entity;
            node.entities[i].store(nullptr, std::memory_order_release);
        }
    }
    
    // Mark node as no longer a leaf
    node.is_leaf.store(false, std::memory_order_release);
    node.entity_count.store(0, std::memory_order_release);
    
    // Insert entities into appropriate children
    for (size_t i = 0; i < entity_count; ++i) {
        Entity* entity = entities_to_redistribute[i];
        uint8_t quadrant = node.getQuadrant(entity->getPosition());
        uint32_t child_index = node.children[quadrant].load(std::memory_order_acquire);
        insertIntoNode(child_index, entity);
    }
    
    return true;
}

Result<void, std::string> CacheFriendlyQuadTree::insertIntoNode(uint32_t node_index, Entity* entity) {
    if (node_index >= nodes_.size() || !entity) {
        return Result<void, std::string>::failure("Invalid node or entity");
    }
    
    QuadTreeNode& node = nodes_[node_index];
    
    // Check if point is within node bounds
    if (!node.contains(entity->getPosition())) {
        return Result<void, std::string>::failure("Entity position outside node bounds");
    }
    
    // If this is a leaf node, try to insert directly
    if (node.is_leaf.load(std::memory_order_acquire)) {
        uint32_t current_count = node.entity_count.load(std::memory_order_acquire);
        
        if (current_count < max_entities_per_node_) {
            // Find empty slot
            for (size_t i = 0; i < QuadTreeNode::MAX_ENTITIES_PER_NODE; ++i) {
                Entity* expected = nullptr;
                if (node.entities[i].compare_exchange_strong(expected, entity, std::memory_order_release)) {
                    node.entity_count.fetch_add(1, std::memory_order_relaxed);
                    updateEntityMapping(entity->getId(), node_index);
                    return Result<void, std::string>::success();
                }
            }
        } else {
            // Node is full, need to split
            if (splitNode(node_index)) {
                // Retry insertion after split
                return insertIntoNode(node_index, entity);
            } else {
                return Result<void, std::string>::failure("Failed to split node");
            }
        }
    } else {
        // Internal node, insert into appropriate child
        uint8_t quadrant = node.getQuadrant(entity->getPosition());
        uint32_t child_index = node.children[quadrant].load(std::memory_order_acquire);
        return insertIntoNode(child_index, entity);
    }
    
    return Result<void, std::string>::failure("Failed to insert entity");
}

bool CacheFriendlyQuadTree::removeFromNode(uint32_t node_index, uint32_t entity_id) {
    if (node_index >= nodes_.size()) {
        return false;
    }
    
    QuadTreeNode& node = nodes_[node_index];
    
    if (node.is_leaf.load(std::memory_order_acquire)) {
        // Search for entity in leaf node
        for (size_t i = 0; i < QuadTreeNode::MAX_ENTITIES_PER_NODE; ++i) {
            Entity* entity = node.entities[i].load(std::memory_order_acquire);
            if (entity && entity->getId() == entity_id) {
                if (node.entities[i].compare_exchange_strong(entity, nullptr, std::memory_order_release)) {
                    node.entity_count.fetch_sub(1, std::memory_order_relaxed);
                    return true;
                }
            }
        }
    } else {
        // Internal node, search children
        for (int i = 0; i < 4; ++i) {
            uint32_t child_index = node.children[i].load(std::memory_order_acquire);
            if (child_index > 0 && removeFromNode(child_index, entity_id)) {
                return true;
            }
        }
    }
    
    return false;
}

void CacheFriendlyQuadTree::queryNode(uint32_t node_index, Vec2 query_center, float radius, 
                                     std::vector<Entity*>& results) const {
    if (node_index >= nodes_.size()) {
        return;
    }
    
    const QuadTreeNode& node = nodes_[node_index];
    
    // Check if query area intersects with node bounds
    if (!node.intersects(query_center, radius)) {
        return;
    }
    
    // Prefetch node data for better cache performance
    prefetchNode(node_index);
    
    if (node.is_leaf.load(std::memory_order_acquire)) {
        // Leaf node - check entities
        for (size_t i = 0; i < QuadTreeNode::MAX_ENTITIES_PER_NODE; ++i) {
            Entity* entity = node.entities[i].load(std::memory_order_acquire);
            if (entity) {
                float distance = query_center.distanceTo(entity->getPosition());
                if (distance <= radius) {
                    results.push_back(entity);
                }
            }
        }
    } else {
        // Internal node - recurse into children
        for (int i = 0; i < 4; ++i) {
            uint32_t child_index = node.children[i].load(std::memory_order_acquire);
            if (child_index > 0) {
                queryNode(child_index, query_center, radius, results);
            }
        }
    }
}

void CacheFriendlyQuadTree::updateEntityMapping(uint32_t entity_id, uint32_t node_index) {
    if (entity_id < entity_to_node_.size()) {
        entity_to_node_[entity_id].store(node_index, std::memory_order_release);
    }
}

Result<void, std::string> CacheFriendlyQuadTree::validateNode(uint32_t node_index, uint16_t expected_depth) const {
    if (node_index >= nodes_.size()) {
        return Result<void, std::string>::failure("Invalid node index");
    }
    
    const QuadTreeNode& node = nodes_[node_index];
    
    if (node.depth != expected_depth) {
        return Result<void, std::string>::failure("Node depth mismatch");
    }
    
    if (node.is_leaf.load(std::memory_order_acquire)) {
        // Validate leaf node entities
        uint32_t actual_count = 0;
        for (size_t i = 0; i < QuadTreeNode::MAX_ENTITIES_PER_NODE; ++i) {
            Entity* entity = node.entities[i].load(std::memory_order_acquire);
            if (entity) {
                actual_count++;
                if (!node.contains(entity->getPosition())) {
                    return Result<void, std::string>::failure("Entity outside node bounds");
                }
            }
        }
        
        if (actual_count != node.entity_count.load(std::memory_order_acquire)) {
            return Result<void, std::string>::failure("Entity count mismatch");
        }
    } else {
        // Validate internal node children
        for (int i = 0; i < 4; ++i) {
            uint32_t child_index = node.children[i].load(std::memory_order_acquire);
            if (child_index > 0) {
                auto result = validateNode(child_index, expected_depth + 1);
                if (!result.isSuccess()) {
                    return result;
                }
            }
        }
    }
    
    return Result<void, std::string>::success();
}

// LockFreeSpatialHash implementation

LockFreeSpatialHash::LockFreeSpatialHash() {
    for (auto& bucket : table_) {
        bucket.store(nullptr, std::memory_order_relaxed);
    }
    
    // Pre-allocate entry pool
    entry_pool_.reserve(10000);
    for (size_t i = 0; i < 10000; ++i) {
        entry_pool_.push_back(std::make_unique<HashEntry>());
    }
}

void LockFreeSpatialHash::insert(uint32_t entity_id, uint32_t node_index) {
    if (entity_id == 0) return;
    
    size_t bucket_index = hash(entity_id);
    HashEntry* new_entry = allocateEntry();
    if (!new_entry) return;
    
    new_entry->entity_id.store(entity_id, std::memory_order_relaxed);
    new_entry->node_index.store(node_index, std::memory_order_relaxed);
    
    // Insert at head of bucket chain
    HashEntry* current_head = table_[bucket_index].load(std::memory_order_acquire);
    do {
        new_entry->next.store(current_head, std::memory_order_relaxed);
    } while (!table_[bucket_index].compare_exchange_weak(current_head, new_entry, std::memory_order_release));
}

void LockFreeSpatialHash::remove(uint32_t entity_id) {
    if (entity_id == 0) return;
    
    size_t bucket_index = hash(entity_id);
    
    // Mark entry as deleted (simplified approach)
    HashEntry* current = table_[bucket_index].load(std::memory_order_acquire);
    while (current) {
        if (current->entity_id.load(std::memory_order_acquire) == entity_id) {
            current->entity_id.store(0, std::memory_order_release); // Mark as deleted
            break;
        }
        current = current->next.load(std::memory_order_acquire);
    }
}

uint32_t LockFreeSpatialHash::find(uint32_t entity_id) const {
    if (entity_id == 0) return 0;
    
    size_t bucket_index = hash(entity_id);
    HashEntry* current = table_[bucket_index].load(std::memory_order_acquire);
    
    while (current) {
        uint32_t current_id = current->entity_id.load(std::memory_order_acquire);
        if (current_id == entity_id) {
            return current->node_index.load(std::memory_order_acquire);
        }
        current = current->next.load(std::memory_order_acquire);
    }
    
    return 0; // Not found
}

void LockFreeSpatialHash::clear() {
    for (auto& bucket : table_) {
        bucket.store(nullptr, std::memory_order_release);
    }
    pool_index_.store(0, std::memory_order_release);
}

LockFreeSpatialHash::HashEntry* LockFreeSpatialHash::allocateEntry() {
    size_t index = pool_index_.fetch_add(1, std::memory_order_relaxed);
    if (index < entry_pool_.size()) {
        return entry_pool_[index].get();
    }
    return nullptr; // Pool exhausted
}

} // namespace agar::spatial