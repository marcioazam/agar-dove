/**
 * @file input_processor.cpp
 * @brief Implementation of player input processing and validation
 */

#include "input_processor.hpp"
#include <iostream>
#include <algorithm>
#include <sstream>

namespace agar {

InputProcessor::InputProcessor(World& world, const InputProcessorConfig& config)
    : world_(world), config_(config)
{
    std::cout << "InputProcessor initialized with max speed: " << config_.maxMovementSpeed << std::endl;
}

ValidatedInput InputProcessor::processInput(uint32_t playerId, uint32_t sequence, 
                                           const Vec2& direction, float deltaTime) {
    ValidatedInput input(playerId, sequence, direction);
    
    // Validate player exists
    const Player* player = world_.getPlayer(playerId);
    if (!player) {
        input.validationResult = InputValidationResult::INVALID_PLAYER;
        recordValidationResult(input.validationResult);
        return input;
    }
    
    // Validate direction vector
    input.validationResult = validateDirection(direction);
    if (input.validationResult != InputValidationResult::VALID) {
        recordValidationResult(input.validationResult);
        if (isSuspiciousResult(input.validationResult)) {
            reportSuspiciousActivity(playerId, "Invalid direction vector", input.validationResult);
        }
        return input;
    }
    
    // Validate sequence number if enabled
    if (config_.enableSequenceValidation) {
        input.validationResult = validateSequence(playerId, sequence);
        if (input.validationResult != InputValidationResult::VALID) {
            recordValidationResult(input.validationResult);
            if (isSuspiciousResult(input.validationResult)) {
                reportSuspiciousActivity(playerId, "Invalid sequence number", input.validationResult);
            }
            return input;
        }
    }
    
    // Check rate limiting if enabled
    if (config_.enableRateLimit) {
        input.validationResult = checkRateLimit(playerId);
        if (input.validationResult != InputValidationResult::VALID) {
            recordValidationResult(input.validationResult);
            return input;
        }
    }
    
    // Calculate velocity
    input.calculatedVelocity = calculateVelocity(playerId, direction, deltaTime);
    
    // Validate calculated speed
    input.validationResult = validateSpeed(playerId, input.calculatedVelocity);
    if (input.validationResult != InputValidationResult::VALID) {
        recordValidationResult(input.validationResult);
        if (isSuspiciousResult(input.validationResult)) {
            reportSuspiciousActivity(playerId, "Excessive movement speed", input.validationResult);
        }
        return input;
    }
    
    // Validate position change if enabled
    if (config_.enablePositionValidation) {
        Vec2 currentPos = player->getPosition();
        Vec2 newPos = currentPos + input.calculatedVelocity * deltaTime;
        
        input.validationResult = validatePosition(playerId, newPos);
        if (input.validationResult != InputValidationResult::VALID) {
            recordValidationResult(input.validationResult);
            if (isSuspiciousResult(input.validationResult)) {
                reportSuspiciousActivity(playerId, "Invalid position change", input.validationResult);
            }
            return input;
        }
    }
    
    // Input is valid
    recordValidationResult(InputValidationResult::VALID);
    return input;
}

bool InputProcessor::applyInput(const ValidatedInput& input) {
    if (!input.isValid()) {
        return false;
    }
    
    // Get player
    Player* player = world_.getPlayer(input.playerId);
    if (!player) {
        return false;
    }
    
    // Calculate new position
    Vec2 currentPos = player->getPosition();
    float deltaTime = 0.05f; // 50ms for 20Hz tick rate
    Vec2 newPos = currentPos + input.calculatedVelocity * deltaTime;
    
    // Update player position (world handles boundary clamping)
    bool success = world_.updatePlayerPosition(input.playerId, newPos);
    
    if (success) {
        // Update player state tracking
        std::lock_guard<std::mutex> lock(statesMutex_);
        PlayerInputState* playerState = getOrCreatePlayerState(input.playerId);
        if (playerState) {
            playerState->lastSequence = input.sequence;
            playerState->lastPosition = newPos;
            playerState->lastInputTime = input.timestamp;
        }
    }
    
    return success;
}

std::vector<ValidatedInput> InputProcessor::processBatch(
    const std::vector<std::tuple<uint32_t, uint32_t, Vec2>>& inputs, 
    float deltaTime) {
    
    std::vector<ValidatedInput> results;
    results.reserve(inputs.size());
    
    for (const auto& inputTuple : inputs) {
        uint32_t playerId = std::get<0>(inputTuple);
        uint32_t sequence = std::get<1>(inputTuple);
        Vec2 direction = std::get<2>(inputTuple);
        
        ValidatedInput result = processInput(playerId, sequence, direction, deltaTime);
        results.push_back(result);
    }
    
    return results;
}

bool InputProcessor::addPlayer(uint32_t playerId) {
    if (playerId == 0) {
        return false;
    }
    
    std::lock_guard<std::mutex> lock(statesMutex_);
    
    if (playerStates_.find(playerId) != playerStates_.end()) {
        return false; // Player already exists
    }
    
    playerStates_[playerId] = std::make_unique<PlayerInputState>(playerId);
    logInput("Added player " + std::to_string(playerId) + " to input tracking");
    return true;
}

bool InputProcessor::removePlayer(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(statesMutex_);
    
    auto it = playerStates_.find(playerId);
    if (it == playerStates_.end()) {
        return false;
    }
    
    playerStates_.erase(it);
    logInput("Removed player " + std::to_string(playerId) + " from input tracking");
    return true;
}

bool InputProcessor::resetPlayerState(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(statesMutex_);
    
    auto it = playerStates_.find(playerId);
    if (it == playerStates_.end()) {
        return false;
    }
    
    // Reset state but keep player ID
    it->second = std::make_unique<PlayerInputState>(playerId);
    logInput("Reset input state for player " + std::to_string(playerId));
    return true;
}

InputValidationResult InputProcessor::validateDirection(const Vec2& direction) const {
    // Check for NaN or infinity
    if (!direction.isValid()) {
        return InputValidationResult::INVALID_DIRECTION;
    }
    
    // Check magnitude
    float magnitude = direction.length();
    if (!std::isfinite(magnitude) || magnitude > config_.maxDirectionMagnitude) {
        return InputValidationResult::INVALID_MAGNITUDE;
    }
    
    return InputValidationResult::VALID;
}

InputValidationResult InputProcessor::validateSequence(uint32_t playerId, uint32_t sequence) {
    std::lock_guard<std::mutex> lock(statesMutex_);
    
    PlayerInputState* playerState = getOrCreatePlayerState(playerId);
    if (!playerState) {
        return InputValidationResult::INVALID_PLAYER;
    }
    
    // Check for duplicate sequence
    if (sequence == playerState->lastSequence) {
        return InputValidationResult::DUPLICATE_SEQUENCE;
    }
    
    // Check for old sequence (allowing some tolerance for network reordering)
    if (sequence < playerState->lastSequence && 
        (playerState->lastSequence - sequence) > 10) {
        return InputValidationResult::OLD_SEQUENCE;
    }
    
    return InputValidationResult::VALID;
}

InputValidationResult InputProcessor::checkRateLimit(uint32_t playerId) {
    std::lock_guard<std::mutex> lock(statesMutex_);
    
    PlayerInputState* playerState = getOrCreatePlayerState(playerId);
    if (!playerState) {
        return InputValidationResult::INVALID_PLAYER;
    }
    
    auto now = std::chrono::steady_clock::now();
    
    // Check if input is too old
    auto inputAge = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - playerState->lastInputTime);
    
