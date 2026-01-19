/**
 * @file game_tick.cpp
 * @brief Implementation of game tick scheduler with fixed-timestep loop
 */

#include "game_tick.hpp"
#include "math.hpp"
#include <iostream>
#include <algorithm>
#include <iomanip>

namespace agar {

GameTick::GameTick(boost::asio::io_context& ioContext, World& world, 
                   AOIManager& aoiManager, const Config& config)
    : ioContext_(ioContext)
    , world_(world)
    , aoiManager_(aoiManager)
    , config_(config)
    , tickTimer_(std::make_unique<boost::asio::steady_timer>(ioContext))
    , lastTickTime_(std::chrono::steady_clock::now())
    , tickInterval_(calculateTickInterval(config.tickRate))
{
    if (!validateConfig()) {
        throw std::invalid_argument("Invalid GameTick configuration");
    }
    
    // Initialize statistics
    currentStats_.targetTime = tickInterval_;
    recentTickTimes_.reserve(1000); // Reserve space for recent tick times
    
    logTick("GameTick initialized with " + std::to_string(config_.tickRate) + "Hz rate");
}

GameTick::~GameTick() {
    stop();
    logTick("GameTick destroyed");
}

bool GameTick::start() {
    if (running_) {
        logTick("GameTick already running", "WARN");
        return false;
    }
    
    running_ = true;
    paused_ = false;
    lastTickTime_ = std::chrono::steady_clock::now();
    
    // Schedule first tick
    scheduleNextTick();
    
    logTick("GameTick started");
    return true;
}

void GameTick::stop() {
    if (!running_) {
        return;
    }
    
    running_ = false;
    
    // Cancel timer
    if (tickTimer_) {
        boost::system::error_code ec;
        tickTimer_->cancel(ec);
    }
    
    // Clear input queue
    {
        std::lock_guard<std::mutex> lock(inputMutex_);
        while (!inputQueue_.empty()) {
            inputQueue_.pop();
        }
        lastProcessedSequence_.clear();
    }
    
    logTick("GameTick stopped");
}

bool GameTick::queuePlayerInput(uint32_t playerId, uint32_t sequence, const Vec2& direction) {
    // Input validation
    if (playerId == 0) {
        logTick("Invalid player ID: 0", "WARN");
        return false;
    }
    
    if (!direction.isValid()) {
        logTick("Invalid direction vector for player " + std::to_string(playerId), "WARN");
        return false;
    }
    
    // Normalize direction vector for security
    Vec2 normalizedDirection = validateAndNormalizeVector(direction, 1.0f);
    
    // Create input
    PlayerInput input(playerId, sequence, normalizedDirection);
    
    // Additional validation if enabled
    if (config_.enableInputValidation && !validateInput(input)) {
        return false;
    }
    
    // Queue input
    {
        std::lock_guard<std::mutex> lock(inputMutex_);
        
        // Check queue size limit
        if (inputQueue_.size() >= config_.inputBufferSize) {
            logTick("Input queue full, dropping input from player " + std::to_string(playerId), "WARN");
            return false;
        }
        
        inputQueue_.push(input);
    }
    
    return true;
}

size_t GameTick::processBatchInputs(const std::vector<PlayerInput>& inputs) {
    size_t processed = 0;
    
    for (const PlayerInput& input : inputs) {
        if (queuePlayerInput(input.playerId, input.sequence, input.direction)) {
            processed++;
        }
    }
    
    return processed;
}

void GameTick::clearPlayerInputs(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(inputMutex_);
    
    // Remove inputs for specific player from queue
    std::queue<PlayerInput> filteredQueue;
    while (!inputQueue_.empty()) {
        PlayerInput input = inputQueue_.front();
        inputQueue_.pop();
        
        if (input.playerId != playerId) {
            filteredQueue.push(input);
        }
    }
    
    inputQueue_ = std::move(filteredQueue);
    
    // Clear sequence tracking
    lastProcessedSequence_.erase(playerId);
    
    logTick("Cleared inputs for player " + std::to_string(playerId));
}

TickStats GameTick::getCurrentStats() const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    return currentStats_;
}

