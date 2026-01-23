/**
 * @file input_processor.hpp
 * @brief Player input processing and validation system
 * 
 * This file contains the InputProcessor class that handles player input
 * validation, sequence tracking, and movement calculations with security
 * measures against cheating and malicious inputs.
 */

#pragma once

#include "core/entities/entity.hpp"
#include "core/world/world.hpp"
#include "agar_server/vec2.hpp"
#include "math.hpp"
#include <unordered_map>
#include <chrono>
#include <mutex>
#include <functional>

namespace agar {

/**
 * @brief Player input validation result
 */
enum class InputValidationResult {
    VALID,              // Input is valid and should be processed
    INVALID_PLAYER,     // Player does not exist
    INVALID_DIRECTION,  // Direction vector is invalid (NaN, infinity, etc.)
    INVALID_MAGNITUDE,  // Direction magnitude is too large
    INVALID_SPEED,      // Calculated speed exceeds limits
    DUPLICATE_SEQUENCE, // Sequence number already processed
    OLD_SEQUENCE,       // Sequence number is older than expected
    TOO_OLD,           // Input timestamp is too old
    RATE_LIMITED       // Player is sending inputs too fast
};

/**
 * @brief Player input with validation metadata
 */
struct ValidatedInput {
    uint32_t playerId;
    uint32_t sequence;
    Vec2 direction;
    Vec2 calculatedVelocity;
    std::chrono::steady_clock::time_point timestamp;
    InputValidationResult validationResult;
    
    ValidatedInput(uint32_t id, uint32_t seq, Vec2 dir)
        : playerId(id), sequence(seq), direction(dir)
        , timestamp(std::chrono::steady_clock::now())
        , validationResult(InputValidationResult::VALID) {}
    
    bool isValid() const { return validationResult == InputValidationResult::VALID; }
};

/**
 * @brief Player state tracking for input processing
 */
struct PlayerInputState {
    uint32_t playerId;
    uint32_t lastSequence = 0;
    Vec2 lastPosition;
    std::chrono::steady_clock::time_point lastInputTime;
    uint32_t inputCount = 0;
    std::chrono::steady_clock::time_point windowStart;
    
    PlayerInputState(uint32_t id) 
        : playerId(id)
        , lastInputTime(std::chrono::steady_clock::now())
        , windowStart(std::chrono::steady_clock::now()) {}
};

/**
 * @brief Input processor configuration
 */
struct InputProcessorConfig {
    float maxDirectionMagnitude = 1.1f;        // Maximum allowed direction vector magnitude
    float maxMovementSpeed = 500.0f;           // Maximum movement speed in units/second
    uint32_t maxInputAge = 200;                // Maximum input age in milliseconds
    uint32_t maxInputsPerSecond = 60;          // Rate limit: inputs per second per player
    uint32_t rateLimitWindow = 1000;           // Rate limit window in milliseconds
    bool enableSequenceValidation = true;      // Enable sequence number validation
    bool enableRateLimit = true;               // Enable rate limiting
    bool enablePositionValidation = true;      // Enable position-based validation
    float maxPositionJump = 1000.0f;          // Maximum position change per input
    bool logSuspiciousActivity = true;         // Log potential cheating attempts
};

/**
 * @brief Input processor with comprehensive validation and anti-cheat measures
 * 
 * Handles player input validation, sequence tracking, rate limiting, and movement
 * calculations. Provides security measures against speed hacking, input replay,
 * and other forms of cheating.
 */
class InputProcessor {
public:
    using SuspiciousActivityCallback = std::function<void(uint32_t playerId, const std::string& reason)>;
    
    /**
     * @brief Create input processor
     * @param world Reference to game world
     * @param config Processor configuration
     */
    explicit InputProcessor(World& world, const InputProcessorConfig& config = {});
    
    ~InputProcessor() = default;
    
    // Input processing
    
    /**
     * @brief Validate and process player input
     * @param playerId Player identifier
     * @param sequence Input sequence number
     * @param direction Movement direction vector
     * @param deltaTime Time step for movement calculation
     * @return Validated input with processing result
     */
    ValidatedInput processInput(uint32_t playerId, uint32_t sequence, 
                               const Vec2& direction, float deltaTime);
    
    /**
     * @brief Apply validated input to world state
     * @param input Validated input to apply
     * @return true if input was applied successfully
     */
    bool applyInput(const ValidatedInput& input);
    
    /**
     * @brief Batch process multiple inputs
     * @param inputs Vector of inputs to process
     * @param deltaTime Time step for movement calculations
     * @return Vector of validated inputs
     */
    std::vector<ValidatedInput> processBatch(
        const std::vector<std::tuple<uint32_t, uint32_t, Vec2>>& inputs, 
        float deltaTime);
    
    // Player management
    
    /**
     * @brief Add player to input tracking
     * @param playerId Player identifier
     * @return true if player was added
     */
    bool addPlayer(uint32_t playerId);
    