    if (inputAge.count() > config_.maxInputAge) {
        return InputValidationResult::TOO_OLD;
    }
    
    // Update rate limiting window
    updateRateLimit(*playerState);
    
    // Check rate limit
    if (playerState->inputCount >= config_.maxInputsPerSecond) {
        return InputValidationResult::RATE_LIMITED;
    }
    
    // Update counters
    playerState->inputCount++;
    playerState->lastInputTime = now;
    
    return InputValidationResult::VALID;
}

InputValidationResult InputProcessor::validateSpeed(uint32_t playerId, const Vec2& velocity) const {
    const Player* player = world_.getPlayer(playerId);
    if (!player) {
        return InputValidationResult::INVALID_PLAYER;
    }
    
    float speed = velocity.length();
    
    // Check for invalid speed values
    if (!std::isfinite(speed)) {
        return InputValidationResult::INVALID_SPEED;
    }
    
    // Check against player's maximum speed
    float maxSpeed = player->getMaxSpeed();
    if (speed > maxSpeed * 1.1f) { // Allow 10% tolerance
        return InputValidationResult::INVALID_SPEED;
    }
    
    // Check against global maximum
    if (speed > config_.maxMovementSpeed) {
        return InputValidationResult::INVALID_SPEED;
    }
    
    return InputValidationResult::VALID;
}

