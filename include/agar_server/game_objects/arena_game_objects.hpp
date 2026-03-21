#pragma once

#include "../memory/arena_allocator.hpp"
#include "../vec2.hpp"
#include <chrono>
#include <string>

namespace agar::game {

    // Base class for all arena-managed game objects
    class ArenaGameObject {
    public:
        ArenaGameObject(uint64_t id) : id_(id) {}
        virtual ~ArenaGameObject() = default;
        
        uint64_t getId() const noexcept { return id_; }
        virtual size_t getSize() const noexcept { return sizeof(*this); }
        
    protected:
        uint64_t id_;
    };

    // Player entity optimized for arena allocation
    class ArenaPlayer : public ArenaGameObject {
    public:
        ArenaPlayer(uint64_t id, const std::string& name, Vec2 position)
            : ArenaGameObject(id)
            , name_(name)
            , position_(position)
            , radius_(10.0f)
            , mass_(100.0f)
            , score_(0)
            , last_update_(std::chrono::steady_clock::now()) {}

        // Game object interface
        size_t getSize() const noexcept override { 
            return sizeof(*this) + name_.capacity(); 
        }

        // Player-specific methods
        const std::string& getName() const noexcept { return name_; }
        Vec2 getPosition() const noexcept { return position_; }
        void setPosition(Vec2 pos) noexcept { 
            position_ = pos; 
            last_update_ = std::chrono::steady_clock::now();
        }
        
        float getRadius() const noexcept { return radius_; }
        void setRadius(float r) noexcept { radius_ = r; }
        
        float getMass() const noexcept { return mass_; }
        void setMass(float m) noexcept { 
            mass_ = m; 
            radius_ = std::sqrt(m / 3.14159f) * 2.0f;  // Update radius based on mass
        }
        
        uint32_t getScore() const noexcept { return score_; }
        void addScore(uint32_t points) noexcept { score_ += points; }
        
        auto getLastUpdate() const noexcept { return last_update_; }
        
        // Spatial queries
        bool intersects(const ArenaPlayer& other) const noexcept {
            float distance = (position_ - other.position_).length();
            return distance < (radius_ + other.radius_);
        }
        
        bool canConsume(const ArenaPlayer& other) const noexcept {
            return mass_ > other.mass_ * 1.2f;  // Need 20% more mass to consume
        }

    private:
        std::string name_;
        Vec2 position_;
        float radius_;
        float mass_;
        uint32_t score_;
        std::chrono::steady_clock::time_point last_update_;
    };

    // Food pellet optimized for arena allocation
    class ArenaFood : public ArenaGameObject {
    public:
        ArenaFood(uint64_t id, Vec2 position, float nutrition = 5.0f)
            : ArenaGameObject(id)
            , position_(position)
            , nutrition_value_(nutrition)
            , spawn_time_(std::chrono::steady_clock::now()) {}

        // Game object interface
        size_t getSize() const noexcept override { return sizeof(*this); }

        // Food-specific methods
        Vec2 getPosition() const noexcept { return position_; }
        float getNutritionValue() const noexcept { return nutrition_value_; }
        auto getSpawnTime() const noexcept { return spawn_time_; }
        
        bool intersects(const ArenaPlayer& player) const noexcept {
            float distance = (position_ - player.getPosition()).length();
            return distance < (2.0f + player.getRadius());  // Food has radius of 2
        }

    private:
        Vec2 position_;
        float nutrition_value_;
        std::chrono::steady_clock::time_point spawn_time_;
    };

    // Projectile for future game mechanics
    class ArenaProjectile : public ArenaGameObject {
    public:
        ArenaProjectile(uint64_t id, Vec2 position, Vec2 velocity, uint64_t owner_id)
            : ArenaGameObject(id)
            , position_(position)
            , velocity_(velocity)
            , owner_id_(owner_id)
            , damage_(25.0f)
            , lifetime_(std::chrono::seconds(5))
            , creation_time_(std::chrono::steady_clock::now()) {}

        // Game object interface
        size_t getSize() const noexcept override { return sizeof(*this); }

        // Projectile-specific methods
        Vec2 getPosition() const noexcept { return position_; }
        Vec2 getVelocity() const noexcept { return velocity_; }
        uint64_t getOwnerId() const noexcept { return owner_id_; }
        float getDamage() const noexcept { return damage_; }
        
        void update(float delta_time) noexcept {
            position_ += velocity_ * delta_time;
        }
        
        bool isExpired() const noexcept {
            auto now = std::chrono::steady_clock::now();
            return (now - creation_time_) > lifetime_;
        }
        
        bool intersects(const ArenaPlayer& player) const noexcept {
            if (player.getId() == owner_id_) return false;  // Can't hit owner
            
            float distance = (position_ - player.getPosition()).length();
            return distance < (3.0f + player.getRadius());  // Projectile has radius of 3
        }

    private:
        Vec2 position_;
        Vec2 velocity_;
        uint64_t owner_id_;
        float damage_;
        std::chrono::milliseconds lifetime_;
        std::chrono::steady_clock::time_point creation_time_;
    };

    // Type aliases for arena allocators
    using PlayerAllocator = memory::ArenaAllocator<ArenaPlayer>;
    using FoodAllocator = memory::ArenaAllocator<ArenaFood>;
    using ProjectileAllocator = memory::ArenaAllocator<ArenaProjectile>;

    // Type aliases for arena pointers
    using PlayerPtr = memory::ArenaPtr<ArenaPlayer>;
    using FoodPtr = memory::ArenaPtr<ArenaFood>;
    using ProjectilePtr = memory::ArenaPtr<ArenaProjectile>;

    // Factory functions for creating arena-managed game objects
    inline PlayerPtr make_player(PlayerAllocator& allocator, uint64_t id, 
                                const std::string& name, Vec2 position) {
        return memory::make_arena_object<ArenaPlayer>(allocator, id, name, position);
    }

    inline FoodPtr make_food(FoodAllocator& allocator, uint64_t id, 
                            Vec2 position, float nutrition = 5.0f) {
        return memory::make_arena_object<ArenaFood>(allocator, id, position, nutrition);
    }

    inline ProjectilePtr make_projectile(ProjectileAllocator& allocator, uint64_t id,
                                        Vec2 position, Vec2 velocity, uint64_t owner_id) {
        return memory::make_arena_object<ArenaProjectile>(allocator, id, position, velocity, owner_id);
    }

} // namespace agar::game