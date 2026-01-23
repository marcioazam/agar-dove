/**
 * @file entity_manager.hpp
 * @brief Entity lifecycle management component
 * 
 * Handles creation, storage, retrieval, and destruction of game entities
 * including players and pellets.
 */

#pragma once

#include "agar_server/result.hpp"
#include "core/entities/entity.hpp"
#include "agar_server/vec2.hpp"
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <atomic>
#include <functional>

namespace agar {

/**
 * @brief Entity lifecycle statistics
 */
struct EntityLifecycleStats {
    size_t playersCreated = 0;
    size_t playersDestroyed = 0;
    size_t pelletsCreated = 0;
    size_t pelletsDestroyed = 0;
    size_t pelletsRespawned = 0;
    size_t activeEntities = 0;
    
    void reset() {
        playersCreated = 0;
        playersDestroyed = 0;
        pelletsCreated = 0;
        pelletsDestroyed = 0;
        pelletsRespawned = 0;
        activeEntities = 0;
    }
};

/**
 * @brief Entity creation parameters
 */
struct EntityCreationParams {
    uint32_t id;
    Vec2 position;
    float mass = 10.0f;
    std::string name;
    
    // Validation
    bool isValid() const {
        return id != 0 && position.isValid() && mass > 0.0f;
    }
};

/**
 * @brief Entity update callback function type
 */
using EntityUpdateCallback = std::function<void(Entity* entity, const Vec2& oldPosition, const Vec2& newPosition)>;

/**
 * @brief Interface for entity lifecycle management
 */
class IEntityManager {
public:
    virtual ~IEntityManager() = default;
    
    /**
     * @brief Create a new player entity
     * @param params Creation parameters
     * @return Result containing player pointer or error
     */
    virtual Result<Player*, std::string> createPlayer(const EntityCreationParams& params) = 0;
    
    /**
     * @brief Create a new pellet entity
     * @param params Creation parameters
     * @return Result containing pellet pointer or error
     */
    virtual Result<Pellet*, std::string> createPellet(const EntityCreationParams& params) = 0;
    
    /**
     * @brief Remove an entity by ID
     * @param entityId Entity ID to remove
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> removeEntity(uint32_t entityId) = 0;
    
    /**
     * @brief Get entity by ID
     * @param entityId Entity ID
     * @return Pointer to entity or nullptr if not found
     */
    virtual Entity* getEntity(uint32_t entityId) = 0;
    virtual const Entity* getEntity(uint32_t entityId) const = 0;
    
    /**
     * @brief Get player by ID
     * @param playerId Player ID
     * @return Pointer to player or nullptr if not found
     */
    virtual Player* getPlayer(uint32_t playerId) = 0;
    virtual const Player* getPlayer(uint32_t playerId) const = 0;
    
    /**
     * @brief Get pellet by ID
     * @param pelletId Pellet ID
     * @return Pointer to pellet or nullptr if not found
     */
    virtual Pellet* getPellet(uint32_t pelletId) = 0;
    virtual const Pellet* getPellet(uint32_t pelletId) const = 0;
    
    /**
     * @brief Get all players
     * @return Vector of player pointers
     */
    virtual std::vector<Player*> getAllPlayers() = 0;
    virtual std::vector<const Player*> getAllPlayers() const = 0;
    
    /**
     * @brief Get all pellets
     * @return Vector of pellet pointers
     */
    virtual std::vector<Pellet*> getAllPellets() = 0;
    virtual std::vector<const Pellet*> getAllPellets() const = 0;
    
    /**
     * @brief Get all entities
     * @return Vector of entity pointers
     */
    virtual std::vector<Entity*> getAllEntities() = 0;
    virtual std::vector<const Entity*> getAllEntities() const = 0;
    
    /**
     * @brief Update entity position
     * @param entityId Entity ID
     * @param newPosition New position
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> updateEntityPosition(uint32_t entityId, const Vec2& newPosition) = 0;
    
    /**
     * @brief Respawn pellet at new location
     * @param pelletId Pellet ID
     * @param newPosition New position
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> respawnPellet(uint32_t pelletId, const Vec2& newPosition) = 0;
    
    /**
     * @brief Get entity count
     * @return Total number of entities
     */
    virtual size_t getEntityCount() const = 0;
    
