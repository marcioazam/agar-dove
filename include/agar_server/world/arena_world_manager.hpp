#pragma once

#include "../memory/arena_allocator.hpp"
#include "../game_objects/arena_game_objects.hpp"
#include "../spatial/spatial_manager.hpp"
#include <unordered_map>
#include <vector>
#include <random>
#include <mutex>
#include <atomic>

namespace agar::world {

    // Configuration for arena-based world management
    struct ArenaWorldConfig {
        size_t max_players = 1000;
        size_t max_food = 10000;
        size_t max_projectiles = 5000;
        
        // Arena sizes (in bytes)
        size_t player_arena_size = 64 * 1024 * 1024;    // 64MB for players
        size_t food_arena_size = 32 * 1024 * 1024;      // 32MB for food
        size_t projectile_arena_size = 16 * 1024 * 1024; // 16MB for projectiles
        
        // World dimensions
        float world_width = 3000.0f;
        float world_height = 3000.0f;
        
        // Game balance
        float food_spawn_rate = 100.0f;  // Food items per second
        float player_speed_base = 100.0f;
        float mass_speed_factor = 0.8f;
    };

    // High-performance world manager using arena allocators
    class ArenaWorldManager {
    public:
        explicit ArenaWorldManager(const ArenaWorldConfig& config = {});
        ~ArenaWorldManager() = default;

        // Non-copyable but movable
        ArenaWorldManager(const ArenaWorldManager&) = delete;
        ArenaWorldManager& operator=(const ArenaWorldManager&) = delete;
        ArenaWorldManager(ArenaWorldManager&&) = default;
        ArenaWorldManager& operator=(ArenaWorldManager&&) = default;

        // Player management
        game::PlayerPtr addPlayer(uint64_t id, const std::string& name, Vec2 position);
        bool removePlayer(uint64_t id);
        game::ArenaPlayer* getPlayer(uint64_t id) const;
        std::vector<game::ArenaPlayer*> getAllPlayers() const;
        size_t getPlayerCount() const noexcept { return active_players_.load(); }

        // Food management
        game::FoodPtr spawnFood(Vec2 position, float nutrition = 5.0f);
        game::FoodPtr spawnRandomFood();
        bool removeFood(uint64_t id);
        game::ArenaFood* getFood(uint64_t id) const;
        std::vector<game::ArenaFood*> getFoodInRadius(Vec2 center, float radius) const;
        size_t getFoodCount() const noexcept { return active_food_.load(); }

        // Projectile management
        game::ProjectilePtr spawnProjectile(Vec2 position, Vec2 velocity, uint64_t owner_id);
        bool removeProjectile(uint64_t id);
        void updateProjectiles(float delta_time);
        std::vector<game::ArenaProjectile*> getProjectilesInRadius(Vec2 center, float radius) const;
        size_t getProjectileCount() const noexcept { return active_projectiles_.load(); }

        // Game mechanics
        void updatePlayerPosition(uint64_t player_id, Vec2 new_position);
        std::vector<uint64_t> checkPlayerFoodCollisions(uint64_t player_id);
        std::vector<uint64_t> checkPlayerPlayerCollisions(uint64_t player_id);
        std::vector<uint64_t> checkProjectileCollisions(uint64_t projectile_id);

        // World queries
        std::vector<game::ArenaPlayer*> getPlayersInRadius(Vec2 center, float radius) const;
        std::vector<game::ArenaPlayer*> getPlayersInArea(Vec2 min_bounds, Vec2 max_bounds) const;
        bool isPositionValid(Vec2 position) const noexcept;
        Vec2 getRandomValidPosition() const;

        // Performance and statistics
        void tick(float delta_time);
        void defragmentArenas();
        size_t getTotalMemoryUsage() const noexcept;
        float getAverageFragmentation() const noexcept;
        
        struct WorldStats {
            size_t active_players;
            size_t active_food;
            size_t active_projectiles;
            size_t total_memory_bytes;
            float player_arena_fragmentation;
            float food_arena_fragmentation;
            float projectile_arena_fragmentation;
            float tick_time_ms;
        };
        
        WorldStats getStats() const noexcept;

        // Arena management
        void resetAllArenas();
        game::PlayerAllocator& getPlayerAllocator() { return player_allocator_; }
        game::FoodAllocator& getFoodAllocator() { return food_allocator_; }
        game::ProjectileAllocator& getProjectileAllocator() { return projectile_allocator_; }

    private:
        // Configuration
        ArenaWorldConfig config_;
        
        // Arena allocators
        game::PlayerAllocator player_allocator_;
        game::FoodAllocator food_allocator_;
        game::ProjectileAllocator projectile_allocator_;
        
        // Object tracking
        std::unordered_map<uint64_t, game::ArenaPlayer*> players_;
        std::unordered_map<uint64_t, game::ArenaFood*> food_items_;
        std::unordered_map<uint64_t, game::ArenaProjectile*> projectiles_;
        
        // Spatial indexing for fast queries
        std::unique_ptr<spatial::SpatialManager> spatial_manager_;
        
        // Thread safety
        mutable std::shared_mutex world_mutex_;
        
        // Statistics
        std::atomic<size_t> active_players_{0};
        std::atomic<size_t> active_food_{0};
        std::atomic<size_t> active_projectiles_{0};
        std::atomic<uint64_t> next_food_id_{1};
        std::atomic<uint64_t> next_projectile_id_{1};
        
        // Random number generation
        mutable std::mt19937 rng_;
        mutable std::uniform_real_distribution<float> position_dist_x_;
        mutable std::uniform_real_distribution<float> position_dist_y_;
        mutable std::mutex rng_mutex_;
        
        // Performance tracking
        mutable std::chrono::steady_clock::time_point last_tick_time_;
        mutable std::atomic<float> last_tick_duration_ms_{0.0f};

        // Internal helpers
        uint64_t generateFoodId() { return next_food_id_++; }
        uint64_t generateProjectileId() { return next_projectile_id_++; }
        void maintainFoodPopulation();
        void cleanupExpiredProjectiles();
        void updateSpatialIndex();
        Vec2 generateRandomPosition() const;
        bool checkWorldBounds(Vec2 position) const noexcept;
    };

    // Global arena world manager instance
    ArenaWorldManager& getGlobalArenaWorld();

} // namespace agar::world