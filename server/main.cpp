/**
 * @file main.cpp
 * @brief Server entry point — config, networking, game loop, shutdown.
 *
 * Production-ready server with:
 * - TLS/SSL encryption support
 * - Authentication and session management
 * - Request validation and anti-cheat
 * - Health check endpoints
 * - Structured logging
 * - Graceful shutdown
 *
 * Game logic is in GameState (src/core/game_state.hpp).
 */

#include "config/server_config.hpp"
#include "network/server/network_server.hpp"
#include "agar_server/authentication.hpp"
#include "agar_server/health_check.hpp"
#include "agar_server/health_check_server.hpp"
#include "agar_server/tls_config.hpp"
#include "network/protocol/protocol.hpp"
#include "core/game_state.hpp"
#include <iostream>
#include <memory>
#include <csignal>
#include <atomic>
#include <thread>
#include <chrono>
#include <boost/asio.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <filesystem>
#include <cstring>
#include <cmath>

using namespace agar;

// Global server state for signal handling
std::atomic<bool> g_serverRunning{false};
std::shared_ptr<NetworkServer> g_networkServer;
std::shared_ptr<HealthCheckServer> g_healthServer;
std::shared_ptr<GameState> g_gameState;

/**
 * @brief Signal handler for graceful shutdown
 */
void signalHandler(int signal) {
    std::cout << "\n[SHUTDOWN] Received signal " << signal << ", initiating graceful shutdown..." << std::endl;
    g_serverRunning = false;

    if (g_networkServer) {
        g_networkServer->stop();
    }

    if (g_healthServer) {
        g_healthServer->stop();
    }
}

/**
 * @brief Setup signal handlers for graceful shutdown
 */
void setupSignalHandlers() {
    std::signal(SIGINT, signalHandler);   // Ctrl+C
    std::signal(SIGTERM, signalHandler);  // Termination request

#ifdef _WIN32
    std::signal(SIGBREAK, signalHandler); // Ctrl+Break on Windows
#else
    std::signal(SIGHUP, signalHandler);   // Hangup
    std::signal(SIGQUIT, signalHandler);  // Quit
#endif
}

/**
 * @brief Print server startup banner
 */
void printBanner(const ServerConfig& config, bool tlsEnabled) {
    std::cout << "\n";
    std::cout << "╔══════════════════════════════════════════════════════════════╗\n";
    std::cout << "║           Agar-lite Server v1.0.0                            ║\n";
    std::cout << "║           High-performance multiplayer game server           ║\n";
    std::cout << "╠══════════════════════════════════════════════════════════════╣\n";
    std::cout << "║  Network:                                                    ║\n";
    std::cout << "║    Address:    " << config.network.bindAddress << ":" << config.network.port << std::endl;
    std::cout << "║    Max Conn:   " << config.network.maxConnections << std::endl;
    std::cout << "║    TLS:        " << (tlsEnabled ? "ENABLED" : "DISABLED") << std::endl;
    std::cout << "║  World:                                                      ║\n";
    std::cout << "║    Size:       " << config.world.width << "x" << config.world.height << std::endl;
    std::cout << "║    Pellets:    " << config.world.pelletCount << std::endl;
    std::cout << "║  Security:                                                   ║\n";
    std::cout << "║    Rate Limit: " << (config.security.enableRateLimiting ? "ENABLED" : "DISABLED") << std::endl;
    std::cout << "║    Anti-cheat: " << (config.security.enableAntiCheat ? "ENABLED" : "DISABLED") << std::endl;
    std::cout << "╚══════════════════════════════════════════════════════════════╝\n";
    std::cout << "\n";
}

/**
 * @brief Initialize and start the server
 */
