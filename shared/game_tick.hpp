/**
 * @file game_tick.hpp
 * @brief Game tick scheduler with fixed-timestep loop for server updates
 * 
 * This file contains the GameTick system that manages the server's main game loop
 * with precise 20Hz timing, input processing, and world state updates.
 */

#pragma once

#include "world.hpp"
#include "aoi_manager.hpp"
#include "network.hpp"
#include "protocol.hpp"
#include <boost/asio.hpp>
#include <chrono>
#include <functional>
#include <queue>
#include <unordered_map>
#include <atomic>
#include <mutex>
#include <thread>

namespace agar {

/**
 * @brief Input message with timestamp and player information
 */
struct PlayerInput {
    uint32_t playerId;
    uint32_t sequence;
    Vec2 direction;
    std::chrono::steady_clock::time_point timestamp;
    
    PlayerInput(uint32_t id, uint32_t seq, Vec2 dir)
        : playerId(id), sequence(seq), direction(dir)
        , timestamp(std::chrono::steady_clock::now()) {}
};

/**
 * @brief Tick statistics for monitoring and debugging
 */
struct TickStats {
    uint64_t tickNumber = 0;
    std::chrono::microseconds processingTime{0};
    std::chrono::microseconds targetTime{50000}; // 50ms for 20Hz
    size_t inputsProcessed = 0;
    size_t playersUpdated = 0;
    size_t messagesGenerated = 0;
    bool onTime = true;
    
    void reset() {
        processingTime = std::chrono::microseconds{0};
        inputsProcessed = 0;
        playersUpdated = 0;
        messagesGenerated = 0;
        onTime = true;
    }
};

/**
 * @brief Game tick scheduler with fixed-timestep loop
 * 
 * Manages the server's main game loop with precise timing, processes player inputs,
 * updates world state, calculates AOI deltas, and generates network messages.
 * Designed for 20Hz operation (50ms per tick) with input validation and rate limiting.
 */
class GameTick {
public:
    using MessageSender = std::function<void(uint32_t playerId, const std::vector<uint8_t>&)>;
    using TickCallback = std::function<void(const TickStats&)>;
    
    /**
     * @brief Tick scheduler configuration
     */
    struct Config {
        uint32_t tickRate = 20;                    // Hz (ticks per second)
        uint32_t maxInputsPerTick = 1000;          // Input processing limit per tick
        uint32_t maxInputAge = 200;                // Maximum input age in milliseconds
        bool enableInputValidation = true;         // Enable comprehensive input validation
        bool enableTickStats = true;               // Enable tick statistics collection
        float maxMovementSpeed = 500.0f;           // Maximum allowed movement speed
        uint32_t inputBufferSize = 10000;          // Maximum queued inputs
    };
    
    /**
     * @brief Create game tick scheduler
     * @param ioContext Boost.Asio IO context for timer operations
     * @param world Game world reference
     * @param aoiManager AOI manager reference
     * @param config Tick configuration
     */
    GameTick(boost::asio::io_context& ioContext, World& world, 
             AOIManager& aoiManager, const Config& config = {});
    
    ~GameTick();
    
    // Lifecycle management
    
    /**
     * @brief Start the tick scheduler
     * @return true if started successfully
     */
    bool start();
    
    /**
     * @brief Stop the tick scheduler
     */
    void stop();
    
    /**
     * @brief Check if tick scheduler is running
     */
    bool isRunning() const { return running_; }
    
    /**
     * @brief Pause/resume tick processing
     * @param paused Whether to pause ticks
     */
    void setPaused(bool paused) { paused_ = paused; }
    
    /**
     * @brief Check if tick processing is paused
     */
    bool isPaused() const { return paused_; }
    
    // Input processing
    
    /**
     * @brief Queue player input for processing in next tick
     * @param playerId Player identifier
     * @param sequence Input sequence number
     * @param direction Normalized movement direction
     * @return true if input was queued successfully
     */
    bool queuePlayerInput(uint32_t playerId, uint32_t sequence, const Vec2& direction);
    
    /**
     * @brief Process a batch of player inputs
     * @param inputs Vector of player inputs to process
     * @return Number of inputs successfully processed
     */
    size_t processBatchInputs(const std::vector<PlayerInput>& inputs);
    
    /**
     * @brief Clear all queued inputs for a player (on disconnect)
     * @param playerId Player identifier
     */
    void clearPlayerInputs(uint32_t playerId);
    
    // Callbacks and handlers
    
    /**
     * @brief Set message sender callback for network communication
     * @param sender Function to send messages to players
     */
    void setMessageSender(MessageSender sender) { messageSender_ = sender; }
    
    /**
     * @brief Set tick callback for monitoring
     * @param callback Function called after each tick with statistics
     */
    void setTickCallback(TickCallback callback) { tickCallback_ = callback; }
    
    // Statistics and monitoring
    
    /**
     * @brief Get current tick statistics
     * @return Current tick stats
     */
    TickStats getCurrentStats() const;
    
