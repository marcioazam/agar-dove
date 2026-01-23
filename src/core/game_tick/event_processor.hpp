/**
 * @file event_processor.hpp
 * @brief Game event processing and input handling component
 * 
 * Handles player input processing, event queuing, and validation
 * for the game server.
 */

#pragma once

#include "agar_server/result.hpp"
#include "agar_server/vec2.hpp"
#include <cstdint>
#include <vector>
#include <queue>
#include <unordered_map>
#include <mutex>
#include <chrono>
#include <functional>

namespace agar {

/**
 * @brief Player input event with timestamp and validation
 */
struct PlayerInputEvent {
    uint32_t playerId;
    uint32_t sequence;
    Vec2 direction;
    std::chrono::steady_clock::time_point timestamp;
    
    PlayerInputEvent(uint32_t id, uint32_t seq, const Vec2& dir)
        : playerId(id), sequence(seq), direction(dir)
        , timestamp(std::chrono::steady_clock::now()) {}
};

/**
 * @brief Event processing statistics
 */
struct EventProcessingStats {
    size_t inputsQueued = 0;
    size_t inputsProcessed = 0;
    size_t inputsDropped = 0;
    size_t duplicatesFiltered = 0;
    size_t validationFailures = 0;
    
    void reset() {
        inputsQueued = 0;
        inputsProcessed = 0;
        inputsDropped = 0;
        duplicatesFiltered = 0;
        validationFailures = 0;
    }
};

/**
 * @brief Interface for event processing
 */
class IEventProcessor {
public:
    using InputValidator = std::function<bool(const PlayerInputEvent&)>;
    
    virtual ~IEventProcessor() = default;
    
    /**
     * @brief Queue player input for processing
     * @param playerId Player identifier
     * @param sequence Input sequence number
     * @param direction Movement direction
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> queuePlayerInput(uint32_t playerId, 
                                                      uint32_t sequence, 
                                                      const Vec2& direction) = 0;
    
    /**
     * @brief Process queued inputs up to specified limit
     * @param maxInputs Maximum number of inputs to process
     * @return Result with processed inputs or error
     */
    virtual Result<std::vector<PlayerInputEvent>, std::string> processQueuedInputs(size_t maxInputs) = 0;
    
    /**
     * @brief Clear all queued inputs for a player
     * @param playerId Player identifier
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> clearPlayerInputs(uint32_t playerId) = 0;
    
    /**
     * @brief Get current queue size
     */
    virtual size_t getQueueSize() const = 0;
    
    /**
     * @brief Get processing statistics
     */
    virtual EventProcessingStats getProcessingStats() const = 0;
    
    /**
     * @brief Set custom input validator
     */
    virtual void setInputValidator(InputValidator validator) = 0;
};

/**
 * @brief Event processor configuration
 */
struct EventProcessorConfig {
    uint32_t maxInputsPerTick = 1000;          // Input processing limit per tick
    uint32_t maxInputAge = 200;                // Maximum input age in milliseconds
    bool enableInputValidation = true;         // Enable comprehensive input validation
    bool enableDuplicateFiltering = true;     // Filter duplicate/old sequence numbers
    uint32_t inputBufferSize = 10000;          // Maximum queued inputs
    
    bool isValid() const {
        return maxInputsPerTick > 0 && maxInputsPerTick <= 100000 &&
               maxInputAge > 0 && maxInputAge <= 10000 &&
               inputBufferSize > 0 && inputBufferSize <= 1000000;
    }
};

/**
 * @brief Event processor implementation
 * 
 * Handles input queuing, validation, duplicate filtering, and batch processing
 * for player inputs and game events.
 */
class EventProcessor : public IEventProcessor {
public:
    /**
     * @brief Create event processor
     * @param config Processor configuration
     */
    explicit EventProcessor(const EventProcessorConfig& config = {});
    
    ~EventProcessor() override = default;
    
    // IEventProcessor implementation
    Result<void, std::string> queuePlayerInput(uint32_t playerId, 
                                              uint32_t sequence, 
                                              const Vec2& direction) override;
    Result<std::vector<PlayerInputEvent>, std::string> processQueuedInputs(size_t maxInputs) override;
    Result<void, std::string> clearPlayerInputs(uint32_t playerId) override;
    size_t getQueueSize() const override;
    EventProcessingStats getProcessingStats() const override { return currentStats_; }
    void setInputValidator(InputValidator validator) override { inputValidator_ = validator; }
    
    /**
     * @brief Process batch of player inputs
     * @param inputs Vector of input events to queue
     * @return Result with number of inputs queued or error
     */
    Result<size_t, std::string> processBatchInputs(const std::vector<PlayerInputEvent>& inputs);
    
    /**
     * @brief Check if input should be processed (not duplicate/old)
     * @param input Input event to check
     * @return true if input should be processed
     */
    bool shouldProcessInput(const PlayerInputEvent& input);

private:
    // Configuration
    EventProcessorConfig config_;
    
    // Input processing
    std::queue<PlayerInputEvent> inputQueue_;
    std::unordered_map<uint32_t, uint32_t> lastProcessedSequence_; // playerId -> sequence
    mutable std::mutex inputMutex_;
    
    // Statistics
    EventProcessingStats currentStats_;
    
    // Validation
    InputValidator inputValidator_;
    
    // Private methods
    
    /**
     * @brief Validate player input event
     * @param input Input to validate
     * @return Result indicating if input is valid
     */
    Result<void, std::string> validateInput(const PlayerInputEvent& input);
    
    /**
     * @brief Check if input is too old to process
     * @param input Input to check
     * @return true if input is too old
     */
    bool isInputTooOld(const PlayerInputEvent& input) const;
    
    /**
     * @brief Normalize and validate direction vector
     * @param direction Direction to validate
     * @return Normalized direction or error
     */
    Result<Vec2, std::string> validateAndNormalizeDirection(const Vec2& direction);
    
    /**
     * @brief Update processing statistics
     * @param queued Number of inputs queued
     * @param processed Number of inputs processed
     * @param dropped Number of inputs dropped
     * @param duplicates Number of duplicates filtered
     * @param validationFailures Number of validation failures
     */
    void updateStats(size_t queued, size_t processed, size_t dropped, 
                    size_t duplicates, size_t validationFailures);
    
    /**
     * @brief Validate configuration
     * @return true if configuration is valid
     */
    bool validateConfig() const;
};

} // namespace agar