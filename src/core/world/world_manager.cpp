/**
 * @file world_manager.cpp
 * @brief Implementation of refactored world manager with dependency injection
 */

#include "world_manager.hpp"
#include "../../shared/math.hpp"
#include <iostream>
#include <algorithm>

namespace agar {

WorldManager::WorldManager(std::unique_ptr<IWorldComponentFactory> factory,
                          const WorldConfig& config) 
    : componentFactory_(std::move(factory)), config_(config), initialized_(false) {
    
    if (!componentFactory_) {
        throw std::invalid_argument("Component factory cannot be null");
    }
    
    std::cout << "WorldManager created with dependency injection" << std::endl;
}

WorldManager::WorldManager(const WorldConfig& config) 
    : WorldManager(WorldComponentFactory::create(), config) {
    // Delegate to the main constructor with default factory
}

WorldManager::~WorldManager() {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    // Components will be automatically destroyed
    std::cout << "WorldManager destroyed" << std::endl;
}

Result<void, std::string> WorldManager::initialize() {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    if (initialized_) {
        return Result<void, std::string>::failure("WorldManager already initialized");
    }
    
    // Create components using factory
    auto createResult = createComponents();
    if (!createResult.isSuccess()) {
        return Result<void, std::string>::failure("Failed to create components: " + createResult.getError());
    }
    
    // Initialize spatial manager
    auto spatialResult = spatialManager_->initialize(
        config_.cellSize, 
        worldState_->getWorldMin(), 
        worldState_->getWorldMax()
    );
    
    if (!spatialResult.isSuccess()) {
        return Result<void, std::string>::failure("Failed to initialize spatial manager: " + spatialResult.getError());
    }
    
    // Setup entity update callback
    setupEntityUpdateCallback();
    
    // Initialize pellets
    auto pelletsResult = initializePellets();
    if (!pelletsResult.isSuccess()) {
        return Result<void, std::string>::failure("Failed to initialize pellets: " + pelletsResult.getError());
    }
    
    initialized_ = true;
    
    std::cout << "WorldManager initialized successfully with dependency injection" << std::endl;
    return Result<void, std::string>::success();
}

Result<void, std::string> WorldManager::initializeWithComponents(IWorldComponentFactory::WorldComponents components) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    if (initialized_) {
        return Result<void, std::string>::failure("WorldManager already initialized");
    }
    
    // Validate components
    if (!components.worldState || !components.entityManager || !components.spatialManager) {
        return Result<void, std::string>::failure("All components must be provided");
    }
    
    // Take ownership of components
    worldState_ = std::move(components.worldState);
    entityManager_ = std::move(components.entityManager);
    spatialManager_ = std::move(components.spatialManager);
    
    // Initialize spatial manager
    auto spatialResult = spatialManager_->initialize(
        config_.cellSize, 
        worldState_->getWorldMin(), 
        worldState_->getWorldMax()
    );
    
    if (!spatialResult.isSuccess()) {
        return Result<void, std::string>::failure("Failed to initialize spatial manager: " + spatialResult.getError());
    }
    
    // Setup entity update callback
    setupEntityUpdateCallback();
    
    // Initialize pellets
    auto pelletsResult = initializePellets();
    if (!pelletsResult.isSuccess()) {
        return Result<void, std::string>::failure("Failed to initialize pellets: " + pelletsResult.getError());
    }
    
    initialized_ = true;
    
    std::cout << "WorldManager initialized with custom components" << std::endl;
    return Result<void, std::string>::success();
}

Result<Player*, std::string> WorldManager::addPlayer(uint32_t playerId, const std::string& playerName, 
                                                     const Vec2& startPosition) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    if (!initialized_) {
        return Result<Player*, std::string>::failure("WorldManager not initialized");
    }
    
    // Determine spawn position
    Vec2 spawnPos = startPosition;
    if (startPosition.x < 0 || startPosition.y < 0 || !isValidPosition(startPosition)) {
        float playerRadius = calculateRadiusFromMass(config_.baseMass);
        
        auto posResult = findValidSpawnPosition(playerRadius);
        if (!posResult.isSuccess()) {
            return Result<Player*, std::string>::failure("Failed to find spawn position: " + posResult.getError());
        }
        spawnPos = posResult.getValue();
    }
    
    // Create player through entity manager
    EntityCreationParams params;
    params.id = playerId;
    params.position = spawnPos;
    params.mass = config_.baseMass;
    params.name = playerName;
    
    auto playerResult = entityManager_->createPlayer(params);
    if (!playerResult.isSuccess()) {
        return Result<Player*, std::string>::failure("Failed to create player: " + playerResult.getError());
    }
    
    Player* player = playerResult.getValue();
    
    // Add to spatial manager
    auto spatialResult = spatialManager_->insertEntity(player);
    if (!spatialResult.isSuccess()) {
        // Cleanup: remove from entity manager
        entityManager_->removeEntity(playerId);
        return Result<Player*, std::string>::failure("Failed to add player to spatial index: " + spatialResult.getError());
    }
    
    std::cout << "Player " << playerId << " (" << playerName << ") added at (" 
              << spawnPos.x << ", " << spawnPos.y << ")" << std::endl;
    
    return Result<Player*, std::string>::success(player);
}

