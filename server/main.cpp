/**
 * @file main.cpp
 * @brief Main entry point for the agar-lite-server
 * 
 * This file contains the main function and server initialization logic.
 * Integrates all components: configuration, networking, world, AOI, and game tick.
 */

#include "../shared/server_config.hpp"
#include "../shared/world.hpp"
#include "../shared/aoi_manager.hpp"
#include "../shared/game_tick.hpp"
#include "../shared/network.hpp"
#include <iostream>
#include <memory>
#include <csignal>
#include <atomic>
#include <thread>
#include <chrono>
#include <boost/asio.hpp>

using namespace agar;

// Global server state for signal handling
std::atomic<bool> g_serverRunning{false};
std::unique_ptr<TCPServer> g_server;
std::unique_ptr<GameTick> g_gameTick;

/**
 * @brief Signal handler for graceful shutdown
 * @param signal Signal number
 */
void signalHandler(int signal) {
    std::cout << "\nReceived signal " << signal << ", shutting down gracefully..." << std::endl;
    
    g_serverRunning = false;
    
    // Stop game tick first
    if (g_gameTick) {
        g_gameTick->stop();
    }
    
    // Stop network server
    if (g_server) {
        g_server->stop();
    }
}

/**
 * @brief Setup signal handlers for graceful shutdown
 */
void setupSignalHandlers() {
    std::signal(SIGINT, signalHandler);   // Ctrl+C
    std::signal(SIGTERM, signalHandler);  // Termination request
    
#ifdef _WIN32
    // Windows-specific signals
    std::signal(SIGBREAK, signalHandler); // Ctrl+Break
#else
    // Unix-specific signals
    std::signal(SIGHUP, signalHandler);   // Hangup
    std::signal(SIGQUIT, signalHandler);  // Quit
#endif
}

/**
 * @brief Print server startup banner
 * @param config Server configuration
 */
void printBanner(const ServerConfig& config) {
    std::cout << "========================================" << std::endl;
    std::cout << "    Agar-lite Server v1.0.0" << std::endl;
    std::cout << "    High-performance multiplayer server" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    std::cout << config.getSummary() << std::endl;
}

/**
 * @brief Initialize and start the server
 * @param config Server configuration
 * @return Exit code (0 = success, non-zero = error)
 */
