#include "agar_server/world/arena_world_manager.hpp"
#include <algorithm>
#include <chrono>
#include <shared_mutex>

namespace agar::world {

    ArenaWorldManager::ArenaWorldManager(const ArenaWorldConfig& config)
        : config_(config)
        , player_allocator_(config.player_arena_size)
        , food_allocator_(config.food_arena_size)
        , projectile_allocator_(config.projectile_arena_size)
        , spatial_manager_(std::make_unique<spatial::SpatialManager>(
            Vec2{0, 0}, Vec2{config.world_width, config.world_height}, 64.0f))
        , rng_(std::random_device{}())
        , position_dist_x_(0.0f, config.world_width)
        , position_dist_y_(0.0f, config.world_height)
        , last_tick_time_(std::chrono::steady_clock::now()) {
        
        // Pre-allocate containers for better performance
        players_.reserve(config.max_players);
        food_items_.reserve(config.max_food);
        projectiles_.reserve(config.max_projectiles);
        
        // Spawn initial food population
        maintainFoodPopulation();
    }

    game::PlayerPtr ArenaWorldManager::addPlayer(uint64_t id, const std::string& name, Vec2 position) {
        std::unique_lock<std::shared_mutex> lock(world_mutex_);
        
        if (players_.find(id) != players_.end()) {
            return nullptr;  // Player already exists
        }
        
        if (active_players_.load() >= config_.max_players) {
            return nullptr;  // World full
        }
        
        // Ensure position is within world bounds
        if (!checkWorldBounds(position)) {
            position = generateRandomPosition();
        }
        
        auto player_ptr = game::make_player(player_allocator_, id, name, position);
        if (!player_ptr) {
            return nullptr;  // Allocation failed
        }
        
        // Add to tracking structures
        players_[id] = player_ptr.get();
        spatial_manager_->addEntity(id, position, 10.0f);  // Initial radius
        
        active_players_++;
        
        return player_ptr;
    }

    bool ArenaWorldManager::removePlayer(uint64_t id) {
        std::unique_lock<std::shared_mutex> lock(world_mutex_);
        
        auto it = players_.find(id);
        if (it == players_.end()) {
            return false;
        }
        
        // Remove from spatial index
        spatial_manager_->removeEntity(id);
        
        // Remove from tracking
        players_.erase(it);
        active_players_--;
        
        return true;
    }

    game::ArenaPlayer* ArenaWorldManager::getPlayer(uint64_t id) const {
        std::shared_lock<std::shared_mutex> lock(world_mutex_);
        
        auto it = players_.find(id);
        return (it != players_.end()) ? it->second : nullptr;
    }

    std::vector<game::ArenaPlayer*> ArenaWorldManager::getAllPlayers() const {
        std::shared_lock<std::shared_mutex> lock(world_mutex_);
        
        std::vector<game::ArenaPlayer*> result;
        result.reserve(players_.size());
        
        for (const auto& [id, player] : players_) {
            result.push_back(player);
        }
        
        return result;
    }

    game::FoodPtr ArenaWorldManager::spawnFood(Vec2 position, float nutrition) {
        std::unique_lock<std::shared_mutex> lock(world_mutex_);
        
        if (active_food_.load() >= config_.max_food) {
            return nullptr;  // Too much food already
        }
        
        if (!checkWorldBounds(position)) {
            return nullptr;  // Invalid position
        }
        
        uint64_t food_id = generateFoodId();
        auto food_ptr = game::make_food(food_allocator_, food_id, position, nutrition);
        
        if (!food_ptr) {
            return nullptr;  // Allocation failed
        }
        
        // Add to tracking structures
        food_items_[food_id] = food_ptr.get();
        spatial_manager_->addEntity(food_id + 1000000, position, 2.0f);  // Offset ID to avoid conflicts
        
        active_food_++;
        
        return food_ptr;
    }