Result<void, std::string> WorldManager::removePlayer(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    if (!initialized_) {
        return Result<void, std::string>::failure("WorldManager not initialized");
    }
    
    // Remove from spatial manager first
    auto spatialResult = spatialManager_->removeEntity(playerId);
    if (!spatialResult.isSuccess()) {
        // Continue anyway - entity might not be in spatial index
        std::cerr << "Warning: Failed to remove player from spatial index: " << spatialResult.getError() << std::endl;
    }
    
    // Remove from entity manager
    auto entityResult = entityManager_->removeEntity(playerId);
    if (!entityResult.isSuccess()) {
        return Result<void, std::string>::failure("Failed to remove player: " + entityResult.getError());
    }
    
    std::cout << "Player " << playerId << " removed" << std::endl;
    return Result<void, std::string>::success();
}

Player* WorldManager::getPlayer(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    return entityManager_->getPlayer(playerId);
}

const Player* WorldManager::getPlayer(uint32_t playerId) const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    return entityManager_->getPlayer(playerId);
}

std::vector<Player*> WorldManager::getAllPlayers() {
    std::lock_guard<std::mutex> lock(worldMutex_);
    return entityManager_->getAllPlayers();
}

std::vector<const Player*> WorldManager::getAllPlayers() const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    return entityManager_->getAllPlayers();
}

Result<void, std::string> WorldManager::updatePlayerPosition(uint32_t playerId, const Vec2& newPosition) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    if (!initialized_) {
        return Result<void, std::string>::failure("WorldManager not initialized");
    }
    
    // Clamp position to world bounds
    Vec2 clampedPosition = clampToWorldBounds(newPosition);
    
    // Update through entity manager (this will trigger the spatial update callback)
    return entityManager_->updateEntityPosition(playerId, clampedPosition);
}

std::vector<uint32_t> WorldManager::detectPlayerCollisions(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    if (!initialized_) {
        return {};
    }
    
    // Use spatial manager for collision detection
    CollisionParams params;
    params.entityId = playerId;
    params.targetType = EntityType::PELLET;
    params.additionalRadius = 0.0f;
    params.includeEntityRadius = true;
    
    auto collisionResult = spatialManager_->detectCollisions(params);
    if (!collisionResult.isSuccess()) {
        std::cerr << "Warning: Collision detection failed: " << collisionResult.getError() << std::endl;
        return {};
    }
    
    return collisionResult.getValue();
}

Result<uint32_t, std::string> WorldManager::processPlayerCollisions(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    if (!initialized_) {
        return Result<uint32_t, std::string>::failure("WorldManager not initialized");
    }
    
    // Get player
    Player* player = entityManager_->getPlayer(playerId);
    if (!player) {
        return Result<uint32_t, std::string>::failure("Player not found: " + std::to_string(playerId));
    }
    
    // Detect collisions
    auto collisions = detectPlayerCollisions(playerId);
    
    uint32_t pelletsConsumed = 0;
    
    // Process each collision
    for (uint32_t pelletId : collisions) {
        if (processPelletCollision(player, pelletId)) {
            pelletsConsumed++;
        }
    }
    
    // Update statistics
    updateCollisionStats(pelletsConsumed);
    
    return Result<uint32_t, std::string>::success(pelletsConsumed);
}

std::vector<Entity*> WorldManager::getEntitiesInArea(const Vec2& center, float radius) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    if (!initialized_) {
        return {};
    }
    
    SpatialQueryParams params;
    params.center = center;
    params.radius = radius;
    params.maxResults = 1000;
    
    auto queryResult = spatialManager_->queryArea(params);
    if (!queryResult.isSuccess()) {
        std::cerr << "Warning: Area query failed: " << queryResult.getError() << std::endl;
        return {};
    }
    
    return queryResult.getValue();
}

std::vector<const Entity*> WorldManager::getEntitiesInArea(const Vec2& center, float radius) const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    if (!initialized_) {
        return {};
    }
    
    // Cast away const for spatial manager call (spatial manager doesn't modify entities)
    auto* nonConstThis = const_cast<WorldManager*>(this);
    auto entities = nonConstThis->getEntitiesInArea(center, radius);
    
    std::vector<const Entity*> result;
    result.reserve(entities.size());
    
    for (Entity* entity : entities) {
        result.push_back(entity);
    }
    
    return result;
}

