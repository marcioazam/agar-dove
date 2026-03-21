#pragma once

#include "agar_server/vec2.hpp"
#include <cstdint>
#include <vector>
#include <unordered_map>
#include <mutex>

namespace agar::spatial {

/**
 * @brief Simple spatial manager for arena-based world management
 *
 * Provides basic spatial indexing using a grid for fast entity queries.
 * This is a simplified interface used by ArenaWorldManager.
 */
class SpatialManager {
public:
    SpatialManager(Vec2 world_min, Vec2 world_max, float cell_size)
        : world_min_(world_min)
        , world_max_(world_max)
        , cell_size_(cell_size)
        , grid_width_(static_cast<size_t>((world_max.x - world_min.x) / cell_size) + 1)
        , grid_height_(static_cast<size_t>((world_max.y - world_min.y) / cell_size) + 1) {

        // Initialize grid
        grid_.resize(grid_width_ * grid_height_);
    }

    ~SpatialManager() = default;

    // Non-copyable
    SpatialManager(const SpatialManager&) = delete;
    SpatialManager& operator=(const SpatialManager&) = delete;

    // Movable
    SpatialManager(SpatialManager&&) = default;
    SpatialManager& operator=(SpatialManager&&) = default;

    /**
     * @brief Add entity to spatial index
     */
    void addEntity(uint64_t entity_id, Vec2 position, float radius) {
        std::lock_guard<std::mutex> lock(mutex_);

        EntityData data{position, radius};
        entities_[entity_id] = data;

        size_t cell_index = getCellIndex(position);
        if (cell_index < grid_.size()) {
            grid_[cell_index].push_back(entity_id);
        }
    }

    /**
     * @brief Remove entity from spatial index
     */
    void removeEntity(uint64_t entity_id) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = entities_.find(entity_id);
        if (it == entities_.end()) {
            return;
        }

        Vec2 position = it->second.position;
        entities_.erase(it);

        size_t cell_index = getCellIndex(position);
        if (cell_index < grid_.size()) {
            auto& cell = grid_[cell_index];
            cell.erase(std::remove(cell.begin(), cell.end(), entity_id), cell.end());
        }
    }

    /**
     * @brief Update entity position in spatial index
     */
    void updateEntity(uint64_t entity_id, Vec2 new_position) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = entities_.find(entity_id);
        if (it == entities_.end()) {
            return;
        }

        Vec2 old_position = it->second.position;
        size_t old_cell = getCellIndex(old_position);
        size_t new_cell = getCellIndex(new_position);

        // Update position
        it->second.position = new_position;

        // Update grid if cell changed
        if (old_cell != new_cell) {
            if (old_cell < grid_.size()) {
                auto& old_cell_entities = grid_[old_cell];
                old_cell_entities.erase(
                    std::remove(old_cell_entities.begin(), old_cell_entities.end(), entity_id),
                    old_cell_entities.end());
            }
            if (new_cell < grid_.size()) {
                grid_[new_cell].push_back(entity_id);
            }
        }
    }

    /**
     * @brief Query entities within radius of center point
     */
    std::vector<uint64_t> queryRadius(Vec2 center, float radius) const {
        std::lock_guard<std::mutex> lock(mutex_);

        std::vector<uint64_t> result;
        float radius_squared = radius * radius;

        // Calculate cell range to check
        int min_cell_x = static_cast<int>((center.x - radius - world_min_.x) / cell_size_);
        int max_cell_x = static_cast<int>((center.x + radius - world_min_.x) / cell_size_);
        int min_cell_y = static_cast<int>((center.y - radius - world_min_.y) / cell_size_);
        int max_cell_y = static_cast<int>((center.y + radius - world_min_.y) / cell_size_);

        // Clamp to grid bounds
        min_cell_x = std::max(0, min_cell_x);
        max_cell_x = std::min(static_cast<int>(grid_width_) - 1, max_cell_x);
        min_cell_y = std::max(0, min_cell_y);
        max_cell_y = std::min(static_cast<int>(grid_height_) - 1, max_cell_y);

        // Check all cells in range
        for (int cy = min_cell_y; cy <= max_cell_y; ++cy) {
            for (int cx = min_cell_x; cx <= max_cell_x; ++cx) {
                size_t cell_index = static_cast<size_t>(cy) * grid_width_ + static_cast<size_t>(cx);

                if (cell_index < grid_.size()) {
                    for (uint64_t entity_id : grid_[cell_index]) {
                        auto it = entities_.find(entity_id);
                        if (it != entities_.end()) {
                            Vec2 pos = it->second.position;
                            float dx = pos.x - center.x;
                            float dy = pos.y - center.y;
                            float dist_squared = dx * dx + dy * dy;

                            if (dist_squared <= radius_squared) {
                                result.push_back(entity_id);
                            }
                        }
                    }
                }
            }
        }

        return result;
    }

    /**
     * @brief Get all entity IDs in spatial index
     */
    std::vector<uint64_t> getAllEntities() const {
        std::lock_guard<std::mutex> lock(mutex_);

        std::vector<uint64_t> result;
        result.reserve(entities_.size());

        for (const auto& [id, data] : entities_) {
            result.push_back(id);
        }

        return result;
    }

    /**
     * @brief Get entity count
     */
    size_t getEntityCount() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return entities_.size();
    }

    /**
     * @brief Clear all entities
     */
    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        entities_.clear();
        for (auto& cell : grid_) {
            cell.clear();
        }
    }

private:
    struct EntityData {
        Vec2 position;
        float radius;
    };

    Vec2 world_min_;
    Vec2 world_max_;
    float cell_size_;
    size_t grid_width_;
    size_t grid_height_;

    std::vector<std::vector<uint64_t>> grid_;
    std::unordered_map<uint64_t, EntityData> entities_;

    mutable std::mutex mutex_;

    size_t getCellIndex(Vec2 position) const {
        int cell_x = static_cast<int>((position.x - world_min_.x) / cell_size_);
        int cell_y = static_cast<int>((position.y - world_min_.y) / cell_size_);

        cell_x = std::clamp(cell_x, 0, static_cast<int>(grid_width_) - 1);
        cell_y = std::clamp(cell_y, 0, static_cast<int>(grid_height_) - 1);

        return static_cast<size_t>(cell_y) * grid_width_ + static_cast<size_t>(cell_x);
    }
};

} // namespace agar::spatial