int runServer(const ServerConfig& config) {
    try {
        // Print startup information
        printBanner(config);
        
        // Create IO context for async operations
        boost::asio::io_context ioContext;
        
        // Initialize world
        std::cout << "Initializing game world..." << std::endl;
        World::Config worldConfig;
        worldConfig.width = config.world.width;
        worldConfig.height = config.world.height;
        worldConfig.pelletCount = config.world.pelletCount;
        worldConfig.pelletRadius = config.world.pelletRadius;
        worldConfig.pelletMass = config.world.pelletMass;
        worldConfig.playerStartRadius = config.world.playerStartRadius;
        worldConfig.playerStartMass = config.world.playerStartMass;
        worldConfig.playerMaxSpeed = config.world.playerMaxSpeed;
        worldConfig.massToRadiusRatio = config.world.massToRadiusRatio;
        worldConfig.speedDecayFactor = config.world.speedDecayFactor;
        
        auto world = std::make_unique<World>(worldConfig);
        
        // Initialize AOI manager
        std::cout << "Initializing AOI manager..." << std::endl;
        AOIManager::Config aoiConfig;
        aoiConfig.aoiRadius = config.aoi.aoiRadius;
        aoiConfig.maxEntitiesInAOI = config.aoi.maxEntitiesInAOI;
        aoiConfig.enableDeltaUpdates = config.aoi.enableDeltaUpdates;
        aoiConfig.enablePrediction = config.aoi.enablePrediction;
        
        auto aoiManager = std::make_unique<AOIManager>(*world, aoiConfig);
        
        // Initialize game tick system
        std::cout << "Initializing game tick system..." << std::endl;
        GameTick::Config tickConfig;
        tickConfig.tickRate = config.gameTick.tickRate;
        tickConfig.maxInputsPerTick = config.gameTick.maxInputsPerTick;
        tickConfig.maxInputAge = config.gameTick.maxInputAge;
        tickConfig.enableInputValidation = config.gameTick.enableInputValidation;
        tickConfig.enableTickStats = config.gameTick.enableTickStats;
        tickConfig.maxMovementSpeed = config.gameTick.maxMovementSpeed;
        tickConfig.inputBufferSize = config.gameTick.inputBufferSize;
        
        g_gameTick = std::make_unique<GameTick>(ioContext, *world, *aoiManager, tickConfig);
        
        // Initialize network server
        std::cout << "Initializing network server..." << std::endl;
        TCPServer::Config serverConfig;
        serverConfig.port = config.network.port;
        serverConfig.bindAddress = config.network.bindAddress;
        serverConfig.maxConnections = config.network.maxConnections;
        serverConfig.connectionTimeout = config.network.connectionTimeout;
        serverConfig.messageRateLimit = config.network.messageRateLimit;
        serverConfig.maxMessageSize = config.network.maxMessageSize;
        serverConfig.enableRateLimiting = config.security.enableRateLimiting;
        serverConfig.enableInputValidation = config.security.enableInputValidation;
        
        g_server = std::make_unique<TCPServer>(ioContext, *world, serverConfig);
        
        // Connect game tick to network server for message sending
        g_gameTick->setMessageSender([&](uint32_t playerId, const std::vector<uint8_t>& message) {
            g_server->sendMessageToPlayer(playerId, message);
        });
        
        // Connect network server to game tick for input processing
        g_server->setInputHandler([&](uint32_t playerId, uint32_t sequence, const Vec2& direction) {
            return g_gameTick->queuePlayerInput(playerId, sequence, direction);
        });
        
        // Set up tick statistics monitoring
        if (config.development.enableMetrics) {
            g_gameTick->setTickCallback([](const TickStats& stats) {
                if (stats.tickNumber % 100 == 0) { // Log every 100 ticks (5 seconds at 20Hz)
                    std::cout << "[METRICS] Tick " << stats.tickNumber 
                              << ", Processing: " << stats.processingTime.count() << "μs"
                              << ", Inputs: " << stats.inputsProcessed
                              << ", Players: " << stats.playersUpdated
                              << ", Messages: " << stats.messagesGenerated
                              << ", OnTime: " << (stats.onTime ? "Yes" : "No") << std::endl;
                }
            });
        }
        
        // Start server components
        std::cout << "Starting server components..." << std::endl;
        
        // Start network server
        if (!g_server->start()) {
            std::cerr << "Failed to start network server" << std::endl;
            return 1;
        }
        
        // Start game tick system
        if (!g_gameTick->start()) {
            std::cerr << "Failed to start game tick system" << std::endl;
            return 1;
        }
        
        g_serverRunning = true;
        
        std::cout << "Server started successfully!" << std::endl;
        std::cout << "Listening on " << config.network.bindAddress << ":" << config.network.port << std::endl;
        std::cout << "Press Ctrl+C to stop the server" << std::endl;
        std::cout << std::endl;
        
        // Run IO context in multiple threads for better performance
        std::vector<std::thread> ioThreads;
        uint32_t threadCount = config.performance.enableMultithreading ? 
                              std::max(1u, config.performance.workerThreads) : 1;
        
        std::cout << "Starting " << threadCount << " worker threads..." << std::endl;
        
        for (uint32_t i = 0; i < threadCount; ++i) {
            ioThreads.emplace_back([&ioContext]() {
                try {
                    ioContext.run();
                } catch (const std::exception& e) {
                    std::cerr << "IO thread exception: " << e.what() << std::endl;
                }
            });
        }
        
        // Main server monitoring loop
        auto lastStatsTime = std::chrono::steady_clock::now();
        uint64_t lastTickCount = 0;
        
        while (g_serverRunning) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            
            // Print periodic statistics
            if (config.development.enableMetrics) {
                auto now = std::chrono::steady_clock::now();
                auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - lastStatsTime);
                
                if (elapsed.count() >= 30) { // Every 30 seconds
                    auto currentTicks = g_gameTick->getTotalTicks();
                    auto ticksPerSecond = (currentTicks - lastTickCount) / elapsed.count();
                    auto avgTickTime = g_gameTick->getAverageTickTime();
                    auto inputQueueSize = g_gameTick->getInputQueueSize();
                    auto connectionCount = g_server->getConnectionCount();
                    
                    std::cout << "[STATUS] Connections: " << connectionCount
                              << ", Ticks/s: " << ticksPerSecond
                              << ", Avg Tick: " << avgTickTime.count() << "μs"
                              << ", Input Queue: " << inputQueueSize
                              << ", OnTime: " << (g_gameTick->isOnTime() ? "Yes" : "No") << std::endl;
                    
                    lastStatsTime = now;
                    lastTickCount = currentTicks;
                }
            }
        }
        
        std::cout << "Stopping server..." << std::endl;
        
        // Stop IO context
        ioContext.stop();
        
        // Wait for all threads to finish
        for (auto& thread : ioThreads) {
            if (thread.joinable()) {
                thread.join();
            }
        }
        
        std::cout << "Server stopped successfully" << std::endl;
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "Server error: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "Unknown server error occurred" << std::endl;
        return 1;
    }
}

/**
 * @brief Main entry point
 * @param argc Argument count
 * @param argv Argument values
 * @return Exit code
 */
int main(int argc, char* argv[]) {
    try {
        // Setup signal handlers for graceful shutdown
        setupSignalHandlers();
        
        // Parse command line and load configuration
        auto config = ConfigLoader::parseCommandLine(argc, argv);
        if (!config) {
            std::cerr << "Failed to load configuration" << std::endl;
            return 1;
        }
        
        // Validate configuration
        if (!config->validate()) {
            std::cerr << "Configuration validation failed" << std::endl;
            return 1;
        }
        
        // Run the server
        return runServer(*config);
        
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "Unknown fatal error occurred" << std::endl;
        return 1;
    }
}