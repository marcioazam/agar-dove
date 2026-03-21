/**
 * @file entity.hpp
 * @brief Concrete entity hierarchy: Entity (abstract), Player, Pellet.
 *
 * Provides the server-side game object model used by WorldManager,
 * EntityManager, and SpatialManager. Each entity has an ID, position,
 * radius, and type.
 *
 * Class hierarchy:
 *   Entity (abstract)
 *     ├── Player — client-controlled, has mass/velocity/input tracking
 *     └── Pellet — stationary consumable with fixed radius/mass
 *
 * Types used here (Vec2, EntityType, collision utils) come from
 * shared/types.hpp via the include chain.
 *
 * @note This is the SERVER entity model. The client has its own lightweight
 *       Entity struct in client/game-state.hpp for rendering/interpolation.
 *       The interface-layer IEntity in interfaces.hpp uses generational
 *       EntityId — this class uses plain uint32_t for simplicity.
 *
 * @see shared/types.hpp       — Vec2, EntityType, circleCollision, etc.
 * @see agar_server/math_utils.hpp — calculateRadiusFromMass, calculateSpeedFromMass
 * @see agar_server/interfaces.hpp — IEntity (abstract interface layer)
 */

#pragma once

#include "agar_server/math_utils.hpp"  // calculateRadiusFromMass, applyMovementWithBounds, etc.
#include "agar_server/data_types.hpp"  // EntityType (→ shared/types.hpp → Vec2, etc.)
#include "agar_server/result.hpp"      // Result<void> for Entity::update()
#include <cstdint>
#include <memory>

namespace agar {

// EntityType is defined in data_types.hpp

/**
 * @brief Abstract base class for all game entities
 * 
 * Provides the common interface that all entities must implement,
 * including position, radius, and type information.
 */
class Entity {
public:
    virtual ~Entity() = default;
    
    /**
     * @brief Get the unique identifier for this entity
     * @return Entity ID (unique across all entities)
     */
    virtual uint32_t getId() const = 0;
    
    /**
     * @brief Get the current position of this entity
     * @return Position vector in world coordinates
     */
    virtual Vec2 getPosition() const = 0;
    
    /**
     * @brief Set the position of this entity
     * @param pos New position in world coordinates
     * @note Added to align with IEntity interface contract (ADR-005).
     */
    virtual void setPosition(const Vec2& pos) = 0;
    
    /**
     * @brief Get the radius of this entity for collision detection
     * @return Radius in world units
     */
    virtual float getRadius() const = 0;
    
    /**
     * @brief Get the type of this entity
     * @return EntityType enumeration value
     */
    virtual EntityType getType() const = 0;
    
    /**
     * @brief Check if this entity is in a valid state
     * @return true if entity is valid and active
     * @note Default returns true; subclasses may override.
     */
    virtual bool isValid() const { return true; }
    
    /**
     * @brief Update entity state for one game tick
     * @param delta_time Time elapsed since last update in seconds
     * @return Result indicating success or error details
     * @note Default is no-op; subclasses override for movement/physics.
     */
    virtual Result<void> update(float /*delta_time*/) { return Result<void>(); }
};

/**
 * @brief Player entity representing a client-controlled circular character
 * 
 * Players can move, consume pellets to grow, and have dynamic properties
 * based on their current mass (radius and speed calculations).
 */
class Player : public Entity {
private:
    uint32_t id_;
    Vec2 position_;
    float mass_;
    float radius_;
    Vec2 velocity_;
    uint32_t lastInputSeq_;
    
    /**
     * @brief Calculate radius from mass using area-based scaling
     * @param mass Current mass value
     * @return Calculated radius
     */
    float calculateRadius(float mass) const {
        return calculateRadiusFromMass(mass);
    }
    
public:
    /**
     * @brief Construct a new Player entity
     * @param id Unique player identifier
     * @param startPos Initial spawn position
     * @param initialMass Starting mass (default: 10.0f)
     */
    Player(uint32_t id, Vec2 startPos, float initialMass = 10.0f) 
        : id_(id), position_(startPos), mass_(initialMass), 
          radius_(calculateRadius(mass_)), velocity_(0.0f, 0.0f), lastInputSeq_(0) {
        
        // Validate initial parameters
        if (mass_ <= 0.0f) {
            mass_ = 10.0f;
            radius_ = calculateRadius(mass_);
        }
        
        if (!position_.isValid()) {
            position_ = Vec2(0.0f, 0.0f);
        }
    }
    
    // Entity interface implementation
    uint32_t getId() const override { return id_; }
    Vec2 getPosition() const override { return position_; }
    float getRadius() const override { return radius_; }
    EntityType getType() const override { return EntityType::PLAYER; }
    
    // Player-specific methods
    
    /**
     * @brief Set the player's position with validation
     * @param pos New position
     */
    void setPosition(const Vec2& pos) override { 
        if (pos.isValid()) {
            position_ = pos; 
        }
    }
    
    /**
     * @brief Add mass to the player and recalculate derived properties
     * @param deltaMass Amount of mass to add (must be positive)
     */
    void addMass(float deltaMass) { 
        if (deltaMass > 0.0f) {
            mass_ += deltaMass; 
            radius_ = calculateRadius(mass_);
        }
    }
    
    /**
     * @brief Get the player's current mass
     * @return Current mass value
     */
    float getMass() const { return mass_; }
    
