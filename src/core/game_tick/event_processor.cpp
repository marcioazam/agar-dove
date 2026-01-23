/**
 * @file event_processor.cpp
 * @brief Implementation of game event processing and input handling
 */

#include "event_processor.hpp"
#include "../../shared/math.hpp"
#include <algorithm>
#include <iostream>

namespace agar {

EventProcessor::EventProcessor(const EventProcessorConfig& config)
    : config_(config)
{
    if (!validateConfig()) {
        throw std::invalid_argument("Invalid EventProcessor configuration");
    }
}

Result<void, std::string> EventProcessor::queuePlayerInput(uint32_t playerId, 
                                                          uint32_t sequence, 
                                                          const Vec2& direction) {
    // Create input event
    PlayerInputEvent input(playerId, sequence, direction);
    
    // Validate input
    auto validationResult = validateInput(input);
    if (!validationResult.isSuccess()) {
        currentStats_.validationFailures++;
        return validationResult;
    }
    
    // Check if input should be processed (not duplicate/old)
    if (!shouldProcessInput(input)) {
        currentStats_.duplicatesFiltered++;
        return Result<void, std::string>::failure("Duplicate or old input sequence");
    }
    
    // Queue input
    {
        std::lock_guard<std::mutex> lock(inputMutex_);
        
        // Check queue size limit
        if (inputQueue_.size() >= config_.inputBufferSize) {
            currentStats_.inputsDropped++;
            return Result<void, std::string>::failure("Input queue full");
        }
        
        inputQueue_.push(input);
        currentStats_.inputsQueued++;
    }
    
    return Result<void, std::string>::success();
}

Result<std::vector<PlayerInputEvent>, std::string> EventProcessor::processQueuedInputs(size_t maxInputs) {
    std::vector<PlayerInputEvent> inputsToProcess;
    
    // Extract inputs from queue
    {
        std::lock_guard<std::mutex> lock(inputMutex_);
        
        size_t inputsToExtract = std::min(maxInputs, inputQueue_.size());
        inputsToProcess.reserve(inputsToExtract);
        
        for (size_t i = 0; i < inputsToExtract && !inputQueue_.empty(); ++i) {
            PlayerInputEvent input = inputQueue_.front();
            inputQueue_.pop();
            
            // Final validation before processing
            if (!isInputTooOld(input)) {
                inputsToProcess.push_back(input);
                
                // Update sequence tracking
                lastProcessedSequence_[input.playerId] = input.sequence;
            } else {
                currentStats_.inputsDropped++;
            }
        }
    }
    
    currentStats_.inputsProcessed += inputsToProcess.size();
    
    return Result<std::vector<PlayerInputEvent>, std::string>::success(inputsToProcess);
}

Result<void, std::string> EventProcessor::clearPlayerInputs(uint32_t playerId) {
    if (playerId == 0) {
        return Result<void, std::string>::failure("Invalid player ID: 0");
    }
    
    std::lock_guard<std::mutex> lock(inputMutex_);
    
    // Remove inputs for specific player from queue
    std::queue<PlayerInputEvent> filteredQueue;
    size_t removed = 0;
    
    while (!inputQueue_.empty()) {
        PlayerInputEvent input = inputQueue_.front();
        inputQueue_.pop();
        
        if (input.playerId != playerId) {
            filteredQueue.push(input);
        } else {
            removed++;
        }
    }
    
    inputQueue_ = std::move(filteredQueue);
    
    // Clear sequence tracking
    lastProcessedSequence_.erase(playerId);
    
    currentStats_.inputsDropped += removed;
    
    return Result<void, std::string>::success();
}

size_t EventProcessor::getQueueSize() const {
    std::lock_guard<std::mutex> lock(inputMutex_);
    return inputQueue_.size();
}

Result<size_t, std::string> EventProcessor::processBatchInputs(
    const std::vector<PlayerInputEvent>& inputs) {
    
    size_t queued = 0;
    
    for (const PlayerInputEvent& input : inputs) {
        auto result = queuePlayerInput(input.playerId, input.sequence, input.direction);
        if (result.isSuccess()) {
            queued++;
        }
        // Continue processing other inputs even if one fails
    }
    
    return Result<size_t, std::string>::success(queued);
}

bool EventProcessor::shouldProcessInput(const PlayerInputEvent& input) {
    if (!config_.enableDuplicateFiltering) {
        return true;
    }
    
    auto it = lastProcessedSequence_.find(input.playerId);
    if (it == lastProcessedSequence_.end()) {
        return true; // First input from this player
    }
    
    // Only process if sequence number is higher (prevents replay attacks)
    return input.sequence > it->second;
}

Result<void, std::string> EventProcessor::validateInput(const PlayerInputEvent& input) {
    // Validate player ID
    if (input.playerId == 0) {
        return Result<void, std::string>::failure("Invalid player ID: 0");
    }
    
    // Validate direction vector
    auto directionResult = validateAndNormalizeDirection(input.direction);
    if (!directionResult.isSuccess()) {
        return Result<void, std::string>::failure(
            "Invalid direction: " + directionResult.getError());
    }
    
    // Check input age
    if (isInputTooOld(input)) {
        return Result<void, std::string>::failure("Input too old");
    }
    
    // Apply custom validator if set
    if (inputValidator_ && !inputValidator_(input)) {
        return Result<void, std::string>::failure("Custom validation failed");
    }
    
    return Result<void, std::string>::success();
}

bool EventProcessor::isInputTooOld(const PlayerInputEvent& input) const {
    auto now = std::chrono::steady_clock::now();
    auto age = std::chrono::duration_cast<std::chrono::milliseconds>(now - input.timestamp);
    
    return age.count() > static_cast<int64_t>(config_.maxInputAge);
}

Result<Vec2, std::string> EventProcessor::validateAndNormalizeDirection(const Vec2& direction) {
    // Check for NaN or infinite values
    if (!direction.isValid()) {
        return Result<Vec2, std::string>::failure("Direction contains NaN or infinite values");
    }
    
    // Check magnitude
    float magnitude = direction.length();
    if (!std::isfinite(magnitude)) {
        return Result<Vec2, std::string>::failure("Direction magnitude is not finite");
    }
    
    // Check for extremely large values
    if (magnitude > 1000.0f) {
        return Result<Vec2, std::string>::failure("Direction magnitude too large");
    }
    
    // Normalize if needed
    if (magnitude > 1.0f) {
        if (magnitude > 0.0f) {
            Vec2 normalized = direction / magnitude;
            return Result<Vec2, std::string>::success(normalized);
        } else {
            return Result<Vec2, std::string>::success(Vec2(0.0f, 0.0f));
        }
    }
    
    // Check for extremely small non-zero vectors
    if (magnitude > 0.0f && magnitude < 1e-6f) {
        return Result<Vec2, std::string>::failure("Direction magnitude too small");
    }
    
    return Result<Vec2, std::string>::success(direction);
}

void EventProcessor::updateStats(size_t queued, size_t processed, size_t dropped, 
                                size_t duplicates, size_t validationFailures) {
    currentStats_.inputsQueued += queued;
    currentStats_.inputsProcessed += processed;
    currentStats_.inputsDropped += dropped;
    currentStats_.duplicatesFiltered += duplicates;
    currentStats_.validationFailures += validationFailures;
}

bool EventProcessor::validateConfig() const {
    return config_.isValid();
}

} // namespace agar