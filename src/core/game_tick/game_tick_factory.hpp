/**
 * @file game_tick_factory.hpp
 * @brief Factory for creating game tick components with dependency injection
 * 
 * Provides factory methods for creating game tick components with proper
 * dependency injection and configuration management.
 */

#pragma once

#include "tick_scheduler.hpp"
#include "game_state_updater.hpp"
#include "event_processor.hpp"
#include "game_tick.hpp"
#include "../../include/agar_server/result.hpp"
#include "../../include/agar_server/di_container.hpp"
#include "../core/world/world.hpp"
#include "../spatial/aoi/aoi_manager.hpp"
#include <boost/asio.hpp>
#include <memory>

namespace agar {

/**
 * @brief Game tick system configuration
 */
struct GameTickSystemConfig {
    TickSchedulerConfig scheduler;
    EventProcessorConfig eventProcessor;
    GameStateUpdaterConfig gameStateUpdater;
    
    // System-wide settings
    bool enableErrorRecovery = true;
    bool enablePerformanceMonitoring = true;
    uint32_t maxRecoveryAttempts = 3;
    
    bool isValid() const {
        return scheduler.isValid() && 
               eventProcessor.isValid() && 
               gameStateUpdater.isValid() &&
               maxRecoveryAttempts > 0 && maxRecoveryAttempts <= 10;
    }
};

/**
 * @brief Interface for game tick system factory
 */
class IGameTickFactory {
public:
    virtual ~IGameTickFactory() = default;
    
    /**
     * @brief Create tick scheduler with dependency injection
     * @param ioContext Boost.Asio IO context
     * @param config Scheduler configuration
     * @return Result with scheduler instance or error
     */
    virtual Result<std::unique_ptr<ITickScheduler>, std::string> 
    createTickScheduler(boost::asio::io_context& ioContext, 
                       const TickSchedulerConfig& config) = 0;
    
    /**
     * @brief Create event processor with dependency injection
     * @param config Event processor configuration
     * @return Result with processor instance or error
     */
    virtual Result<std::unique_ptr<IEventProcessor>, std::string> 
    createEventProcessor(const EventProcessorConfig& config) = 0;
    
    /**
     * @brief Create game state updater with dependency injection
     * @param world World reference
     * @param config Updater configuration
     * @return Result with updater instance or error
     */
    virtual Result<std::unique_ptr<IGameStateUpdater>, std::string> 
    createGameStateUpdater(World& world, const GameStateUpdaterConfig& config) = 0;
    
    /**
     * @brief Create complete game tick orchestrator
     * @param ioContext Boost.Asio IO context
     * @param world World reference
     * @param aoiManager AOI manager reference
     * @param config System configuration
     * @return Result with orchestrator instance or error
     */
    virtual Result<std::unique_ptr<GameTickOrchestrator>, std::string> 
    createGameTickOrchestrator(boost::asio::io_context& ioContext,
                              World& world,
                              AOIManager& aoiManager,
                              const GameTickSystemConfig& config) = 0;
};

/**
 * @brief Game tick system factory implementation
 * 
 * Creates game tick components with proper dependency injection,
 * error handling, and configuration validation.
 */
class GameTickFactory : public IGameTickFactory {
public:
    /**
     * @brief Create game tick factory
     * @param container Dependency injection container
     */
    explicit GameTickFactory(std::shared_ptr<DIContainer> container = nullptr);
    
    ~GameTickFactory() override = default;
    
    // IGameTickFactory implementation
    Result<std::unique_ptr<ITickScheduler>, std::string> 
    createTickScheduler(boost::asio::io_context& ioContext, 
                       const TickSchedulerConfig& config) override;
    
    Result<std::unique_ptr<IEventProcessor>, std::string> 
    createEventProcessor(const EventProcessorConfig& config) override;
    
    Result<std::unique_ptr<IGameStateUpdater>, std::string> 
    createGameStateUpdater(World& world, const GameStateUpdaterConfig& config) override;
    
    Result<std::unique_ptr<GameTickOrchestrator>, std::string> 
    createGameTickOrchestrator(boost::asio::io_context& ioContext,
                              World& world,
                              AOIManager& aoiManager,
                              const GameTickSystemConfig& config) override;
    
    /**
     * @brief Register custom tick scheduler implementation
     * @param factory Factory function for creating schedulers
     */
    void registerTickSchedulerFactory(
        std::function<std::unique_ptr<ITickScheduler>(boost::asio::io_context&, const TickSchedulerConfig&)> factory);
    