InputValidationResult InputProcessor::validatePosition(uint32_t playerId, const Vec2& newPosition) const {
    std::lock_guard<std::mutex> lock(statesMutex_);
    
    auto it = playerStates_.find(playerId);
    if (it == playerStates_.end()) {
        return InputValidationResult::VALID; // No previous position to compare
    }
    
    const PlayerInputState* playerState = it->second.get();
    Vec2 lastPos = playerState->lastPosition;
    
    // Check for impossible position jumps
    float distance = (newPosition - lastPos).length();
    if (distance > config_.maxPositionJump) {
        return InputValidationResult::INVALID_SPEED; // Treat as speed violation
    }
    
    return InputValidationResult::VALID;
}

const PlayerInputState* InputProcessor::getPlayerState(uint32_t playerId) const {
    std::lock_guard<std::mutex> lock(statesMutex_);
    
    auto it = playerStates_.find(playerId);
    return (it != playerStates_.end()) ? it->second.get() : nullptr;
}

std::unordered_map<InputValidationResult, uint32_t> InputProcessor::getValidationStats() const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    return validationStats_;
}

void InputProcessor::clearValidationStats() {
    std::lock_guard<std::mutex> lock(statsMutex_);
    validationStats_.clear();
}

// Static utility methods

std::string InputProcessor::validationResultToString(InputValidationResult result) {
    switch (result) {
        case InputValidationResult::VALID: return "VALID";
        case InputValidationResult::INVALID_PLAYER: return "INVALID_PLAYER";
        case InputValidationResult::INVALID_DIRECTION: return "INVALID_DIRECTION";
        case InputValidationResult::INVALID_MAGNITUDE: return "INVALID_MAGNITUDE";
        case InputValidationResult::INVALID_SPEED: return "INVALID_SPEED";
        case InputValidationResult::DUPLICATE_SEQUENCE: return "DUPLICATE_SEQUENCE";
        case InputValidationResult::OLD_SEQUENCE: return "OLD_SEQUENCE";
        case InputValidationResult::TOO_OLD: return "TOO_OLD";
        case InputValidationResult::RATE_LIMITED: return "RATE_LIMITED";
        default: return "UNKNOWN";
    }
}

bool InputProcessor::isSuspiciousResult(InputValidationResult result) {
    switch (result) {
        case InputValidationResult::INVALID_SPEED:
        case InputValidationResult::DUPLICATE_SEQUENCE:
        case InputValidationResult::INVALID_MAGNITUDE:
            return true;
        default:
            return false;
    }
}

// Private helper methods

PlayerInputState* InputProcessor::getOrCreatePlayerState(uint32_t playerId) {
    auto it = playerStates_.find(playerId);
    if (it != playerStates_.end()) {
        return it->second.get();
    }
    
    // Check if player exists in world
    if (!world_.getPlayer(playerId)) {
        return nullptr;
    }
    
    // Create new state
    playerStates_[playerId] = std::make_unique<PlayerInputState>(playerId);
    return playerStates_[playerId].get();
}

Vec2 InputProcessor::calculateVelocity(uint32_t playerId, const Vec2& direction, float deltaTime) const {
    const Player* player = world_.getPlayer(playerId);
    if (!player) {
        return Vec2(0.0f, 0.0f);
    }
    
    // Normalize direction
    Vec2 normalizedDir = direction.normalized();
    
    // Calculate velocity based on player's max speed
    float maxSpeed = player->getMaxSpeed();
    return normalizedDir * maxSpeed;
}

void InputProcessor::updateRateLimit(PlayerInputState& playerState) {
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - playerState.windowStart);
    
    // Reset window if enough time has passed
    if (elapsed.count() >= config_.rateLimitWindow) {
        playerState.windowStart = now;
        playerState.inputCount = 0;
    }
}

void InputProcessor::recordValidationResult(InputValidationResult result) {
    std::lock_guard<std::mutex> lock(statsMutex_);
    validationStats_[result]++;
}

void InputProcessor::reportSuspiciousActivity(uint32_t playerId, const std::string& reason, 
                                             InputValidationResult result) {
    if (config_.logSuspiciousActivity) {
        logInput("SUSPICIOUS: Player " + std::to_string(playerId) + " - " + reason + 
                " (" + validationResultToString(result) + ")", "WARN");
    }
    
    if (suspiciousActivityCallback_) {
        suspiciousActivityCallback_(playerId, reason);
    }
}

void InputProcessor::logInput(const std::string& message, const std::string& level) const {
    std::cout << "[INPUT:" << level << "] " << message << std::endl;
}

} // namespace agar