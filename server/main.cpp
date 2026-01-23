/**
 * @file main.cpp
 * @brief Main entry point for the agar-lite-server
 *
 * Production-ready server with:
 * - TLS/SSL encryption support
 * - Authentication and session management
 * - Request validation and anti-cheat
 * - Health check endpoints
 * - Structured logging
 * - Graceful shutdown
 */

#include "../src/config/server_config.hpp"
#include "../src/network/server/network_server.hpp"
#include "../include/agar_server/authentication.hpp"
#include "../include/agar_server/health_check.hpp"
#include "../include/agar_server/health_check_server.hpp"
#include "../include/agar_server/tls_config.hpp"
#include <iostream>
#include <memory>
#include <csignal>
#include <atomic>
#include <thread>
#include <chrono>
#include <boost/asio.hpp>
#include <filesystem>

using namespace agar;

// Global server state for signal handling
std::atomic<bool> g_serverRunning{false};
std::shared_ptr<NetworkServer> g_networkServer;
std::shared_ptr<HealthCheckHttpServer> g_healthServer;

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
        netConfig.reuse_address = true;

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
        g_networkServer = std::make_shared<NetworkServer>(ioContext, netConfig);

        // Set up game event handlers
        g_networkServer->setJoinRequestHandler([](uint32_t playerId, const std::string& playerName) {
            std::cout << "[GAME] Player joined: " << playerName << " (ID: " << playerId << ")" << std::endl;
        });

        g_networkServer->setDisconnectHandler([](uint32_t playerId) {
            std::cout << "[GAME] Player disconnected: " << playerId << std::endl;
        });

        g_networkServer->setInputHandler([](uint32_t playerId, const Input& input) {
            // Process player input (integrate with game tick system)
            // For now, just log in debug mode
        });

        // Start health check HTTP server
        std::cout << "[INIT] Starting health check server on port " << config.development.adminPort << "..." << std::endl;
        g_healthServer = std::make_shared<HealthCheckHttpServer>(
            ioContext,
            g_networkServer->getHealthCheckManager(),
            config.development.adminPort
        );

        auto healthResult = g_healthServer->start();
        if (healthResult.is_error()) {
            std::cerr << "[WARNING] Health check server failed to start: " << healthResult.error() << std::endl;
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

        // Run IO context in worker threads
        uint32_t threadCount = std::min(config.performance.workerThreads,
                                        std::thread::hardware_concurrency() * 2);
        threadCount = std::max(threadCount, 1u);

        std::vector<std::thread> ioThreads;
        std::cout << "[INIT] Starting " << threadCount << " worker threads..." << std::endl;

        for (uint32_t i = 0; i < threadCount; ++i) {
            ioThreads.emplace_back([&ioContext]() {
                try {
                    ioContext.run();
                } catch (const std::exception& e) {
                    std::cerr << "[ERROR] Worker thread exception: " << e.what() << std::endl;
                }
            });
        }

        // Main monitoring loop
        auto lastStatsTime = std::chrono::steady_clock::now();

        while (g_serverRunning) {
            std::this_thread::sleep_for(std::chrono::seconds(1));

            // Periodic health check and stats (every 30 seconds)
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - lastStatsTime);

            if (elapsed.count() >= 30) {
                auto stats = g_networkServer->getStats();
                auto health = g_networkServer->getHealth();

                std::cout << "[STATUS] Connections: " << stats.active_connections
                          << "/" << config.network.maxConnections
                          << " | Messages: " << stats.total_messages_received << " recv, "
                          << stats.total_messages_sent << " sent"
                          << " | Health: " << (health.status == HealthStatus::HEALTHY ? "OK" :
                                              health.status == HealthStatus::DEGRADED ? "DEGRADED" : "UNHEALTHY")
                          << std::endl;

                lastStatsTime = now;
            }
        }

        // Graceful shutdown
        std::cout << "\n[SHUTDOWN] Stopping server..." << std::endl;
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
 * @brief Main entry point
 */
int main(int argc, char* argv[]) {
    try {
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