int runServer(const ServerConfig& config) {
    try {
        // Create IO context for async operations
        boost::asio::io_context ioContext;

        // Configure network server
        NetworkServerConfig netConfig;
        netConfig.port = config.network.port;
        netConfig.bind_address = config.network.bindAddress;
        netConfig.max_connections = config.network.maxConnections;
        netConfig.reuse_address = false;  // Disabled to prevent multiple processes on same port

        // Configure rate limiting
        netConfig.rate_limit_config.maxMessagesPerSecond = config.network.messageRateLimit;
        netConfig.rate_limit_config.maxBytesPerSecond = config.network.maxMessageSize * config.network.messageRateLimit;
        netConfig.rate_limit_config.burstAllowance = 10;

        // Configure TLS if enabled
        bool tlsEnabled = false;
#ifdef AGAR_TLS_ENABLED
        if (config.network.enableEncryption) {
            // Look for certificates in standard locations
            std::vector<std::pair<std::string, std::string>> certPaths = {
                {"certs/server-cert.pem", "certs/server-key.pem"},
                {"certs/prod-cert.pem", "certs/prod-key.pem"},
                {"certs/dev-cert.pem", "certs/dev-key.pem"},
                {"/etc/agar-lite/cert.pem", "/etc/agar-lite/key.pem"}
            };

            for (const auto& [cert, key] : certPaths) {
                if (std::filesystem::exists(cert) && std::filesystem::exists(key)) {
                    netConfig.tls_config = TlsConfig::createDefault(cert, key);
                    netConfig.enable_tls = true;
                    tlsEnabled = true;
                    std::cout << "[TLS] Using certificates: " << cert << std::endl;
                    break;
                }
            }

            if (!tlsEnabled) {
                std::cerr << "[WARNING] TLS enabled but no certificates found. Running without encryption.\n";
                std::cerr << "[WARNING] Place certificates in certs/ directory for TLS support.\n";
            }
        }
#endif

        // Print banner
        printBanner(config, tlsEnabled);

        // Create network server
        std::cout << "[INIT] Creating network server..." << std::endl;
        std::cerr << "[DEBUG] io_context address in main: " << &ioContext << std::endl;
        g_networkServer = std::make_shared<NetworkServer>(ioContext, netConfig);

        // Create game state
        g_gameState = std::make_shared<GameState>(
            static_cast<uint16_t>(config.world.width),
            static_cast<uint16_t>(config.world.height)
        );

        // Set up game event handlers
        g_networkServer->setJoinRequestHandler([](uint32_t playerId, const std::string& playerName) {
            std::cout << "[GAME] Player joined: " << playerName << " (ID: " << playerId << ")" << std::endl;
            if (g_gameState) {
                g_gameState->addPlayer(playerId, playerName);
            }
        });

        g_networkServer->setDisconnectHandler([](uint32_t playerId) {
            std::cout << "[GAME] Player disconnected: " << playerId << std::endl;
            if (g_gameState) {
                g_gameState->removePlayer(playerId);
            }
        });

        g_networkServer->setInputHandler([](uint32_t playerId, const Input& input) {
            // Process player input - update their target direction
            if (g_gameState) {
                g_gameState->updatePlayerInput(playerId, input.deltaX, input.deltaY);
            }
        });

        // Start health check HTTP server
        std::cout << "[INIT] Starting health check server on port " << config.development.adminPort << "..." << std::endl;
        HealthCheckServerConfig healthConfig;
        healthConfig.port = config.development.adminPort;
        g_healthServer = std::make_shared<HealthCheckServer>(
            g_networkServer->getHealthCheckManager(),
            healthConfig
        );

        bool healthStarted = g_healthServer->start();
        if (!healthStarted) {
            std::cerr << "[WARNING] Health check server failed to start" << std::endl;
        }

        // Start network server
        std::cout << "[INIT] Starting network server..." << std::endl;
        ServerConfig serverCfg; // Placeholder for interface requirement
        auto startResult = g_networkServer->start(serverCfg);
        if (startResult.is_error()) {
            std::cerr << "[ERROR] Failed to start network server: " << startResult.error() << std::endl;
            return 1;
        }

        g_serverRunning = true;

        std::cout << "\n[SERVER] Ready! Listening on " << config.network.bindAddress
                  << ":" << config.network.port << std::endl;
        std::cout << "[SERVER] Health check: http://localhost:" << config.development.adminPort << "/health" << std::endl;
        std::cout << "[SERVER] Press Ctrl+C to stop\n" << std::endl;

        // Create work guard to keep io_context alive
        auto workGuard = boost::asio::make_work_guard(ioContext);

        // Run IO context in worker threads
        uint32_t threadCount = std::min(config.performance.workerThreads,
                                        std::thread::hardware_concurrency() * 2);
        threadCount = std::max(threadCount, 1u);

        std::vector<std::thread> ioThreads;
        std::cout << "[INIT] Starting " << threadCount << " worker threads..." << std::endl;

        for (uint32_t i = 0; i < threadCount; ++i) {
            ioThreads.emplace_back([&ioContext, i]() {
                std::cerr << "[DEBUG] Worker thread " << i << " starting io_context.run()" << std::endl;
                try {
                    ioContext.run();
                    std::cerr << "[DEBUG] Worker thread " << i << " finished" << std::endl;
                } catch (const std::exception& e) {
                    std::cerr << "[ERROR] Worker thread " << i << " exception: " << e.what() << std::endl;
                }
            });
        }

        // Game loop configuration
        const float TICK_RATE = 20.0f;  // 20 Hz game tick
        const auto TICK_INTERVAL = std::chrono::milliseconds(static_cast<int>(1000.0f / TICK_RATE));

        // Start game loop thread
        std::thread gameLoopThread([&config, TICK_INTERVAL, TICK_RATE]() {
            std::cout << "[GAME] Game loop started at " << TICK_RATE << " Hz" << std::endl;

            auto lastTickTime = std::chrono::steady_clock::now();

            while (g_serverRunning) {
                auto tickStart = std::chrono::steady_clock::now();

                // Calculate delta time
                auto deltaTime = std::chrono::duration<float>(tickStart - lastTickTime).count();
                lastTickTime = tickStart;

                // Update game state
                if (g_gameState) {
                    g_gameState->tick(deltaTime);

                    // Broadcast snapshots to all active players
                    auto playerIds = g_gameState->getActivePlayerIds();
                    for (uint32_t playerId : playerIds) {
                        auto snapshotData = g_gameState->buildSnapshotForPlayer(playerId);

                        // Send snapshot with entities to this player
                        auto result = g_networkServer->send_snapshot_delta(
                            playerId,
                            snapshotData.delta,
                            snapshotData.addedEntities,
                            snapshotData.removedIds,
                            snapshotData.updatedEntities);

                        if (result.is_error()) {
                            // Don't spam errors, just skip this tick for this player
                        }
                    }
                }

                // Sleep until next tick
                auto tickEnd = std::chrono::steady_clock::now();
                auto tickDuration = tickEnd - tickStart;
                if (tickDuration < TICK_INTERVAL) {
                    std::this_thread::sleep_for(TICK_INTERVAL - tickDuration);
                }
            }

            std::cout << "[GAME] Game loop stopped" << std::endl;
        });

        // Main monitoring loop
        auto lastStatsTime = std::chrono::steady_clock::now();

        while (g_serverRunning) {
            std::this_thread::sleep_for(std::chrono::seconds(1));

            // Print connection status periodically (every 1 second for debugging)
            auto stats = g_networkServer->getStats();
            std::cout << "\r[STATUS] Connections: " << stats.active_connections
                      << "/" << config.network.maxConnections << std::flush;

            // Periodic health check and detailed stats (every 30 seconds)
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - lastStatsTime);

            if (elapsed.count() >= 30) {
                auto health = g_networkServer->getHealth();

                std::cout << std::endl << "[STATUS] Connections: " << stats.active_connections
                          << "/" << config.network.maxConnections
                          << " | Messages: " << stats.total_messages_received << " recv, "
                          << stats.total_messages_sent << " sent"
                          << " | Tick: " << (g_gameState ? g_gameState->getServerTick() : 0)
                          << " | Health: " << (health.overall_status == HealthStatus::HEALTHY ? "OK" :
                                              health.overall_status == HealthStatus::DEGRADED ? "DEGRADED" : "UNHEALTHY")
                          << std::endl;

                lastStatsTime = now;
            }
        }

        // Wait for game loop thread to finish
        if (gameLoopThread.joinable()) {
            gameLoopThread.join();
        }

        // Graceful shutdown
        std::cout << "\n[SHUTDOWN] Stopping server..." << std::endl;
        workGuard.reset();  // Allow io_context to finish when no more work
        ioContext.stop();

        for (auto& thread : ioThreads) {
            if (thread.joinable()) {
                thread.join();
            }
        }

        std::cout << "[SHUTDOWN] Server stopped successfully." << std::endl;
        return 0;

    } catch (const std::exception& e) {
        std::cerr << "[FATAL] Server error: " << e.what() << std::endl;
        return 1;
    }
}