    game::FoodPtr ArenaWorldManager::spawnRandomFood() {
        Vec2 position = generateRandomPosition();
        return spawnFood(position);
    }

    bool ArenaWorldManager::removeFood(uint64_t id) {
        std::unique_lock<std::shared_mutex> lock(world_mutex_);
        
        auto it = food_items_.find(id);
        if (it == food_items_.end()) {
            return false;
        }
        
        // Remove from spatial index
        spatial_manager_->removeEntity(id + 1000000);
        
        // Remove from tracking
        food_items_.erase(it);
        active_food_--;
        
        return true;
    }

    game::ArenaFood* ArenaWorldManager::getFood(uint64_t id) const {
        std::shared_lock<std::shared_mutex> lock(world_mutex_);
        
        auto it = food_items_.find(id);
        return (it != food_items_.end()) ? it->second : nullptr;
    }

    std::vector<game::ArenaFood*> ArenaWorldManager::getFoodInRadius(Vec2 center, float radius) const {
        std::shared_lock<std::shared_mutex> lock(world_mutex_);
        
        auto entity_ids = spatial_manager_->queryRadius(center, radius);
        std::vector<game::ArenaFood*> result;
        
        for (uint64_t entity_id : entity_ids) {
            if (entity_id >= 1000000) {  // Food ID range
                uint64_t food_id = entity_id - 1000000;
                auto it = food_items_.find(food_id);
                if (it != food_items_.end()) {
                    result.push_back(it->second);
                }
            }
        }
        
        return result;
    }

    game::ProjectilePtr ArenaWorldManager::spawnProjectile(Vec2 position, Vec2 velocity, uint64_t owner_id) {
        std::unique_lock<std::shared_mutex> lock(world_mutex_);
        
        if (active_projectiles_.load() >= config_.max_projectiles) {
            return nullptr;  // Too many projectiles
        }
        
        uint64_t projectile_id = generateProjectileId();
        auto projectile_ptr = game::make_projectile(projectile_allocator_, projectile_id, position, velocity, owner_id);
        
        if (!projectile_ptr) {
            return nullptr;  // Allocation failed
        }
        
        // Add to tracking structures
        projectiles_[projectile_id] = projectile_ptr.get();
        spatial_manager_->addEntity(projectile_id + 2000000, position, 3.0f);  // Offset ID
        
        active_projectiles_++;
        
        return projectile_ptr;
    }

    bool ArenaWorldManager::removeProjectile(uint64_t id) {
        std::unique_lock<std::shared_mutex> lock(world_mutex_);
        
        auto it = projectiles_.find(id);
        if (it == projectiles_.end()) {
            return false;
        }
        
        // Remove from spatial index
        spatial_manager_->removeEntity(id + 2000000);
        
        // Remove from tracking
        projectiles_.erase(it);
        active_projectiles_--;
        
        return true;
    }

    void ArenaWorldManager::updateProjectiles(float delta_time) {
        std::unique_lock<std::shared_mutex> lock(world_mutex_);
        
        std::vector<uint64_t> expired_projectiles;
        
        for (auto& [id, projectile] : projectiles_) {
            projectile->update(delta_time);
            
            // Update spatial index
            spatial_manager_->updateEntity(id + 2000000, projectile->getPosition());
            
            // Check if expired or out of bounds
            if (projectile->isExpired() || !checkWorldBounds(projectile->getPosition())) {
                expired_projectiles.push_back(id);
            }
        }
        
        // Remove expired projectiles
        for (uint64_t id : expired_projectiles) {
            removeProjectile(id);
        }
    }

    void ArenaWorldManager::updatePlayerPosition(uint64_t player_id, Vec2 new_position) {
        std::unique_lock<std::shared_mutex> lock(world_mutex_);
        
        auto it = players_.find(player_id);
        if (it == players_.end()) {
            return;
        }
        
        // Clamp to world bounds
        new_position.x = std::clamp(new_position.x, 0.0f, config_.world_width);
        new_position.y = std::clamp(new_position.y, 0.0f, config_.world_height);
        
        // Update player position
        it->second->setPosition(new_position);
        
        // Update spatial index
        spatial_manager_->updateEntity(player_id, new_position);
    }