    /**
     * @brief Calculate maximum movement speed based on current mass
     * @param baseSpeed Base speed for minimum mass (default: 200.0f)
     * @return Maximum speed for current mass
     */
    float getMaxSpeed(float baseSpeed = 200.0f) const { 
        return calculateSpeedFromMass(mass_, baseSpeed);
    }
    
    /**
     * @brief Get the current velocity vector
     * @return Current velocity
     */
    Vec2 getVelocity() const { return velocity_; }
    
    /**
     * @brief Set the velocity with speed limiting
     * @param vel Desired velocity
     * @param baseSpeed Base speed for calculations (default: 200.0f)
     */
    void setVelocity(Vec2 vel, float baseSpeed = 200.0f) {
        if (!vel.isValid()) {
            velocity_ = Vec2(0.0f, 0.0f);
            return;
        }
        
        float maxSpeed = getMaxSpeed(baseSpeed);
        if (vel.length() > maxSpeed) {
            velocity_ = vel.normalized() * maxSpeed;
        } else {
            velocity_ = vel;
        }
    }
    
    /**
     * @brief Get the last processed input sequence number
     * @return Last input sequence number
     */
    uint32_t getLastInputSeq() const { return lastInputSeq_; }
    
    /**
     * @brief Set the last processed input sequence number
     * @param seq Sequence number
     */
    void setLastInputSeq(uint32_t seq) { lastInputSeq_ = seq; }
    
    /**
     * @brief Update player position based on current velocity
     * @param deltaTime Time step in seconds
     * @param worldMin Minimum world bounds
     * @param worldMax Maximum world bounds
     */
    void updatePosition(float deltaTime, const Vec2& worldMin, const Vec2& worldMax) {
        Vec2 newPos = applyMovementWithBounds(position_, velocity_, deltaTime, 
                                             radius_, worldMin, worldMax);
        setPosition(newPos);
    }
    
    /**
     * @brief Check if this player can consume another entity
     * @param other The other entity to check
     * @return true if consumption is possible
     */
    bool canConsume(const Entity& other) const {
        // Players can only consume pellets in this implementation
        return other.getType() == EntityType::PELLET;
    }
};

/**
 * @brief Pellet entity representing consumable objects in the world
 * 
 * Pellets have fixed properties and provide mass when consumed by players.
 * They are stationary and respawn when consumed.
 */
class Pellet : public Entity {
private:
    uint32_t id_;
    Vec2 position_;
    
    // Fixed pellet properties as per design specification
    static constexpr float PELLET_RADIUS = 3.0f;
    static constexpr float PELLET_MASS = 1.0f;
    
public:
    /**
     * @brief Construct a new Pellet entity
     * @param id Unique pellet identifier
     * @param pos Position in world coordinates
     */
    Pellet(uint32_t id, Vec2 pos) : id_(id), position_(pos) {
        // Validate position
        if (!position_.isValid()) {
            position_ = Vec2(0.0f, 0.0f);
        }
    }
    
    // Entity interface implementation
    uint32_t getId() const override { return id_; }
    Vec2 getPosition() const override { return position_; }
    float getRadius() const override { return PELLET_RADIUS; }
    EntityType getType() const override { return EntityType::PELLET; }
    
    // Pellet-specific methods
    
    /**
     * @brief Get the mass value provided when this pellet is consumed
     * @return Mass value (always PELLET_MASS)
     */
    float getMass() const { return PELLET_MASS; }
    
    /**
     * @brief Set the pellet's position (used for respawning)
     * @param pos New position
     */
    void setPosition(const Vec2& pos) override { 
        if (pos.isValid()) {
            position_ = pos; 
        }
    }
    
    /**
     * @brief Get the fixed radius value for all pellets
     * @return Pellet radius constant
     */
    static constexpr float getFixedRadius() { return PELLET_RADIUS; }
    
    /**
     * @brief Get the fixed mass value for all pellets
     * @return Pellet mass constant
     */
    static constexpr float getFixedMass() { return PELLET_MASS; }
};

// Utility functions for entity management

/**
 * @brief Check if two entities are colliding
 * @param entity1 First entity
 * @param entity2 Second entity
 * @return true if entities are colliding
 */
inline bool entitiesColliding(const Entity& entity1, const Entity& entity2) {
    return circleCollision(entity1.getPosition(), entity1.getRadius(),
                          entity2.getPosition(), entity2.getRadius());
}

/**
 * @brief Calculate distance between two entities
 * @param entity1 First entity
 * @param entity2 Second entity
 * @return Distance between entity centers
 */
inline float distanceBetweenEntities(const Entity& entity1, const Entity& entity2) {
    return entity1.getPosition().distanceTo(entity2.getPosition());
}

/**
 * @brief Check if an entity is within world bounds
 * @param entity Entity to check
 * @param worldMin Minimum world coordinates
 * @param worldMax Maximum world coordinates
 * @return true if entity is completely within bounds
 */
inline bool entityInBounds(const Entity& entity, const Vec2& worldMin, const Vec2& worldMax) {
    return circleInBounds(entity.getPosition(), entity.getRadius(), worldMin, worldMax);
}

/**
 * @brief Create a unique entity ID
 * @return New unique ID
 * @note This is a simple implementation; production code should use proper ID management
 */
inline uint32_t generateEntityId() {
    static uint32_t nextId = 1;
    return nextId++;
}

} // namespace agar