/**
 * @brief Perform health check against running server
 *
 * Connects to the health check endpoint and verifies server is healthy.
 * Used by container orchestration (Docker, Kubernetes) health probes.
 *
 * @param host Health check host (default: 127.0.0.1)
 * @param port Health check port (default: 8081)
 * @return true if server is healthy, false otherwise
 */
bool performHealthCheck(const std::string& host = "127.0.0.1", uint16_t port = 8081) {
    try {
        boost::asio::io_context ioContext;
        boost::asio::ip::tcp::socket socket(ioContext);
        boost::asio::ip::tcp::resolver resolver(ioContext);

        // Resolve and connect with timeout
        auto endpoints = resolver.resolve(host, std::to_string(port));

        // Set connection timeout
        boost::asio::steady_timer timer(ioContext);
        timer.expires_after(std::chrono::seconds(5));

        bool connected = false;
        bool timedOut = false;

        // Async connect with timeout
        socket.async_connect(*endpoints.begin(), [&](const boost::system::error_code& ec) {
            if (!ec) {
                connected = true;
            }
            timer.cancel();
        });

        timer.async_wait([&](const boost::system::error_code& ec) {
            if (ec != boost::asio::error::operation_aborted) {
                timedOut = true;
                socket.close();
            }
        });

        ioContext.run();

        if (timedOut || !connected) {
            std::cerr << "[HEALTH] Connection timeout or failed" << std::endl;
            return false;
        }

        // Send HTTP GET request for health endpoint
        std::string request = "GET /health/live HTTP/1.1\r\n"
                              "Host: " + host + ":" + std::to_string(port) + "\r\n"
                              "Connection: close\r\n\r\n";

        boost::asio::write(socket, boost::asio::buffer(request));

        // Read response
        boost::asio::streambuf response;
        boost::system::error_code ec;
        boost::asio::read_until(socket, response, "\r\n", ec);

        if (ec && ec != boost::asio::error::eof) {
            std::cerr << "[HEALTH] Read error: " << ec.message() << std::endl;
            return false;
        }

        // Parse HTTP status line
        std::istream responseStream(&response);
        std::string httpVersion;
        unsigned int statusCode;
        responseStream >> httpVersion >> statusCode;

        socket.close();

        // HTTP 200 = healthy
        bool isHealthy = (statusCode == 200);

        if (isHealthy) {
            std::cout << "[HEALTH] Server is healthy (HTTP " << statusCode << ")" << std::endl;
        } else {
            std::cerr << "[HEALTH] Server unhealthy (HTTP " << statusCode << ")" << std::endl;
        }

        return isHealthy;

    } catch (const std::exception& e) {
        std::cerr << "[HEALTH] Health check failed: " << e.what() << std::endl;
        return false;
    }
}