    /**
     * @brief Get lifecycle statistics
     * @return Entity lifecycle statistics
     */
    virtual EntityLifecycleStats getStats() const = 0;
    
    /**
     * @brief Set entity update callback
     * @param callback Callback function for entity updates
     */
    virtual void setUpdateCallback(EntityUpdateCallback callback) = 0;
    
    /**
     * @brief Validate all entities
     * @return Result indicating validation success or error
     */
    virtual Result<void, std::string> validateEntities() const = 0;
};

/**
 * @brief Entity manager implementation
 * 
 * Manages the lifecycle of all game entities including creation, storage,
 * retrieval, updates, and destruction with proper thread safety.
 */
class EntityManager : public IEntityManager {
public:
    /**
     * @brief Create entity manager
     */
    EntityManager();
    
    ~EntityManager() override;
    
    // IEntityManager implementation
    Result<Player*, std::string> createPlayer(const EntityCreationParams& params) override;
    Result<Pellet*, std::string> createPellet(const EntityCreationParams& params) override;
    Result<void, std::string> removeEntity(uint32_t entityId) override;
    
    Entity* getEntity(uint32_t entityId) override;
    const Entity* getEntity(uint32_t entityId) const override;
    
    Player* getPlayer(uint32_t playerId) override;
    const Player* getPlayer(uint32_t playerId) const override;
    
    Pellet* getPellet(uint32_t pelletId) override;
    const Pellet* getPellet(uint32_t pelletId) const override;
    
    std::vector<Player*> getAllPlayers() override;
    std::vector<const Player*> getAllPlayers() const override;
    
    std::vector<Pellet*> getAllPellets() override;
    std::vector<const Pellet*> getAllPellets() const override;
    
    std::vector<Entity*> getAllEntities() override;
    std::vector<const Entity*> getAllEntities() const override;
    
    Result<void, std::string> updateEntityPosition(uint32_t entityId, const Vec2& newPosition) override;
    Result<void, std::string> respawnPellet(uint32_t pelletId, const Vec2& newPosition) override;
    
    size_t getEntityCount() const override;
    EntityLifecycleStats getStats() const override;
    void setUpdateCallback(EntityUpdateCallback callback) override;
    Result<void, std::string> validateEntities() const override;
    
    /**
     * @brief Initialize pellets for the world
     * @param count Number of pellets to create
     * @param positionGenerator Function to generate valid positions
     * @return Result indicating success or error
     */
    Result<void, std::string> initializePellets(uint32_t count, 
                                               std::function<Vec2()> positionGenerator);
    
    /**
     * @brief Clear all entities
     */
    void clearAllEntities();
    
    /**
     * @brief Get next available entity ID
     * @return Next entity ID
     */
    uint32_t getNextEntityId();

private:
    // Entity storage
    std::unordered_map<uint32_t, std::unique_ptr<Player>> players_;
    std::unordered_map<uint32_t, std::unique_ptr<Pellet>> pellets_;
    
    // Thread safety
    mutable std::mutex entitiesMutex_;
    
    // Statistics
    mutable EntityLifecycleStats stats_;
    mutable std::mutex statsMutex_;
    
    // ID generation
    std::atomic<uint32_t> nextEntityId_;
    
    // Update callback
    EntityUpdateCallback updateCallback_;
    std::mutex callbackMutex_;
    
    // Private methods
    
    /**
     * @brief Validate entity creation parameters
     * @param params Parameters to validate
     * @return Result indicating validation success or error
     */
    Result<void, std::string> validateCreationParams(const EntityCreationParams& params) const;
    
    /**
     * @brief Check if entity ID is already in use
     * @param entityId ID to check
     * @return true if ID is in use
     */
    bool isEntityIdInUse(uint32_t entityId) const;
    
    /**
     * @brief Update statistics after entity creation
     * @param entityType Type of entity created
     */
    void updateStatsOnCreation(EntityType entityType);
    
    /**
     * @brief Update statistics after entity destruction
     * @param entityType Type of entity destroyed
     */
    void updateStatsOnDestruction(EntityType entityType);
    
    /**
     * @brief Notify update callback if set
     * @param entity Entity that was updated
     * @param oldPosition Previous position
     * @param newPosition New position
     */
    void notifyUpdateCallback(Entity* entity, const Vec2& oldPosition, const Vec2& newPosition);
};

} // namespace agar