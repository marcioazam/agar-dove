/**
 * @file game_tick.hpp
 * @brief Game tick orchestrator using separated concerns
 * 
 * Orchestrates the game tick process using TickScheduler, GameStateUpdater,
 * and EventProcessor components with proper separation of concerns.
 */

#pragma once

#include "tick_scheduler.hpp"
#include "game_state_updater.hpp"
#include "event_processor.hpp"
#include "agar_server/result.hpp"
#include "spatial/aoi/aoi_manager.hpp"
#include "network/protocol/protocol.hpp"
#include <boost/asio.hpp>
#include <memory>
#include <functional>
#include <atomic>

namespace agar {

/**
 * @brief Combined tick statistics from all components
 */
struct CombinedTickStats {
    TickTimingStats timing;
    GameStateStats gameState;
    EventProcessingStats eventProcessing;
    size_t messagesGenerated = 0;
    
    void reset() {
        timing.reset();
        gameState.reset();
        eventProcessing.reset();
        messagesGenerated = 0;
    }
};

/**
 * @brief Refactored game tick orchestrator
 * 
 * Coordinates the game tick process using separated components:
 * - TickScheduler for timing management
 * - EventProcessor for input handling
 * - GameStateUpdater for world updates
 * - AOIManager for network message generation
 */
class GameTickOrchestrator {
public:
    using MessageSender = std::function<void(uint32_t playerId, const std::vector<uint8_t>&)>;
    using TickCallback = std::function<void(const CombinedTickStats&)>;
    
    /**
     * @brief Combined configuration for all components
     */
    struct Config {
        TickSchedulerConfig scheduler;
        EventProcessorConfig eventProcessor;
        GameStateUpdaterConfig gameStateUpdater;
        
        bool isValid() const {
            return scheduler.isValid() && 
                   eventProcessor.isValid() && 
                   gameStateUpdater.isValid();
        }
    };
    
    /**
     * @brief Create game tick orchestrator
     * @param ioContext Boost.Asio IO context
     * @param world Game world reference
     * @param aoiManager AOI manager reference
     * @param config Combined configuration
     */
    GameTickOrchestrator(boost::asio::io_context& ioContext,
                        World& world,
                        AOIManager& aoiManager,
                        const Config& config = {});
    
    ~GameTickOrchestrator();
    
    // Lifecycle management
    
    /**
     * @brief Start the game tick system
     * @return Result indicating success or error
     */
    Result<void, std::string> start();
    
    /**
     * @brief Stop the game tick system
     * @return Result indicating success or error
     */
    Result<void, std::string> stop();
    
    /**
     * @brief Check if system is running
     */
    bool isRunning() const;
    
    /**
     * @brief Pause/resume tick processing
     */
    void setPaused(bool paused);
    
    /**
     * @brief Check if paused
     */
    bool isPaused() const;
    
    // Input processing
    
    /**
     * @brief Queue player input for processing
     * @param playerId Player identifier
     * @param sequence Input sequence number
     * @param direction Movement direction
     * @return Result indicating success or error
     */
    Result<void, std::string> queuePlayerInput(uint32_t playerId, 
                                              uint32_t sequence, 
                                              const Vec2& direction);
    
    /**
     * @brief Clear all inputs for a player
     * @param playerId Player identifier
     * @return Result indicating success or error
     */
    Result<void, std::string> clearPlayerInputs(uint32_t playerId);
    
    // Callbacks and configuration
    
    /**
     * @brief Set message sender for network communication
     */
    void setMessageSender(MessageSender sender) { messageSender_ = sender; }
    
    /**
     * @brief Set tick callback for monitoring
     */
    void setTickCallback(TickCallback callback) { tickCallback_ = callback; }
    
    /**
     * @brief Update tick rate
     * @param tickRate New rate in Hz
     * @return Result indicating success or error
     */
    Result<void, std::string> setTickRate(uint32_t tickRate);
    
    // Statistics and monitoring
    
    /**
     * @brief Get combined statistics from all components
     */
    CombinedTickStats getCombinedStats() const;
    
    /**
     * @brief Get input queue size
     */
    size_t getInputQueueSize() const;
    
    /**
     * @brief Get actual tick rate
     */
    float getActualTickRate() const;

private:
    // Core components
    std::unique_ptr<ITickScheduler> tickScheduler_;
    std::unique_ptr<IEventProcessor> eventProcessor_;
    std::unique_ptr<IGameStateUpdater> gameStateUpdater_;
    
    // External dependencies
    World& world_;
    AOIManager& aoiManager_;
    
    // Configuration
    Config config_;
    
    // State
    std::atomic<bool> running_{false};
    
    // Statistics
    mutable CombinedTickStats currentStats_;
    mutable std::mutex statsMutex_;
    
    // Callbacks
    MessageSender messageSender_;
    TickCallback tickCallback_;
    
    // Private methods
    
    /**
     * @brief Execute a single game tick
     */
    void executeTick();
    
    /**
     * @brief Process player inputs for this tick
     * @return Number of inputs processed
     */
    size_t processInputs();
    
    /**
     * @brief Update game state for this tick
     * @param deltaTime Time elapsed since last tick
     * @return Game state update statistics
     */
    GameStateStats updateGameState(float deltaTime);
    
    /**
     * @brief Generate and send network messages
     * @return Number of messages generated
     */
    size_t generateNetworkMessages();
    
    /**
     * @brief Create snapshot delta message for a player
     * @param playerId Player identifier
     * @param delta AOI delta information
     * @return Serialized message or empty vector on error
     */
    std::vector<uint8_t> createSnapshotMessage(uint32_t playerId, const AOIDelta& delta);
    
    /**
     * @brief Send message to player if sender is configured
     * @param playerId Player identifier
     * @param message Message bytes
     */
    void sendMessageToPlayer(uint32_t playerId, const std::vector<uint8_t>& message);
    
    /**
     * @brief Update combined statistics
     */
    void updateCombinedStats();
    
    /**
     * @brief Calculate delta time for this tick
     * @return Delta time in seconds
     */
    float calculateDeltaTime() const;
    
    /**
     * @brief Validate configuration
     * @return true if configuration is valid
     */
    bool validateConfig() const;
};

} // namespace agar