/**
 * @brief Print health check usage information
 */
void printHealthCheckHelp() {
    std::cout << "Health Check Mode:" << std::endl;
    std::cout << "  --health-check           Check if server is healthy (exit 0=healthy, 1=unhealthy)" << std::endl;
    std::cout << "  --health-host HOST       Health check host (default: 127.0.0.1)" << std::endl;
    std::cout << "  --health-port PORT       Health check port (default: 8081)" << std::endl;
    std::cout << std::endl;
}

/**
 * @brief Main entry point
 */
int main(int argc, char* argv[]) {
    try {
        // Check for health check mode BEFORE normal argument parsing
        // This allows the server binary to be used as a health check probe
        for (int i = 1; i < argc; ++i) {
            if (std::strcmp(argv[i], "--health-check") == 0) {
                std::string healthHost = "127.0.0.1";
                uint16_t healthPort = 8081;

                // Parse optional health check parameters
                for (int j = i + 1; j < argc; ++j) {
                    if (std::strcmp(argv[j], "--health-host") == 0 && j + 1 < argc) {
                        healthHost = argv[j + 1];
                        ++j;
                    } else if (std::strcmp(argv[j], "--health-port") == 0 && j + 1 < argc) {
                        try {
                            healthPort = static_cast<uint16_t>(std::stoi(argv[j + 1]));
                        } catch (...) {
                            std::cerr << "[ERROR] Invalid health port" << std::endl;
                            return 1;
                        }
                        ++j;
                    }
                }

                return performHealthCheck(healthHost, healthPort) ? 0 : 1;
            }
        }

        // Setup signal handlers
        setupSignalHandlers();

        // Parse configuration
        auto config = ConfigLoader::parseCommandLine(argc, argv);
        if (!config) {
            // parseCommandLine prints help or errors as needed
            return 1;
        }

        // Validate configuration
        if (!config->validate()) {
            std::cerr << "[ERROR] Configuration validation failed" << std::endl;
            return 1;
        }

        // Run the server
        return runServer(*config);

    } catch (const std::exception& e) {
        std::cerr << "[FATAL] Startup error: " << e.what() << std::endl;
        return 1;
    }
}
