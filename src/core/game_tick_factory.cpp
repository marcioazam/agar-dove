/**
 * @file game_tick_factory.cpp
 * @brief Implementation of game tick factory with dependency injection
 */

#include "game_tick_factory.hpp"
#include <iostream>
#include <unordered_map>

namespace agar {

GameTickFactory::GameTickFactory(std::shared_ptr<DIContainer> container)
    : container_(container)
{
    // Set default factories
    tickSchedulerFactory_ = [this](boost::asio::io_context& ioContext, const TickSchedulerConfig& config) {
        return createDefaultTickScheduler(ioContext, config);
    };
    
    eventProcessorFactory_ = [this](const EventProcessorConfig& config) {
        return createDefaultEventProcessor(config);
    };
    
    gameStateUpdaterFactory_ = [this](World& world, const GameStateUpdaterConfig& config) {
        return createDefaultGameStateUpdater(world, config);
    };
}

Result<std::unique_ptr<ITickScheduler>, std::string> 
GameTickFactory::createTickScheduler(boost::asio::io_context& ioContext, 
                                    const TickSchedulerConfig& config) {
    if (!config.isValid()) {
        return Result<std::unique_ptr<ITickScheduler>, std::string>::failure(
            "Invalid tick scheduler configuration");
    }
    
    try {
        auto scheduler = tickSchedulerFactory_(ioContext, config);
        if (!scheduler) {
            return Result<std::unique_ptr<ITickScheduler>, std::string>::failure(
                "Failed to create tick scheduler");
        }
        
        return Result<std::unique_ptr<ITickScheduler>, std::string>::success(std::move(scheduler));
        
    } catch (const std::exception& e) {
        return Result<std::unique_ptr<ITickScheduler>, std::string>::failure(
            "Exception creating tick scheduler: " + std::string(e.what()));
    }
}

Result<std::unique_ptr<IEventProcessor>, std::string> 
GameTickFactory::createEventProcessor(const EventProcessorConfig& config) {
    if (!config.isValid()) {
        return Result<std::unique_ptr<IEventProcessor>, std::string>::failure(
            "Invalid event processor configuration");
    }
    
    try {
        auto processor = eventProcessorFactory_(config);
        if (!processor) {
            return Result<std::unique_ptr<IEventProcessor>, std::string>::failure(
                "Failed to create event processor");
        }
        
        return Result<std::unique_ptr<IEventProcessor>, std::string>::success(std::move(processor));
        
    } catch (const std::exception& e) {
        return Result<std::unique_ptr<IEventProcessor>, std::string>::failure(
            "Exception creating event processor: " + std::string(e.what()));
    }
}

Result<std::unique_ptr<IGameStateUpdater>, std::string> 
GameTickFactory::createGameStateUpdater(World& world, const GameStateUpdaterConfig& config) {
    if (!config.isValid()) {
        return Result<std::unique_ptr<IGameStateUpdater>, std::string>::failure(
            "Invalid game state updater configuration");
    }
    
    try {
        auto updater = gameStateUpdaterFactory_(world, config);
        if (!updater) {
            return Result<std::unique_ptr<IGameStateUpdater>, std::string>::failure(
                "Failed to create game state updater");
        }
        
        return Result<std::unique_ptr<IGameStateUpdater>, std::string>::success(std::move(updater));
        
    } catch (const std::exception& e) {
        return Result<std::unique_ptr<IGameStateUpdater>, std::string>::failure(
            "Exception creating game state updater: " + std::string(e.what()));
    }
}

Result<std::unique_ptr<GameTickOrchestrator>, std::string> 
GameTickFactory::createGameTickOrchestrator(boost::asio::io_context& ioContext,
                                           World& world,
                                           AOIManager& aoiManager,
                                           const GameTickSystemConfig& config) {
    // Validate system configuration
    auto configValidation = validateSystemConfig(config);
    if (!configValidation.isSuccess()) {
        return Result<std::unique_ptr<GameTickOrchestrator>, std::string>::failure(
            configValidation.getError());
    }
    
    try {
        // Create orchestrator configuration
        GameTickOrchestrator::Config orchestratorConfig;
        orchestratorConfig.scheduler = config.scheduler;
        orchestratorConfig.eventProcessor = config.eventProcessor;
        orchestratorConfig.gameStateUpdater = config.gameStateUpdater;
        
        // Create orchestrator
        auto orchestrator = std::make_unique<GameTickOrchestrator>(
            ioContext, world, aoiManager, orchestratorConfig);
        
        // Setup error recovery if enabled
        if (config.enableErrorRecovery) {
            setupErrorRecovery(*orchestrator, config);
        }
        
        return Result<std::unique_ptr<GameTickOrchestrator>, std::string>::success(
            std::move(orchestrator));
        
    } catch (const std::exception& e) {
        return Result<std::unique_ptr<GameTickOrchestrator>, std::string>::failure(
            "Exception creating game tick orchestrator: " + std::string(e.what()));
    }
}

void GameTickFactory::registerTickSchedulerFactory(
    std::function<std::unique_ptr<ITickScheduler>(boost::asio::io_context&, const TickSchedulerConfig&)> factory) {
    tickSchedulerFactory_ = factory;
}

void GameTickFactory::registerEventProcessorFactory(
    std::function<std::unique_ptr<IEventProcessor>(const EventProcessorConfig&)> factory) {
    eventProcessorFactory_ = factory;
}

void GameTickFactory::registerGameStateUpdaterFactory(
    std::function<std::unique_ptr<IGameStateUpdater>(World&, const GameStateUpdaterConfig&)> factory) {
    gameStateUpdaterFactory_ = factory;
}

std::unique_ptr<ITickScheduler> GameTickFactory::createDefaultTickScheduler(
    boost::asio::io_context& ioContext, const TickSchedulerConfig& config) {
    return std::make_unique<TickScheduler>(ioContext, config);
}

std::unique_ptr<IEventProcessor> GameTickFactory::createDefaultEventProcessor(
    const EventProcessorConfig& config) {
    return std::make_unique<EventProcessor>(config);
}

std::unique_ptr<IGameStateUpdater> GameTickFactory::createDefaultGameStateUpdater(
    World& world, const GameStateUpdaterConfig& config) {
    return std::make_unique<GameStateUpdater>(world, config);
}

Result<void, std::string> GameTickFactory::validateSystemConfig(const GameTickSystemConfig& config) {
    if (!config.isValid()) {
        return Result<void, std::string>::failure("Invalid system configuration");
    }
    
    // Additional validation logic
    if (config.scheduler.tickRate == 0) {
        return Result<void, std::string>::failure("Tick rate must be greater than 0");
    }
    
    if (config.eventProcessor.maxInputsPerTick == 0) {
        return Result<void, std::string>::failure("Max inputs per tick must be greater than 0");
    }
    
    if (config.gameStateUpdater.maxMovementSpeed <= 0.0f) {
        return Result<void, std::string>::failure("Max movement speed must be positive");
    }
    
    return Result<void, std::string>::success();
}

void GameTickFactory::setupErrorRecovery(GameTickOrchestrator& orchestrator, 
                                        const GameTickSystemConfig& config) {
    // Setup error recovery mechanisms
    // This would typically involve setting up error handlers and recovery strategies
    // For now, we'll just log that error recovery is enabled
    std::cout << "Error recovery enabled with max attempts: " << config.maxRecoveryAttempts << std::endl;
}

// GameTickModule implementation

Result<void, std::string> GameTickModule::registerComponents(
    std::shared_ptr<DIContainer> container,
    const GameTickSystemConfig& config) {
    
    if (!container) {
        return Result<void, std::string>::failure("DI container is null");
    }
    
    if (!config.isValid()) {
        return Result<void, std::string>::failure("Invalid system configuration");
    }
    
    try {
        // Register factory
        container->registerSingleton<IGameTickFactory>(
            []() { return std::make_unique<GameTickFactory>(); });
        
        // Register individual components
        registerTickScheduler(container, config.scheduler);
        registerEventProcessor(container, config.eventProcessor);
        registerGameStateUpdater(container, config.gameStateUpdater);
        
        return Result<void, std::string>::success();
        
    } catch (const std::exception& e) {
        return Result<void, std::string>::failure(
            "Exception registering components: " + std::string(e.what()));
    }
}

Result<std::unique_ptr<GameTickOrchestrator>, std::string> 
GameTickModule::createGameTickSystem(std::shared_ptr<DIContainer> container,
                                    boost::asio::io_context& ioContext,
                                    World& world,
                                    AOIManager& aoiManager) {
    
    if (!container) {
        return Result<std::unique_ptr<GameTickOrchestrator>, std::string>::failure(
            "DI container is null");
    }
    
    try {
        // Get factory from container
        auto factory = container->resolve<IGameTickFactory>();
        if (!factory) {
            return Result<std::unique_ptr<GameTickOrchestrator>, std::string>::failure(
                "Failed to resolve game tick factory from DI container");
        }
        
        // Create system with default configuration
        GameTickSystemConfig config;
        return factory->createGameTickOrchestrator(ioContext, world, aoiManager, config);
        
    } catch (const std::exception& e) {
        return Result<std::unique_ptr<GameTickOrchestrator>, std::string>::failure(
            "Exception creating game tick system: " + std::string(e.what()));
    }
}

void GameTickModule::registerTickScheduler(std::shared_ptr<DIContainer> container,
                                          const TickSchedulerConfig& config) {
    container->registerTransient<ITickScheduler>(
        [config](boost::asio::io_context& ioContext) {
            return std::make_unique<TickScheduler>(ioContext, config);
        });
}

void GameTickModule::registerEventProcessor(std::shared_ptr<DIContainer> container,
                                           const EventProcessorConfig& config) {
    container->registerTransient<IEventProcessor>(
        [config]() {
            return std::make_unique<EventProcessor>(config);
        });
}

void GameTickModule::registerGameStateUpdater(std::shared_ptr<DIContainer> container,
                                             const GameStateUpdaterConfig& config) {
    container->registerTransient<IGameStateUpdater>(
        [config](World& world) {
            return std::make_unique<GameStateUpdater>(world, config);
        });
}

// GameTickErrorRecovery implementation

GameTickErrorRecovery::GameTickErrorRecovery(uint32_t maxAttempts)
    : maxAttempts_(maxAttempts) {
    
    // Set default error handler
    errorHandler_ = [](const std::string& component, const std::string& error) {
        std::cerr << "Game tick error in " << component << ": " << error << std::endl;
        return true; // Always attempt recovery by default
    };
}

bool GameTickErrorRecovery::handleError(const std::string& component, const std::string& error) {
    std::lock_guard<std::mutex> lock(errorMutex_);
    
    // Increment error count for component
    errorCounts_[component]++;
    
    // Check if we've exceeded max attempts
    if (errorCounts_[component] > maxAttempts_) {
        return false; // No more recovery attempts
    }
    
    // Call custom error handler
    return errorHandler_(component, error);
}

void GameTickErrorRecovery::reset() {
    std::lock_guard<std::mutex> lock(errorMutex_);
    errorCounts_.clear();
}

std::unordered_map<std::string, uint32_t> GameTickErrorRecovery::getErrorCounts() const {
    std::lock_guard<std::mutex> lock(errorMutex_);
    return errorCounts_;
}

} // namespace agar