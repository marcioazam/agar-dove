/**
 * @file game_tick.cpp
 * @brief Implementation of game tick orchestrator
 */

#include "game_tick.hpp"
#include <iostream>

namespace agar {

GameTickOrchestrator::GameTickOrchestrator(boost::asio::io_context& ioContext,
                                          World& world,
                                          AOIManager& aoiManager,
                                          const Config& config)
    : world_(world)
    , aoiManager_(aoiManager)
    , config_(config)
{
    if (!validateConfig()) {
        throw std::invalid_argument("Invalid GameTickOrchestrator configuration");
    }
    
    // Create components
    tickScheduler_ = std::make_unique<TickScheduler>(ioContext, config_.scheduler);
    eventProcessor_ = std::make_unique<EventProcessor>(config_.eventProcessor);
    gameStateUpdater_ = std::make_unique<GameStateUpdater>(world_, config_.gameStateUpdater);
    
    // Set tick callback
    tickScheduler_->setTickCallback([this]() {
        executeTick();
    });
}

GameTickOrchestrator::~GameTickOrchestrator() {
    if (running_) {
        auto result = stop();
        if (!result.isSuccess()) {
            std::cerr << "Error stopping GameTickOrchestrator: " << result.getError() << std::endl;
        }
    }
}

Result<void, std::string> GameTickOrchestrator::start() {
    if (running_) {
        return Result<void, std::string>::failure("GameTickOrchestrator already running");
    }
    
    // Start tick scheduler
    auto result = tickScheduler_->start();
    if (!result.isSuccess()) {
        return Result<void, std::string>::failure("Failed to start tick scheduler: " + result.getError());
    }
    
    running_ = true;
    
    // Reset statistics
    {
        std::lock_guard<std::mutex> lock(statsMutex_);
        currentStats_.reset();
    }
    
    return Result<void, std::string>::success();
}

Result<void, std::string> GameTickOrchestrator::stop() {
    if (!running_) {
        return Result<void, std::string>::success(); // Already stopped
    }
    
    running_ = false;
    
    // Stop tick scheduler
    auto result = tickScheduler_->stop();
    if (!result.isSuccess()) {
        return Result<void, std::string>::failure("Failed to stop tick scheduler: " + result.getError());
    }
    
    return Result<void, std::string>::success();
}

bool GameTickOrchestrator::isRunning() const {
    return running_ && tickScheduler_->isRunning();
}

void GameTickOrchestrator::setPaused(bool paused) {
    if (tickScheduler_) {
        tickScheduler_->setPaused(paused);
    }
}

bool GameTickOrchestrator::isPaused() const {
    return tickScheduler_ ? tickScheduler_->isPaused() : false;
}

Result<void, std::string> GameTickOrchestrator::queuePlayerInput(uint32_t playerId, 
                                                                uint32_t sequence, 
                                                                const Vec2& direction) {
    if (!eventProcessor_) {
        return Result<void, std::string>::failure("Event processor not initialized");
    }
    
    return eventProcessor_->queuePlayerInput(playerId, sequence, direction);
}

Result<void, std::string> GameTickOrchestrator::clearPlayerInputs(uint32_t playerId) {
    if (!eventProcessor_) {
        return Result<void, std::string>::failure("Event processor not initialized");
    }
    
    return eventProcessor_->clearPlayerInputs(playerId);
}

Result<void, std::string> GameTickOrchestrator::setTickRate(uint32_t tickRate) {
    if (!tickScheduler_) {
        return Result<void, std::string>::failure("Tick scheduler not initialized");
    }
    
    return tickScheduler_->setTickRate(tickRate);
}

CombinedTickStats GameTickOrchestrator::getCombinedStats() const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    return currentStats_;
}

size_t GameTickOrchestrator::getInputQueueSize() const {
    return eventProcessor_ ? eventProcessor_->getQueueSize() : 0;
}

float GameTickOrchestrator::getActualTickRate() const {
    if (!tickScheduler_) {
        return 0.0f;
    }
    
    auto stats = tickScheduler_->getTimingStats();
    return stats.actualTickRate;
}

void GameTickOrchestrator::executeTick() {
    if (!running_) {
        return;
    }
    
    try {
        // Calculate delta time
        float deltaTime = calculateDeltaTime();
        
        // Process inputs
        size_t inputsProcessed = processInputs();
        
        // Update game state
        GameStateStats gameStateStats = updateGameState(deltaTime);
        
        // Generate network messages
        size_t messagesGenerated = generateNetworkMessages();
        
        // Update combined statistics
        {
            std::lock_guard<std::mutex> lock(statsMutex_);
            currentStats_.timing = tickScheduler_->getTimingStats();
            currentStats_.gameState = gameStateStats;
            currentStats_.eventProcessing = eventProcessor_->getProcessingStats();
            currentStats_.messagesGenerated = messagesGenerated;
        }
        
        // Call tick callback if set
        if (tickCallback_) {
            tickCallback_(getCombinedStats());
        }
        
    } catch (const std::exception& e) {
        std::cerr << "[GameTickOrchestrator] Exception in tick execution: " << e.what() << std::endl;
    }
}