    /**
     * @brief Get average tick processing time over last N ticks
     * @param tickCount Number of recent ticks to average (default: 100)
     * @return Average processing time in microseconds
     */
    std::chrono::microseconds getAverageTickTime(size_t tickCount = 100) const;
    
    /**
     * @brief Get current tick rate (actual, not configured)
     * @return Actual ticks per second
     */
    float getActualTickRate() const;
    
    /**
     * @brief Get total number of ticks processed
     * @return Total tick count
     */
    uint64_t getTotalTicks() const { return currentStats_.tickNumber; }
    
    /**
     * @brief Get input queue size
     * @return Number of queued inputs
     */
    size_t getInputQueueSize() const;
    
    /**
     * @brief Check if tick processing is keeping up with target rate
     * @return true if processing is on time
     */
    bool isOnTime() const { return currentStats_.onTime; }
    
    // Configuration
    
    /**
     * @brief Update tick rate (takes effect on next tick)
     * @param tickRate New tick rate in Hz
     * @return true if rate was updated
     */
    bool setTickRate(uint32_t tickRate);
    
    /**
     * @brief Get current tick rate configuration
     * @return Configured tick rate in Hz
     */
    uint32_t getTickRate() const { return config_.tickRate; }
    
    /**
     * @brief Enable or disable input validation
     * @param enabled Whether to validate inputs
     */
    void setInputValidation(bool enabled) { config_.enableInputValidation = enabled; }

private:
    // Core data
    boost::asio::io_context& ioContext_;
    World& world_;
    AOIManager& aoiManager_;
    Config config_;
    
    // Timing and scheduling
    std::unique_ptr<boost::asio::steady_timer> tickTimer_;
    std::chrono::steady_clock::time_point lastTickTime_;
    std::chrono::microseconds tickInterval_;
    
    // State management
    std::atomic<bool> running_{false};
    std::atomic<bool> paused_{false};
    
    // Input processing
    std::queue<PlayerInput> inputQueue_;
    std::unordered_map<uint32_t, uint32_t> lastProcessedSequence_; // playerId -> sequence
    mutable std::mutex inputMutex_;
    
    // Statistics
    mutable TickStats currentStats_;
    std::vector<std::chrono::microseconds> recentTickTimes_;
    mutable std::mutex statsMutex_;
    
    // Callbacks
    MessageSender messageSender_;
    TickCallback tickCallback_;
    
    // Core tick processing methods
    
    /**
     * @brief Execute a single game tick
     */
    void processTick();
    
    /**
     * @brief Schedule the next tick
     */
    void scheduleNextTick();
    
    /**
     * @brief Process queued player inputs
     * @return Number of inputs processed
     */
    size_t processInputs();
    
    /**
     * @brief Update world state (collisions, physics)
     */
    void updateWorldState();
    
    /**
     * @brief Calculate AOI deltas and generate network messages
     */
    void generateNetworkUpdates();
    
    // Input validation and processing
    
    /**
     * @brief Validate player input
     * @param input Input to validate
     * @return true if input is valid
     */
    bool validateInput(const PlayerInput& input);
    
    /**
     * @brief Apply player input to world
     * @param input Validated input to apply
     * @return true if input was applied successfully
     */
    bool applyPlayerInput(const PlayerInput& input);
    
    /**
     * @brief Check if input is too old to process
     * @param input Input to check
     * @return true if input is too old
     */
    bool isInputTooOld(const PlayerInput& input) const;
    
    /**
     * @brief Check for duplicate or out-of-order inputs
     * @param input Input to check
     * @return true if input should be processed
     */
    bool shouldProcessInput(const PlayerInput& input);
    
    // Network message generation
    
    /**
     * @brief Generate snapshot delta message for a player
     * @param playerId Player identifier
     * @param delta AOI delta information
     * @return Serialized message bytes
     */
    std::vector<uint8_t> generateSnapshotDelta(uint32_t playerId, const AOIDelta& delta);
    
    /**
     * @brief Send message to player if sender is configured
     * @param playerId Player identifier
     * @param message Message bytes
     */
    void sendMessageToPlayer(uint32_t playerId, const std::vector<uint8_t>& message);
    
    // Statistics and monitoring
    
    /**
     * @brief Update tick statistics
     * @param processingTime Time taken to process this tick
     */
    void updateStats(std::chrono::microseconds processingTime);
    
    /**
     * @brief Check if tick processing is on schedule
     * @param processingTime Time taken for this tick
     * @return true if on time
     */
    bool checkTickTiming(std::chrono::microseconds processingTime) const;
    
    // Utility methods
    
    /**
     * @brief Calculate tick interval from rate
     * @param tickRate Rate in Hz
     * @return Interval in microseconds
     */
    std::chrono::microseconds calculateTickInterval(uint32_t tickRate) const;
    
    /**
     * @brief Validate configuration parameters
     * @return true if configuration is valid
     */
    bool validateConfig() const;
    
    /**
     * @brief Log tick information for debugging
     * @param message Log message
     * @param level Log level (INFO, WARN, ERROR)
     */
    void logTick(const std::string& message, const std::string& level = "INFO") const;
};

} // namespace agar