    /**
     * @brief Remove player from input tracking
     * @param playerId Player identifier
     * @return true if player was removed
     */
    bool removePlayer(uint32_t playerId);
    
    /**
     * @brief Reset player input state (on reconnection)
     * @param playerId Player identifier
     * @return true if state was reset
     */
    bool resetPlayerState(uint32_t playerId);
    
    // Validation methods
    
    /**
     * @brief Validate direction vector
     * @param direction Direction to validate
     * @return Validation result
     */
    InputValidationResult validateDirection(const Vec2& direction) const;
    
    /**
     * @brief Validate sequence number for player
     * @param playerId Player identifier
     * @param sequence Sequence number to validate
     * @return Validation result
     */
    InputValidationResult validateSequence(uint32_t playerId, uint32_t sequence);
    
    /**
     * @brief Check rate limiting for player
     * @param playerId Player identifier
     * @return Validation result
     */
    InputValidationResult checkRateLimit(uint32_t playerId);
    
    /**
     * @brief Validate calculated movement speed
     * @param playerId Player identifier
     * @param velocity Calculated velocity vector
     * @return Validation result
     */
    InputValidationResult validateSpeed(uint32_t playerId, const Vec2& velocity) const;
    
    /**
     * @brief Validate position change
     * @param playerId Player identifier
     * @param newPosition New calculated position
     * @return Validation result
     */
    InputValidationResult validatePosition(uint32_t playerId, const Vec2& newPosition) const;
    
    // Statistics and monitoring
    
    /**
     * @brief Get input statistics for a player
     * @param playerId Player identifier
     * @return Player input state or nullptr if not found
     */
    const PlayerInputState* getPlayerState(uint32_t playerId) const;
    
    /**
     * @brief Get total number of tracked players
     * @return Number of players being tracked
     */
    size_t getTrackedPlayerCount() const { return playerStates_.size(); }
    
    /**
     * @brief Get validation statistics
     * @return Map of validation result to count
     */
    std::unordered_map<InputValidationResult, uint32_t> getValidationStats() const;
    
    /**
     * @brief Clear validation statistics
     */
    void clearValidationStats();
    
    // Configuration
    
    /**
     * @brief Update processor configuration
     * @param config New configuration
     */
    void updateConfig(const InputProcessorConfig& config) { config_ = config; }
    
    /**
     * @brief Get current configuration
     * @return Current configuration
     */
    const InputProcessorConfig& getConfig() const { return config_; }
    
    /**
     * @brief Set suspicious activity callback
     * @param callback Function to call when suspicious activity is detected
     */
    void setSuspiciousActivityCallback(SuspiciousActivityCallback callback) {
        suspiciousActivityCallback_ = callback;
    }
    
    // Utility methods
    
    /**
     * @brief Convert validation result to string
     * @param result Validation result
     * @return String description
     */
    static std::string validationResultToString(InputValidationResult result);
    
    /**
     * @brief Check if validation result indicates suspicious activity
     * @param result Validation result
     * @return true if result suggests potential cheating
     */
    static bool isSuspiciousResult(InputValidationResult result);

private:
    // Core data
    World& world_;
    InputProcessorConfig config_;
    
    // Player state tracking
    std::unordered_map<uint32_t, std::unique_ptr<PlayerInputState>> playerStates_;
    mutable std::mutex statesMutex_;
    
    // Statistics
    std::unordered_map<InputValidationResult, uint32_t> validationStats_;
    mutable std::mutex statsMutex_;
    
    // Callbacks
    SuspiciousActivityCallback suspiciousActivityCallback_;
    
    // Helper methods
    
    /**
     * @brief Get or create player input state
     * @param playerId Player identifier
     * @return Pointer to player state or nullptr if player doesn't exist
     */
    PlayerInputState* getOrCreatePlayerState(uint32_t playerId);
    
    /**
     * @brief Calculate movement velocity from direction and player properties
     * @param playerId Player identifier
     * @param direction Normalized direction vector
     * @param deltaTime Time step
     * @return Calculated velocity vector
     */
    Vec2 calculateVelocity(uint32_t playerId, const Vec2& direction, float deltaTime) const;
    
    /**
     * @brief Update rate limiting state for player
     * @param playerState Player state to update
     */
    void updateRateLimit(PlayerInputState& playerState);
    
    /**
     * @brief Record validation result in statistics
     * @param result Validation result to record
     */
    void recordValidationResult(InputValidationResult result);
    
    /**
     * @brief Report suspicious activity
     * @param playerId Player identifier
     * @param reason Description of suspicious activity
     * @param result Validation result that triggered the report
     */
    void reportSuspiciousActivity(uint32_t playerId, const std::string& reason, 
                                 InputValidationResult result);
    
    /**
     * @brief Log input processing information
     * @param message Log message
     * @param level Log level (INFO, WARN, ERROR)
     */
    void logInput(const std::string& message, const std::string& level = "INFO") const;
};

} // namespace agar