size_t GameTickOrchestrator::processInputs() {
    if (!eventProcessor_ || !gameStateUpdater_) {
        return 0;
    }
    
    // Get maximum inputs to process per tick
    size_t maxInputs = config_.eventProcessor.maxInputsPerTick;
    
    // Process queued inputs
    auto inputsResult = eventProcessor_->processQueuedInputs(maxInputs);
    if (!inputsResult.isSuccess()) {
        std::cerr << "[GameTickOrchestrator] Failed to process inputs: " 
                  << inputsResult.getError() << std::endl;
        return 0;
    }
    
    auto inputs = inputsResult.getValue();
    
    // Apply inputs to game state
    size_t applied = 0;
    float deltaTime = calculateDeltaTime();
    
    for (const auto& input : inputs) {
        // Calculate velocity from direction and player's max speed
        const Player* player = world_.getPlayer(input.playerId);
        if (player) {
            float maxSpeed = player->getMaxSpeed();
            Vec2 velocity = input.direction * maxSpeed;
            
            auto result = gameStateUpdater_->applyPlayerMovement(input.playerId, velocity, deltaTime);
            if (result.isSuccess()) {
                applied++;
            }
        }
    }
    
    return applied;
}

GameStateStats GameTickOrchestrator::updateGameState(float deltaTime) {
    if (!gameStateUpdater_) {
        return GameStateStats{};
    }
    
    auto result = gameStateUpdater_->updateGameState(deltaTime);
    if (!result.isSuccess()) {
        std::cerr << "[GameTickOrchestrator] Failed to update game state: " 
                  << result.getError() << std::endl;
        return GameStateStats{};
    }
    
    return result.getValue();
}

size_t GameTickOrchestrator::generateNetworkMessages() {
    if (!messageSender_) {
        return 0; // No message sender configured
    }
    
    // Calculate AOI deltas for all players
    auto allDeltas = aoiManager_.updateAllPlayersAOI();
    size_t messagesGenerated = 0;
    
    // Generate and send messages
    for (const auto& pair : allDeltas) {
        uint32_t playerId = pair.first;
        const AOIDelta& delta = pair.second;
        
        if (delta.hasChanges()) {
            auto message = createSnapshotMessage(playerId, delta);
            if (!message.empty()) {
                sendMessageToPlayer(playerId, message);
                messagesGenerated++;
            }
        }
    }
    
    return messagesGenerated;
}

std::vector<uint8_t> GameTickOrchestrator::createSnapshotMessage(uint32_t playerId, 
                                                                const AOIDelta& delta) {
    // Get player state
    const Player* player = world_.getPlayer(playerId);
    if (!player) {
        return {};
    }
    
    // Create player entity data
    EntityData playerState = {};
    playerState.id = playerId;
    playerState.type = EntityType::PLAYER;
    playerState.x = player->getPosition().x;
    playerState.y = player->getPosition().y;
    playerState.radius = player->getRadius();
    
    // Convert AOI entities to EntityData
    std::vector<EntityData> addedEntities;
    std::vector<EntityData> updatedEntities;
    
    for (Entity* entity : delta.addedEntities) {
        EntityData data = {};
        data.id = entity->getId();
        data.type = entity->getType();
        data.x = entity->getPosition().x;
        data.y = entity->getPosition().y;
        data.radius = entity->getRadius();
        addedEntities.push_back(data);
    }
    
    for (Entity* entity : delta.updatedEntities) {
        EntityData data = {};
        data.id = entity->getId();
        data.type = entity->getType();
        data.x = entity->getPosition().x;
        data.y = entity->getPosition().y;
        data.radius = entity->getRadius();
        updatedEntities.push_back(data);
    }
    
    // Create snapshot delta message
    auto tickStats = tickScheduler_->getTimingStats();
    auto snapshotDelta = createSnapshotDelta(
        static_cast<uint32_t>(tickStats.tickNumber),
        playerState,
        static_cast<uint16_t>(addedEntities.size()),
        static_cast<uint16_t>(delta.removedEntityIds.size()),
        static_cast<uint16_t>(updatedEntities.size())
    );
    
    // Create message implementation
    SnapshotDeltaMessage message(snapshotDelta, addedEntities, delta.removedEntityIds, updatedEntities);
    
    // Serialize message
    std::vector<uint8_t> buffer(message.getSize());
    auto result = message.serialize(buffer.data(), buffer.size());
    
    if (!result.isSuccess()) {
        std::cerr << "[GameTickOrchestrator] Failed to serialize snapshot message: " 
                  << result.getError() << std::endl;
        return {};
    }
    
    return buffer;
}

void GameTickOrchestrator::sendMessageToPlayer(uint32_t playerId, const std::vector<uint8_t>& message) {
    if (messageSender_ && !message.empty()) {
        messageSender_(playerId, message);
    }
}

float GameTickOrchestrator::calculateDeltaTime() const {
    // Get tick interval from scheduler
    auto stats = tickScheduler_->getTimingStats();
    return stats.targetTime.count() / 1000000.0f; // Convert microseconds to seconds
}

bool GameTickOrchestrator::validateConfig() const {
    return config_.isValid();
}

} // namespace agar