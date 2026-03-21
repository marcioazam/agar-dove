/**
 * @file main.cpp
 * @brief Client entry point — argument parsing, version info, and launch.
 *
 * This is a thin launcher. All game logic lives in GameClient (game_client.hpp/cpp).
 * Responsibilities:
 *   1. Parse command-line arguments into ClientConfig
 *   2. Display --help / --version
 *   3. Validate config, create GameClient, run, and return exit code
 */

#include "game_client.hpp"

#include <iostream>
#include <string>
#include <cstdlib>
#include <memory>

namespace agar {

// Application version information
static constexpr const char* VERSION    = "1.0.0";
static constexpr const char* BUILD_DATE = __DATE__;

// ---------------------------------------------------------------------------
// Argument parsing
// ---------------------------------------------------------------------------

ClientConfig parseArguments(int argc, char* argv[]) {
    ClientConfig config;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        if (arg == "--help" || arg == "-h") {
            config.showHelp = true;
        } else if (arg == "--version" || arg == "-v") {
            config.showVersion = true;
        } else if (arg == "--verbose") {
            config.verbose = true;
        } else if (arg == "--host" && i + 1 < argc) {
            config.host = argv[++i];
        } else if (arg == "--port" && i + 1 < argc) {
            int port = std::atoi(argv[++i]);
            if (port > 0 && port <= 65535) {
                config.port = static_cast<uint16_t>(port);
            } else {
                std::cerr << "Error: Invalid port number: " << argv[i] << std::endl;
                config.showHelp = true;
            }
        } else if (arg == "--name" && i + 1 < argc) {
            config.playerName = argv[++i];
        } else if (arg.starts_with("--host=")) {
            config.host = arg.substr(7);
        } else if (arg.starts_with("--port=")) {
            int port = std::atoi(arg.substr(7).c_str());
            if (port > 0 && port <= 65535) {
                config.port = static_cast<uint16_t>(port);
            } else {
                std::cerr << "Error: Invalid port number in: " << arg << std::endl;
                config.showHelp = true;
            }
        } else if (arg.starts_with("--name=")) {
            config.playerName = arg.substr(7);
        } else {
            std::cerr << "Error: Unknown argument: " << arg << std::endl;
            config.showHelp = true;
        }
    }

    return config;
}

// ---------------------------------------------------------------------------
// Usage / version display
// ---------------------------------------------------------------------------

void showUsage(const char* programName) {
    std::cout << "Agar-lite Multiplayer Client v" << VERSION << "\n\n"
              << "Usage: " << programName << " [OPTIONS]\n\n"
              << "Options:\n"
              << "  --host <ip>       Server IP address (default: 127.0.0.1)\n"
              << "  --port <port>     Server port (default: 7777)\n"
              << "  --name <name>     Player name (default: Player)\n"
              << "  --verbose         Enable verbose logging\n"
              << "  --help, -h        Show this help message\n"
              << "  --version, -v     Show version information\n\n"
              << "Controls:\n"
              << "  Mouse: Control player direction\n"
              << "  ESC:   Quit game\n";
}

void showVersion() {
    std::cout << "Agar-lite Client v" << VERSION << "\n"
              << "Built on " << BUILD_DATE << "\n"
              << "Built with C++20, SDL2, and ASIO\n"
              << "Protocol version: 1\n";
}

// ---------------------------------------------------------------------------
// Application runner
// ---------------------------------------------------------------------------

ExitCode runApplication(const ClientConfig& config) {
    try {
        auto client = std::make_unique<GameClient>(config);

        if (!client->Initialize()) {
            std::cerr << "[ERROR] Failed to initialize game client" << std::endl;
            return ExitCode::InitializationFailed;
        }

        client->Run();
        client->Shutdown();

        return ExitCode::Success;

    } catch (const std::exception& e) {
        std::cerr << "[ERROR] Exception: " << e.what() << std::endl;
        return ExitCode::UnknownError;
    } catch (...) {
        std::cerr << "[ERROR] Unknown exception" << std::endl;
        return ExitCode::UnknownError;
    }
}

} // namespace agar

// ===========================================================================
// main()
// ===========================================================================

int main(int argc, char* argv[]) {
    using namespace agar;

    try {
        ClientConfig config = parseArguments(argc, argv);

        if (config.showHelp) {
            showUsage(argv[0]);
            return 0;
        }
        if (config.showVersion) {
            showVersion();
            return 0;
        }

        if (!config.isValid()) {
            std::cerr << "Error: " << config.getValidationError() << std::endl;
            std::cerr << "Use --help for usage information." << std::endl;
            return static_cast<int>(ExitCode::InvalidArguments);
        }

        if (config.verbose) {
            showVersion();
            std::cout << std::endl;
        }

        return static_cast<int>(runApplication(config));

    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return static_cast<int>(ExitCode::UnknownError);
    } catch (...) {
        std::cerr << "Fatal error: Unknown exception" << std::endl;
        return static_cast<int>(ExitCode::UnknownError);
    }
}