std::vector<Entity*> WorldManager::getVisibleEntities(uint32_t playerId, float aoiRadius) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    if (!initialized_) {
        return {};
    }
    
    auto visibilityResult = spatialManager_->getVisibleEntities(playerId, aoiRadius);
    if (!visibilityResult.isSuccess()) {
        std::cerr << "Warning: Visibility query failed: " << visibilityResult.getError() << std::endl;
        return {};
    }
    
    return visibilityResult.getValue();
}

size_t WorldManager::getEntityCount() const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    return entityManager_->getEntityCount();
}

Result<void, std::string> WorldManager::validateWorldState() const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    if (!initialized_) {
        return Result<void, std::string>::failure("WorldManager not initialized");
    }
    
    // Validate all components
    auto worldResult = worldState_->validateState();
    if (!worldResult.isSuccess()) {
        return Result<void, std::string>::failure("World state validation failed: " + worldResult.getError());
    }
    
    auto entityResult = entityManager_->validateEntities();
    if (!entityResult.isSuccess()) {
        return Result<void, std::string>::failure("Entity validation failed: " + entityResult.getError());
    }
    
    auto spatialResult = spatialManager_->validateSpatialIndex();
    if (!spatialResult.isSuccess()) {
        return Result<void, std::string>::failure("Spatial index validation failed: " + spatialResult.getError());
    }
    
    // Validate component consistency
    auto consistencyResult = validateComponents();
    if (!consistencyResult.isSuccess()) {
        return Result<void, std::string>::failure("Component consistency validation failed: " + consistencyResult.getError());
    }
    
    return Result<void, std::string>::success();
}

const WorldConfig& WorldManager::getConfig() const {
    return config_;
}

Result<void, std::string> WorldManager::updateConfig(const WorldConfig& config) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    // Update local config
    config_ = config;
    
    // Update world state config
    return worldState_->updateConfig(config);
}

WorldManagerStats WorldManager::getStats() const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    updateStats();
    
    std::lock_guard<std::mutex> statsLock(statsMutex_);
    return stats_;
}

Pellet* WorldManager::getPellet(uint32_t pelletId) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    return entityManager_->getPellet(pelletId);
}

const Pellet* WorldManager::getPellet(uint32_t pelletId) const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    return entityManager_->getPellet(pelletId);
}

std::vector<Pellet*> WorldManager::getAllPellets() {
    std::lock_guard<std::mutex> lock(worldMutex_);
    return entityManager_->getAllPellets();
}

std::vector<const Pellet*> WorldManager::getAllPellets() const {
    std::lock_guard<std::mutex> lock(worldMutex_);
    return entityManager_->getAllPellets();
}

Result<void, std::string> WorldManager::respawnPellet(uint32_t pelletId) {
    std::lock_guard<std::mutex> lock(worldMutex_);
    
    if (!initialized_) {
        return Result<void, std::string>::failure("WorldManager not initialized");
    }
    
    // Find new spawn position
    auto posResult = findValidSpawnPosition(config_.pelletRadius);
    if (!posResult.isSuccess()) {
        return Result<void, std::string>::failure("Failed to find respawn position: " + posResult.getError());
    }
    
    Vec2 newPosition = posResult.getValue();
    
    // Respawn through entity manager (this will trigger the spatial update callback)
    return entityManager_->respawnPellet(pelletId, newPosition);
}

Result<void, std::string> WorldManager::consumePellet(uint32_t playerId, uint32_t pelletId) {
    // This method is called from processPelletCollision, so we assume the lock is already held
    
    Player* player = entityManager_->getPlayer(playerId);
    Pellet* pellet = entityManager_->getPellet(pelletId);
    
    if (!player || !pellet) {
        return Result<void, std::string>::failure("Player or pellet not found");
    }
    
    // Store old values for logging
    float oldMass = player->getMass();
    float oldRadius = player->getRadius();
    
    // Increase player mass
    player->addMass(config_.pelletMass);
    
    std::cout << "Player " << playerId << " consumed pellet " << pelletId 
              << " (mass: " << oldMass << " -> " << player->getMass() 
              << ", radius: " << oldRadius << " -> " << player->getRadius() << ")" << std::endl;
    
    // Respawn pellet
    auto respawnResult = respawnPellet(pelletId);
    if (!respawnResult.isSuccess()) {
        std::cerr << "Warning: Failed to respawn pellet " << pelletId << ": " << respawnResult.getError() << std::endl;
    }
    
    return Result<void, std::string>::success();
}

Result<Vec2, std::string> WorldManager::findValidSpawnPosition(float entityRadius, float margin) {
    return spatialManager_->findValidSpawnPosition(entityRadius, margin);
}

bool WorldManager::isValidPosition(const Vec2& position) const {
    return worldState_->isValidPosition(position);
}

Vec2 WorldManager::clampToWorldBounds(const Vec2& position) const {
    return worldState_->clampToWorldBounds(position);
}