    /**
     * @brief Register custom event processor implementation
     * @param factory Factory function for creating processors
     */
    void registerEventProcessorFactory(
        std::function<std::unique_ptr<IEventProcessor>(const EventProcessorConfig&)> factory);
    
    /**
     * @brief Register custom game state updater implementation
     * @param factory Factory function for creating updaters
     */
    void registerGameStateUpdaterFactory(
        std::function<std::unique_ptr<IGameStateUpdater>(World&, const GameStateUpdaterConfig&)> factory);

private:
    // Dependency injection
    std::shared_ptr<DIContainer> container_;
    
    // Custom factories
    std::function<std::unique_ptr<ITickScheduler>(boost::asio::io_context&, const TickSchedulerConfig&)> 
        tickSchedulerFactory_;
    std::function<std::unique_ptr<IEventProcessor>(const EventProcessorConfig&)> 
        eventProcessorFactory_;
    std::function<std::unique_ptr<IGameStateUpdater>(World&, const GameStateUpdaterConfig&)> 
        gameStateUpdaterFactory_;
    
    // Private methods
    
    /**
     * @brief Create default tick scheduler
     */
    std::unique_ptr<ITickScheduler> createDefaultTickScheduler(
        boost::asio::io_context& ioContext, const TickSchedulerConfig& config);
    
    /**
     * @brief Create default event processor
     */
    std::unique_ptr<IEventProcessor> createDefaultEventProcessor(
        const EventProcessorConfig& config);
    
    /**
     * @brief Create default game state updater
     */
    std::unique_ptr<IGameStateUpdater> createDefaultGameStateUpdater(
        World& world, const GameStateUpdaterConfig& config);
    
    /**
     * @brief Validate system configuration
     */
    Result<void, std::string> validateSystemConfig(const GameTickSystemConfig& config);
    
    /**
     * @brief Setup error recovery for components
     */
    void setupErrorRecovery(GameTickOrchestrator& orchestrator, 
                           const GameTickSystemConfig& config);
};

/**
 * @brief Game tick module for dependency injection registration
 */
class GameTickModule {
public:
    /**
     * @brief Register game tick components in DI container
     * @param container Dependency injection container
     * @param config System configuration
     * @return Result indicating success or error
     */
    static Result<void, std::string> registerComponents(
        std::shared_ptr<DIContainer> container,
        const GameTickSystemConfig& config = {});
    
    /**
     * @brief Create configured game tick system
     * @param container Dependency injection container
     * @param ioContext Boost.Asio IO context
     * @param world World reference
     * @param aoiManager AOI manager reference
     * @return Result with orchestrator instance or error
     */
    static Result<std::unique_ptr<GameTickOrchestrator>, std::string> 
    createGameTickSystem(std::shared_ptr<DIContainer> container,
                        boost::asio::io_context& ioContext,
                        World& world,
                        AOIManager& aoiManager);

private:
    /**
     * @brief Register tick scheduler in container
     */
    static void registerTickScheduler(std::shared_ptr<DIContainer> container,
                                     const TickSchedulerConfig& config);
    
    /**
     * @brief Register event processor in container
     */
    static void registerEventProcessor(std::shared_ptr<DIContainer> container,
                                      const EventProcessorConfig& config);
    
    /**
     * @brief Register game state updater in container
     */
    static void registerGameStateUpdater(std::shared_ptr<DIContainer> container,
                                        const GameStateUpdaterConfig& config);
};

/**
 * @brief Error recovery handler for game tick components
 */
class GameTickErrorRecovery {
public:
    using ErrorHandler = std::function<bool(const std::string& component, const std::string& error)>;
    
    /**
     * @brief Create error recovery handler
     * @param maxAttempts Maximum recovery attempts
     */
    explicit GameTickErrorRecovery(uint32_t maxAttempts = 3);
    
    /**
     * @brief Set custom error handler
     * @param handler Error handling function
     */
    void setErrorHandler(ErrorHandler handler) { errorHandler_ = handler; }
    
    /**
     * @brief Handle component error
     * @param component Component name
     * @param error Error message
     * @return true if recovery should be attempted
     */
    bool handleError(const std::string& component, const std::string& error);
    
    /**
     * @brief Reset error counts
     */
    void reset();
    
    /**
     * @brief Get error statistics
     */
    std::unordered_map<std::string, uint32_t> getErrorCounts() const;

private:
    uint32_t maxAttempts_;
    std::unordered_map<std::string, uint32_t> errorCounts_;
    ErrorHandler errorHandler_;
    mutable std::mutex errorMutex_;
};

} // namespace agar