std::chrono::microseconds GameTick::getAverageTickTime(size_t tickCount) const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    
    if (recentTickTimes_.empty()) {
        return std::chrono::microseconds{0};
    }
    
    size_t count = std::min(tickCount, recentTickTimes_.size());
    auto start = recentTickTimes_.end() - count;
    
    auto total = std::accumulate(start, recentTickTimes_.end(), 
                                std::chrono::microseconds{0});
    
    return total / count;
}

float GameTick::getActualTickRate() const {
    auto avgTime = getAverageTickTime(20); // Use last 20 ticks
    if (avgTime.count() == 0) {
        return 0.0f;
    }
    
    return 1000000.0f / avgTime.count(); // Convert microseconds to Hz
}

size_t GameTick::getInputQueueSize() const {
    std::lock_guard<std::mutex> lock(inputMutex_);
    return inputQueue_.size();
}

bool GameTick::setTickRate(uint32_t tickRate) {
    if (tickRate < 1 || tickRate > 1000) {
        logTick("Invalid tick rate: " + std::to_string(tickRate), "ERROR");
        return false;
    }
    
    config_.tickRate = tickRate;
    tickInterval_ = calculateTickInterval(tickRate);
    
    {
        std::lock_guard<std::mutex> lock(statsMutex_);
        currentStats_.targetTime = tickInterval_;
    }
    
    logTick("Tick rate updated to " + std::to_string(tickRate) + "Hz");
    return true;
}

// Private methods

void GameTick::processTick() {
    if (!running_ || paused_) {
        scheduleNextTick();
        return;
    }
    
    auto tickStart = std::chrono::steady_clock::now();
    
    // Reset tick statistics
    {
        std::lock_guard<std::mutex> lock(statsMutex_);
        currentStats_.reset();
        currentStats_.tickNumber++;
    }
    
    try {
        // Process player inputs
        size_t inputsProcessed = processInputs();
        
        // Update world state
        updateWorldState();
        
        // Generate network updates
        generateNetworkUpdates();
        
        // Update statistics
        auto tickEnd = std::chrono::steady_clock::now();
        auto processingTime = std::chrono::duration_cast<std::chrono::microseconds>(
            tickEnd - tickStart);
        
        updateStats(processingTime);
        
        // Call tick callback if set
        if (tickCallback_) {
            tickCallback_(getCurrentStats());
        }
        
    } catch (const std::exception& e) {
        logTick("Exception in tick processing: " + std::string(e.what()), "ERROR");
    }
    
    // Schedule next tick
    scheduleNextTick();
}

void GameTick::scheduleNextTick() {
    if (!running_) {
        return;
    }
    
    // Calculate next tick time
    lastTickTime_ += tickInterval_;
    
    // Set timer for next tick
    tickTimer_->expires_at(lastTickTime_);
    tickTimer_->async_wait([this](const boost::system::error_code& ec) {
        if (!ec && running_) {
            processTick();
        } else if (ec != boost::asio::error::operation_aborted) {
            logTick("Timer error: " + ec.message(), "ERROR");
        }
    });
}

size_t GameTick::processInputs() {
    std::vector<PlayerInput> inputsToProcess;
    
    // Extract inputs from queue
    {
        std::lock_guard<std::mutex> lock(inputMutex_);
        
        size_t maxInputs = std::min(config_.maxInputsPerTick, inputQueue_.size());
        inputsToProcess.reserve(maxInputs);
        
        for (size_t i = 0; i < maxInputs && !inputQueue_.empty(); ++i) {
            inputsToProcess.push_back(inputQueue_.front());
            inputQueue_.pop();
        }
    }
    
    // Process inputs
    size_t processed = 0;
    for (const PlayerInput& input : inputsToProcess) {
        if (shouldProcessInput(input) && !isInputTooOld(input)) {
            if (applyPlayerInput(input)) {
                processed++;
                
                // Update sequence tracking
                lastProcessedSequence_[input.playerId] = input.sequence;
            }
        }
    }
    
    // Update statistics
    {
        std::lock_guard<std::mutex> lock(statsMutex_);
        currentStats_.inputsProcessed = processed;
    }
    
    return processed;
}