    std::vector<uint64_t> ArenaWorldManager::checkPlayerFoodCollisions(uint64_t player_id) {
        std::shared_lock<std::shared_mutex> lock(world_mutex_);
        
        auto player_it = players_.find(player_id);
        if (player_it == players_.end()) {
            return {};
        }
        
        game::ArenaPlayer* player = player_it->second;
        Vec2 player_pos = player->getPosition();
        float player_radius = player->getRadius();
        
        // Query nearby food items
        auto nearby_entities = spatial_manager_->queryRadius(player_pos, player_radius + 10.0f);
        std::vector<uint64_t> consumed_food;
        
        for (uint64_t entity_id : nearby_entities) {
            if (entity_id >= 1000000 && entity_id < 2000000) {  // Food ID range
                uint64_t food_id = entity_id - 1000000;
                auto food_it = food_items_.find(food_id);
                
                if (food_it != food_items_.end()) {
                    game::ArenaFood* food = food_it->second;
                    
                    if (food->intersects(*player)) {
                        // Player consumes food
                        player->setMass(player->getMass() + food->getNutritionValue());
                        player->addScore(static_cast<uint32_t>(food->getNutritionValue()));
                        consumed_food.push_back(food_id);
                    }
                }
            }
        }
        
        return consumed_food;
    }

    std::vector<uint64_t> ArenaWorldManager::checkPlayerPlayerCollisions(uint64_t player_id) {
        std::shared_lock<std::shared_mutex> lock(world_mutex_);
        
        auto player_it = players_.find(player_id);
        if (player_it == players_.end()) {
            return {};
        }
        
        game::ArenaPlayer* player = player_it->second;
        Vec2 player_pos = player->getPosition();
        float player_radius = player->getRadius();
        
        // Query nearby players
        auto nearby_entities = spatial_manager_->queryRadius(player_pos, player_radius * 2.0f);
        std::vector<uint64_t> consumed_players;
        
        for (uint64_t entity_id : nearby_entities) {
            if (entity_id < 1000000 && entity_id != player_id) {  // Player ID range
                auto other_it = players_.find(entity_id);
                
                if (other_it != players_.end()) {
                    game::ArenaPlayer* other = other_it->second;
                    
                    if (player->intersects(*other) && player->canConsume(*other)) {
                        // Player consumes other player
                        player->setMass(player->getMass() + other->getMass() * 0.8f);  // 80% mass transfer
                        player->addScore(other->getScore() / 2);  // Half the score
                        consumed_players.push_back(entity_id);
                    }
                }
            }
        }
        
        return consumed_players;
    }

    std::vector<game::ArenaPlayer*> ArenaWorldManager::getPlayersInRadius(Vec2 center, float radius) const {
        std::shared_lock<std::shared_mutex> lock(world_mutex_);
        
        auto entity_ids = spatial_manager_->queryRadius(center, radius);
        std::vector<game::ArenaPlayer*> result;
        
        for (uint64_t entity_id : entity_ids) {
            if (entity_id < 1000000) {  // Player ID range
                auto it = players_.find(entity_id);
                if (it != players_.end()) {
                    result.push_back(it->second);
                }
            }
        }
        
        return result;
    }

    bool ArenaWorldManager::isPositionValid(Vec2 position) const noexcept {
        return checkWorldBounds(position);
    }

    Vec2 ArenaWorldManager::getRandomValidPosition() const {
        return generateRandomPosition();
    }