Vec2 WorldManager::getWorldMin() const {
    return worldState_->getWorldMin();
}

Vec2 WorldManager::getWorldMax() const {
    return worldState_->getWorldMax();
}

// Private methods

Result<void, std::string> WorldManager::createComponents() {
    if (!componentFactory_) {
        return Result<void, std::string>::failure("Component factory is null");
    }
    
    // Create components using factory
    auto componentsResult = componentFactory_->createWorldComponents(config_);
    if (!componentsResult.isSuccess()) {
        return Result<void, std::string>::failure("Failed to create world components: " + componentsResult.getError());
    }
    
    auto components = componentsResult.getValue();
    
    // Take ownership of components
    worldState_ = std::move(components.worldState);
    entityManager_ = std::move(components.entityManager);
    spatialManager_ = std::move(components.spatialManager);
    
    return Result<void, std::string>::success();
}

Result<void, std::string> WorldManager::initializePellets() {
    // Create position generator
    auto positionGenerator = [this](float margin) -> Vec2 {
        return worldState_->generateRandomPosition(margin);
    };
    
    // Set position generator for spatial manager
    spatialManager_->setPositionGenerator([this](float margin) -> Vec2 {
        return worldState_->generateRandomPosition(margin);
    });
    
    // Initialize pellets through entity manager
    auto result = entityManager_->initializePellets(config_.pelletCount, 
        [this]() -> Vec2 {
            return worldState_->generateRandomPosition(config_.pelletRadius);
        });
    
    if (!result.isSuccess()) {
        return result;
    }
    
    // Add all pellets to spatial manager
    auto pellets = entityManager_->getAllPellets();
    for (Pellet* pellet : pellets) {
        auto spatialResult = spatialManager_->insertEntity(pellet);
        if (!spatialResult.isSuccess()) {
            return Result<void, std::string>::failure("Failed to add pellet to spatial index: " + spatialResult.getError());
        }
    }
    
    std::cout << "Initialized " << pellets.size() << " pellets in spatial index" << std::endl;
    return Result<void, std::string>::success();
}

void WorldManager::setupEntityUpdateCallback() {
    // Set callback for entity manager to notify spatial manager of updates
    entityManager_->setUpdateCallback(
        [this](Entity* entity, const Vec2& oldPosition, const Vec2& newPosition) {
            handleEntityUpdate(entity, oldPosition, newPosition);
        });
}

void WorldManager::updateStats() const {
    std::lock_guard<std::mutex> statsLock(statsMutex_);
    
    // Get stats from all components
    stats_.worldStats = worldState_->getStats();
    stats_.entityStats = entityManager_->getStats();
    stats_.spatialStats = spatialManager_->getStats();
    
    // Update world state with current entity counts
    worldState_->updateStats(stats_.entityStats.activePlayers, stats_.entityStats.activePellets);
}

Result<void, std::string> WorldManager::validateComponents() const {
    // Check that entity counts match between components
    size_t entityManagerCount = entityManager_->getEntityCount();
    size_t spatialManagerCount = spatialManager_->getStats().totalEntities;
    
    if (entityManagerCount != spatialManagerCount) {
        return Result<void, std::string>::failure(
            "Entity count mismatch: EntityManager=" + std::to_string(entityManagerCount) + 
            ", SpatialManager=" + std::to_string(spatialManagerCount));
    }
    
    return Result<void, std::string>::success();
}

void WorldManager::handleEntityUpdate(Entity* entity, const Vec2& oldPosition, const Vec2& newPosition) {
    // Update spatial manager
    auto result = spatialManager_->updateEntity(entity, oldPosition, newPosition);
    if (!result.isSuccess()) {
        std::cerr << "Warning: Failed to update entity in spatial index: " << result.getError() << std::endl;
    }
}

bool WorldManager::processPelletCollision(Player* player, uint32_t pelletId) {
    // Verify collision with precise calculation
    Pellet* pellet = entityManager_->getPellet(pelletId);
    if (!pellet) {
        return false;
    }
    
    Vec2 playerPos = player->getPosition();
    Vec2 pelletPos = pellet->getPosition();
    float playerRadius = player->getRadius();
    float pelletRadius = pellet->getRadius();
    
    // Check circle-circle collision
    if (!circleCollision(playerPos, playerRadius, pelletPos, pelletRadius)) {
        return false; // No collision
    }
    
    // Consume pellet
    auto consumeResult = consumePellet(player->getId(), pelletId);
    return consumeResult.isSuccess();
}

void WorldManager::updateCollisionStats(uint32_t pelletsConsumed) {
    std::lock_guard<std::mutex> lock(statsMutex_);
    stats_.totalCollisionsProcessed++;
    stats_.totalPelletsConsumed += pelletsConsumed;
}

} // namespace agar