void GameTick::updateWorldState() {
    // Process collisions for all players
    auto allPlayers = world_.getAllPlayers();
    size_t playersUpdated = 0;
    
    for (Player* player : allPlayers) {
        if (player) {
            uint32_t pelletsConsumed = world_.processPlayerCollisions(player->getId());
            if (pelletsConsumed > 0) {
                playersUpdated++;
            }
        }
    }
    
    // Update statistics
    {
        std::lock_guard<std::mutex> lock(statsMutex_);
        currentStats_.playersUpdated = playersUpdated;
    }
}

void GameTick::generateNetworkUpdates() {
    if (!messageSender_) {
        return; // No message sender configured
    }
    
    // Calculate AOI deltas for all players
    auto allDeltas = aoiManager_.updateAllPlayersAOI();
    size_t messagesGenerated = 0;
    
    // Generate and send messages
    for (const auto& pair : allDeltas) {
        uint32_t playerId = pair.first;
        const AOIDelta& delta = pair.second;
        
        if (delta.hasChanges()) {
            auto message = generateSnapshotDelta(playerId, delta);
            sendMessageToPlayer(playerId, message);
            messagesGenerated++;
        }
    }
    
    // Update statistics
    {
        std::lock_guard<std::mutex> lock(statsMutex_);
        currentStats_.messagesGenerated = messagesGenerated;
    }
}

bool GameTick::validateInput(const PlayerInput& input) {
    // Check player exists
    const Player* player = world_.getPlayer(input.playerId);
    if (!player) {
        return false;
    }
    
    // Validate direction vector
    if (!input.direction.isValid()) {
        return false;
    }
    
    // Check direction magnitude (should be normalized)
    float magnitude = input.direction.length();
    if (magnitude > 1.1f) { // Allow small tolerance
        logTick("Direction vector too large for player " + std::to_string(input.playerId), "WARN");
        return false;
    }
    
    // Check for reasonable movement speed
    float maxSpeed = player->getMaxSpeed();
    if (magnitude * maxSpeed > config_.maxMovementSpeed) {
        logTick("Movement speed too high for player " + std::to_string(input.playerId), "WARN");
        return false;
    }
    
    return true;
}

bool GameTick::applyPlayerInput(const PlayerInput& input) {
    Player* player = world_.getPlayer(input.playerId);
    if (!player) {
        return false;
    }
    
    // Calculate movement based on direction and player's max speed
    float maxSpeed = player->getMaxSpeed();
    Vec2 velocity = input.direction * maxSpeed;
    
    // Apply movement with time step (50ms for 20Hz)
    float deltaTime = tickInterval_.count() / 1000000.0f; // Convert to seconds
    Vec2 currentPos = player->getPosition();
    Vec2 newPos = currentPos + velocity * deltaTime;
    
    // Update player position (world will handle boundary clamping)
    return world_.updatePlayerPosition(input.playerId, newPos);
}

bool GameTick::isInputTooOld(const PlayerInput& input) const {
    auto now = std::chrono::steady_clock::now();
    auto age = std::chrono::duration_cast<std::chrono::milliseconds>(now - input.timestamp);
    
    return age.count() > config_.maxInputAge;
}

bool GameTick::shouldProcessInput(const PlayerInput& input) {
    auto it = lastProcessedSequence_.find(input.playerId);
    if (it == lastProcessedSequence_.end()) {
        return true; // First input from this player
    }
    
    // Only process if sequence number is higher (prevents replay attacks)
    return input.sequence > it->second;
}