    void ArenaWorldManager::tick(float delta_time) {
        auto start_time = std::chrono::steady_clock::now();
        
        // Update projectiles
        updateProjectiles(delta_time);
        
        // Maintain food population
        maintainFoodPopulation();
        
        // Update spatial index
        updateSpatialIndex();
        
        // Calculate tick duration
        auto end_time = std::chrono::steady_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);
        last_tick_duration_ms_ = duration.count() / 1000.0f;
        last_tick_time_ = end_time;
    }

    void ArenaWorldManager::defragmentArenas() {
        std::unique_lock<std::shared_mutex> lock(world_mutex_);
        
        player_allocator_.defragment();
        food_allocator_.defragment();
        projectile_allocator_.defragment();
    }

    size_t ArenaWorldManager::getTotalMemoryUsage() const noexcept {
        return player_allocator_.bytes_allocated() + 
               food_allocator_.bytes_allocated() + 
               projectile_allocator_.bytes_allocated();
    }

    float ArenaWorldManager::getAverageFragmentation() const noexcept {
        float total = player_allocator_.fragmentation_ratio() + 
                     food_allocator_.fragmentation_ratio() + 
                     projectile_allocator_.fragmentation_ratio();
        return total / 3.0f;
    }

    ArenaWorldManager::WorldStats ArenaWorldManager::getStats() const noexcept {
        return {
            .active_players = active_players_.load(),
            .active_food = active_food_.load(),
            .active_projectiles = active_projectiles_.load(),
            .total_memory_bytes = getTotalMemoryUsage(),
            .player_arena_fragmentation = static_cast<float>(player_allocator_.fragmentation_ratio()),
            .food_arena_fragmentation = static_cast<float>(food_allocator_.fragmentation_ratio()),
            .projectile_arena_fragmentation = static_cast<float>(projectile_allocator_.fragmentation_ratio()),
            .tick_time_ms = last_tick_duration_ms_.load()
        };
    }

    void ArenaWorldManager::resetAllArenas() {
        std::unique_lock<std::shared_mutex> lock(world_mutex_);
        
        // Clear all tracking structures
        players_.clear();
        food_items_.clear();
        projectiles_.clear();
        
        // Reset spatial manager
        spatial_manager_ = std::make_unique<spatial::SpatialManager>(
            Vec2{0, 0}, Vec2{config_.world_width, config_.world_height}, 64.0f);
        
        // Reset arena allocators
        player_allocator_.reset();
        food_allocator_.reset();
        projectile_allocator_.reset();
        
        // Reset counters
        active_players_ = 0;
        active_food_ = 0;
        active_projectiles_ = 0;
        next_food_id_ = 1;
        next_projectile_id_ = 1;
        
        // Respawn initial food
        maintainFoodPopulation();
    }

    // Private helper methods
    void ArenaWorldManager::maintainFoodPopulation() {
        size_t target_food = static_cast<size_t>(config_.max_food * 0.8f);  // Maintain 80% capacity
        
        while (active_food_.load() < target_food) {
            Vec2 position = generateRandomPosition();
            auto food = spawnFood(position);
            if (!food) {
                break;  // Can't spawn more food
            }
        }
    }

    void ArenaWorldManager::cleanupExpiredProjectiles() {
        // This is handled in updateProjectiles()
    }

    void ArenaWorldManager::updateSpatialIndex() {
        // Spatial index is updated in real-time during position updates
        // This method could be used for periodic optimization if needed
    }

    Vec2 ArenaWorldManager::generateRandomPosition() const {
        std::lock_guard<std::mutex> lock(rng_mutex_);
        return Vec2{position_dist_x_(rng_), position_dist_y_(rng_)};
    }

    bool ArenaWorldManager::checkWorldBounds(Vec2 position) const noexcept {
        return position.x >= 0.0f && position.x <= config_.world_width &&
               position.y >= 0.0f && position.y <= config_.world_height;
    }

    // Global instance
    ArenaWorldManager& getGlobalArenaWorld() {
        static ArenaWorldManager instance;
        return instance;
    }

} // namespace agar::world