std::vector<uint8_t> GameTick::generateSnapshotDelta(uint32_t playerId, const AOIDelta& delta) {
    // Get player state
    const Player* player = world_.getPlayer(playerId);
    if (!player) {
        return {};
    }
    
    // Create snapshot delta message
    SnapshotDelta snapshot;
    snapshot.header.type = MessageType::SNAPSHOT_DELTA;
    snapshot.serverTick = static_cast<uint32_t>(currentStats_.tickNumber);
    
    // Player state
    snapshot.playerState.id = playerId;
    snapshot.playerState.type = EntityType::PLAYER;
    snapshot.playerState.x = player->getPosition().x;
    snapshot.playerState.y = player->getPosition().y;
    snapshot.playerState.radius = player->getRadius();
    
    // Entity counts
    snapshot.addedCount = static_cast<uint16_t>(delta.addedEntities.size());
    snapshot.removedCount = static_cast<uint16_t>(delta.removedEntityIds.size());
    snapshot.updatedCount = static_cast<uint16_t>(delta.updatedEntities.size());
    
    // Calculate total message size
    size_t messageSize = sizeof(SnapshotDelta) +
                        (delta.addedEntities.size() * sizeof(EntityData)) +
                        (delta.removedEntityIds.size() * sizeof(uint32_t)) +
                        (delta.updatedEntities.size() * sizeof(EntityData));
    
    snapshot.header.length = static_cast<uint16_t>(messageSize);
    
    // Serialize message
    std::vector<uint8_t> message;
    message.reserve(messageSize);
    
    // Add header and snapshot data
    const uint8_t* snapshotBytes = reinterpret_cast<const uint8_t*>(&snapshot);
    message.insert(message.end(), snapshotBytes, snapshotBytes + sizeof(SnapshotDelta));
    
    // Add entity data
    for (Entity* entity : delta.addedEntities) {
        EntityData entityData;
        entityData.id = entity->getId();
        entityData.type = entity->getType();
        entityData.x = entity->getPosition().x;
        entityData.y = entity->getPosition().y;
        entityData.radius = entity->getRadius();
        
        const uint8_t* entityBytes = reinterpret_cast<const uint8_t*>(&entityData);
        message.insert(message.end(), entityBytes, entityBytes + sizeof(EntityData));
    }
    
    // Add removed IDs
    for (uint32_t removedId : delta.removedEntityIds) {
        const uint8_t* idBytes = reinterpret_cast<const uint8_t*>(&removedId);
        message.insert(message.end(), idBytes, idBytes + sizeof(uint32_t));
    }
    
    // Add updated entities
    for (Entity* entity : delta.updatedEntities) {
        EntityData entityData;
        entityData.id = entity->getId();
        entityData.type = entity->getType();
        entityData.x = entity->getPosition().x;
        entityData.y = entity->getPosition().y;
        entityData.radius = entity->getRadius();
        
        const uint8_t* entityBytes = reinterpret_cast<const uint8_t*>(&entityData);
        message.insert(message.end(), entityBytes, entityBytes + sizeof(EntityData));
    }
    
    return message;
}

void GameTick::sendMessageToPlayer(uint32_t playerId, const std::vector<uint8_t>& message) {
    if (messageSender_ && !message.empty()) {
        messageSender_(playerId, message);
    }
}

void GameTick::updateStats(std::chrono::microseconds processingTime) {
    std::lock_guard<std::mutex> lock(statsMutex_);
    
    currentStats_.processingTime = processingTime;
    currentStats_.onTime = checkTickTiming(processingTime);
    
    // Update recent tick times
    recentTickTimes_.push_back(processingTime);
    if (recentTickTimes_.size() > 1000) {
        recentTickTimes_.erase(recentTickTimes_.begin());
    }
}

bool GameTick::checkTickTiming(std::chrono::microseconds processingTime) const {
    // Consider on time if processing took less than 80% of tick interval
    return processingTime < (tickInterval_ * 4 / 5);
}

std::chrono::microseconds GameTick::calculateTickInterval(uint32_t tickRate) const {
    if (tickRate == 0) {
        return std::chrono::microseconds{50000}; // Default 50ms
    }
    
    return std::chrono::microseconds{1000000 / tickRate};
}

bool GameTick::validateConfig() const {
    if (config_.tickRate < 1 || config_.tickRate > 1000) {
        std::cerr << "Invalid tick rate: " << config_.tickRate << std::endl;
        return false;
    }
    
    if (config_.maxInputsPerTick == 0 || config_.maxInputsPerTick > 100000) {
        std::cerr << "Invalid max inputs per tick: " << config_.maxInputsPerTick << std::endl;
        return false;
    }
    
    if (config_.maxMovementSpeed <= 0.0f || !std::isfinite(config_.maxMovementSpeed)) {
        std::cerr << "Invalid max movement speed: " << config_.maxMovementSpeed << std::endl;
        return false;
    }
    
    if (config_.inputBufferSize == 0 || config_.inputBufferSize > 1000000) {
        std::cerr << "Invalid input buffer size: " << config_.inputBufferSize << std::endl;
        return false;
    }
    
    return true;
}

void GameTick::logTick(const std::string& message, const std::string& level) const {
    std::cout << "[TICK:" << level << "] " << message << std::endl;
}

} // namespace agar