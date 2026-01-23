#include <iostream>
#include <string>
#include <cstdlib>
#include <memory>
#include <exception>
#include <chrono>
#include <algorithm>

#ifdef _WIN32
    #include <windows.h>
#else
    #include <unistd.h>
#endif

// Temporarily comment out shared headers to fix compilation
#include "../shared/protocol.hpp"
#include "../shared/math.hpp"

// Include component headers
#include "render.hpp"
#include "performance.hpp"
#include "error-handling.hpp"
#include "net.hpp"
#include "input.hpp"
#include "game-state.hpp"

namespace agar {

// Application version information
static constexpr const char* VERSION = "1.0.0";
static constexpr const char* BUILD_DATE = __DATE__;

// Exit codes for different error conditions
enum class ExitCode : int {
    Success = 0,
    InvalidArguments = 1,
    InitializationFailed = 2,
    NetworkError = 3,
    RenderError = 4,
    UnknownError = 99
};

// Command line argument structure
struct ClientConfig {
    std::string host = "127.0.0.1";
    uint16_t port = 7777;
    std::string playerName = "Player";
    bool showHelp = false;
    bool showVersion = false;
    bool verbose = false;
    
    // Validation
    bool isValid() const {
        return !host.empty() && 
               port > 0 && port <= 65535 && 
               !playerName.empty() && 
               playerName.length() <= 31; // MAX_PLAYER_NAME_LENGTH
    }
    
    std::string getValidationError() const {
        if (host.empty()) return "Host cannot be empty";
        if (port == 0) return "Port must be greater than 0";
        if (port > 65535) return "Port must be less than 65536";
        if (playerName.empty()) return "Player name cannot be empty";
        if (playerName.length() > 31) {
            return "Player name too long (max 31 characters)";
        }
        return "";
    }
};

// Parse command line arguments
ClientConfig parseArguments(int argc, char* argv[]) {
    ClientConfig config;
    
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        
        if (arg == "--help" || arg == "-h") {
            config.showHelp = true;
        }
        else if (arg == "--version" || arg == "-v") {
            config.showVersion = true;
        }
        else if (arg == "--verbose") {
            config.verbose = true;
        }
        else if (arg == "--host" && i + 1 < argc) {
            config.host = argv[++i];
        }
        else if (arg == "--port" && i + 1 < argc) {
            int port = std::atoi(argv[++i]);
            if (port > 0 && port <= 65535) {
                config.port = static_cast<uint16_t>(port);
            } else {
                std::cerr << "Error: Invalid port number: " << argv[i] << std::endl;
                config.showHelp = true;
            }
        }
        else if (arg == "--name" && i + 1 < argc) {
            config.playerName = argv[++i];
        }
        else if (arg.starts_with("--host=")) {
            config.host = arg.substr(7);
        }
        else if (arg.starts_with("--port=")) {
            int port = std::atoi(arg.substr(7).c_str());
            if (port > 0 && port <= 65535) {
                config.port = static_cast<uint16_t>(port);
            } else {
                std::cerr << "Error: Invalid port number in: " << arg << std::endl;
                config.showHelp = true;
            }
        }
        else if (arg.starts_with("--name=")) {
            config.playerName = arg.substr(7);
        }
        else {
            std::cerr << "Error: Unknown argument: " << arg << std::endl;
            config.showHelp = true;
        }
    }
    
    return config;
}

// Show usage information
void showUsage(const char* programName) {
    std::cout << "Agar-lite Multiplayer Client v" << VERSION << "\n\n";
    std::cout << "Usage: " << programName << " [OPTIONS]\n\n";
    std::cout << "Options:\n";
    std::cout << "  --host <ip>       Server IP address (default: 127.0.0.1)\n";
    std::cout << "  --port <port>     Server port (default: 7777)\n";
    std::cout << "  --name <name>     Player name (default: Player)\n";
    std::cout << "  --verbose         Enable verbose logging\n";
    std::cout << "  --help, -h        Show this help message\n";
    std::cout << "  --version, -v     Show version information\n\n";
    std::cout << "Alternative syntax:\n";
    std::cout << "  --host=<ip>       Same as --host <ip>\n";
    std::cout << "  --port=<port>     Same as --port <port>\n";
    std::cout << "  --name=<name>     Same as --name <name>\n\n";
    std::cout << "Examples:\n";
    std::cout << "  " << programName << "\n";
    std::cout << "  " << programName << " --host 192.168.1.100 --port 8080\n";
    std::cout << "  " << programName << " --host=localhost --port=7777 --name=\"MyPlayer\"\n";
    std::cout << "  " << programName << " --verbose\n\n";
    std::cout << "Controls:\n";
    std::cout << "  Mouse: Control player direction\n";
    std::cout << "  ESC:   Quit game\n";
}

// Show version information
void showVersion() {
    std::cout << "Agar-lite Client v" << VERSION << "\n";
    std::cout << "Built on " << BUILD_DATE << "\n";
    std::cout << "Built with C++20, SDL2, and ASIO\n";
    std::cout << "Protocol version: 1\n"; // Hardcoded for now
}

// Log message with timestamp and level
void logMessage(const std::string& level, const std::string& message, bool verbose = false) {
    if (!verbose) {
        std::cout << "[" << level << "] " << message << std::endl;
    } else {
        // In a real implementation, we'd add timestamp here
        std::cout << "[" << level << "] " << message << std::endl;
    }
}

// Forward declaration of GameClient class
// Remove forward declarations since we're including the headers
// class NetworkManager;
// class InputManager;
// class GameStateManager;
// class Renderer;

class GameClient {
public:
    explicit GameClient(const ClientConfig& config);
    ~GameClient();
    
    // Core lifecycle methods
    bool Initialize();
    void Run();
    void Shutdown();
    
    // Game loop control
    void RequestShutdown() { m_shouldExit = true; }
    bool IsRunning() const { return m_isRunning && !m_shouldExit; }
    
private:
    // Core game loop methods
    void GameLoop();
    void ProcessEvents();
    void Update(float deltaTime);
    void Render();
    
    // Timing and frame rate control
    void UpdateTiming();
    void LimitFrameRate();
    
    // Performance monitoring and optimization
    void UpdatePerformanceStats();
    void OptimizePerformance();
    void LogPerformanceStats();
    
    // Configuration and state
    ClientConfig m_config;
    bool m_isInitialized = false;
    bool m_isRunning = false;
    bool m_shouldExit = false;
    
    // Timing variables for 60 FPS target
    static constexpr float TARGET_FPS = 60.0f;
    static constexpr float TARGET_FRAME_TIME = 1.0f / TARGET_FPS;
    
    uint64_t m_lastFrameTime = 0;
    uint64_t m_currentFrameTime = 0;
    float m_deltaTime = 0.0f;
    uint32_t m_frameCount = 0;
    
    // Manager instances - now properly instantiated
    std::unique_ptr<NetworkManager> m_networkManager;
    std::unique_ptr<InputManager> m_inputManager;
    std::unique_ptr<GameStateManager> m_gameStateManager;
    std::unique_ptr<Renderer> m_renderer;
    
    // Performance monitoring
    std::unique_ptr<PerformanceMonitor> m_performanceMonitor;
    std::unique_ptr<FrameRateLimiter> m_frameRateLimiter;
    
    // Helper methods
    uint64_t GetCurrentTimeMs() const;
};

// GameClient implementation
GameClient::GameClient(const ClientConfig& config) 
    : m_config(config) {
    AGAR_ERROR_CONTEXT("GameClient::Constructor");
    
    // Initialize error handling system
    auto& errorManager = ErrorManager::Instance();
    errorManager.SetLogToConsole(true);
    errorManager.SetLogToFile(true, "agar-client.log");
    
    // Set up error handlers
    errorManager.SetErrorHandler([this](const ErrorInfo& error) {
        // Handle non-critical errors
        if (error.severity >= ErrorSeverity::Error) {
            logMessage("ERROR", error.toString(), true);
        }
    });
    
    errorManager.SetCriticalErrorHandler([this](const ErrorInfo& error) -> bool {
        // Handle critical errors
        logMessage("CRITICAL", error.toString(), true);
        
        if (error.severity == ErrorSeverity::Fatal) {
            // Request shutdown for fatal errors
            RequestShutdown();
            return true;
        }
        
        return false; // Let system handle it
    });
    
    AGAR_LOG_INFO("GameClient created");
    
    // Initialize performance monitoring
    m_performanceMonitor = std::make_unique<PerformanceMonitor>();
    m_frameRateLimiter = std::make_unique<FrameRateLimiter>(TARGET_FPS);
    
    // Configure performance monitoring
    m_performanceMonitor->SetTargetFPS(TARGET_FPS);
    m_performanceMonitor->SetMemoryLimit(512 * 1024 * 1024); // 512MB limit
    m_performanceMonitor->SetEntityLimit(10000); // Max 10k entities
}

GameClient::~GameClient() {
    AGAR_ERROR_CONTEXT("GameClient::Destructor");
    
    try {
        if (m_isInitialized) {
            Shutdown();
        }
        AGAR_LOG_INFO("GameClient destroyed");
    } catch (const std::exception& e) {
        AGAR_LOG_ERROR("Exception during GameClient destruction: " + std::string(e.what()), 0);
    } catch (...) {
        AGAR_LOG_ERROR("Unknown exception during GameClient destruction", 0);
    }
}

bool GameClient::Initialize() {
    if (m_isInitialized) {
        logMessage("WARNING", "GameClient already initialized", m_config.verbose);
        return true;
    }
    
    logMessage("INFO", "Initializing game client...", m_config.verbose);
    logMessage("INFO", "Target server: " + m_config.host + ":" + std::to_string(m_config.port), m_config.verbose);
    logMessage("INFO", "Player name: " + m_config.playerName, m_config.verbose);
    
    try {
        // Initialize timing
        m_lastFrameTime = GetCurrentTimeMs();
        m_currentFrameTime = m_lastFrameTime;
        m_deltaTime = 0.0f;
        m_frameCount = 0;
        
        // Initialize managers in proper order
        logMessage("INFO", "Initializing Renderer (SDL2)...", m_config.verbose);
        m_renderer = std::make_unique<Renderer>();
        if (!m_renderer->Initialize()) {
            logMessage("ERROR", "Failed to initialize Renderer");
            return false;
        }
        
        logMessage("INFO", "Initializing NetworkManager (ASIO)...", m_config.verbose);
        m_networkManager = std::make_unique<NetworkManager>();
        if (!m_networkManager->Initialize()) {
            logMessage("ERROR", "Failed to initialize NetworkManager");
            return false;
        }
        
        logMessage("INFO", "Initializing InputManager...", m_config.verbose);
        m_inputManager = std::make_unique<InputManager>();
        
        logMessage("INFO", "Initializing GameStateManager...", m_config.verbose);
        m_gameStateManager = std::make_unique<GameStateManager>();
        
        // Set up network message handlers
        m_networkManager->SetSnapshotDeltaCallback([this](const protocol::SnapshotDelta& snapshot) {
            m_gameStateManager->ProcessSnapshot(snapshot);
        });
        
        m_networkManager->SetErrorCallback([this](NetworkError error, const std::string& message) {
            logMessage("ERROR", "Network error: " + message);
            if (error == NetworkError::ConnectionLost || error == NetworkError::ConnectionFailed) {
                RequestShutdown();
            }
        });
        
        // Connect to server
        logMessage("INFO", "Connecting to server...", m_config.verbose);
        m_networkManager->ConnectAndJoin(m_config.host, m_config.port, m_config.playerName,
            [this](bool success, const std::string& error) {
                if (!success) {
                    logMessage("ERROR", "Failed to connect to server: " + error);
                    RequestShutdown();
                } else {
                    logMessage("INFO", "Connected to server successfully", m_config.verbose);
                }
            },
            [this](const protocol::JoinAccept& joinAccept) {
                logMessage("INFO", "Joined game with player ID: " + std::to_string(joinAccept.playerId), m_config.verbose);
                // TODO: Store world bounds from joinAccept if needed
            }
        );
        
        logMessage("INFO", "Core systems initialized", m_config.verbose);
        logMessage("INFO", "Target FPS: " + std::to_string(static_cast<int>(TARGET_FPS)), m_config.verbose);
        
        m_isInitialized = true;
        return true;
        
    } catch (const std::exception& e) {
        logMessage("ERROR", "Failed to initialize GameClient: " + std::string(e.what()));
        return false;
    }
}

void GameClient::Run() {
    if (!m_isInitialized) {
        logMessage("ERROR", "Cannot run GameClient: not initialized");
        return;
    }
    
    logMessage("INFO", "Starting game loop...", m_config.verbose);
    m_isRunning = true;
    m_shouldExit = false;
    
    try {
        GameLoop();
    } catch (const std::exception& e) {
        logMessage("ERROR", "Exception in game loop: " + std::string(e.what()));
        m_shouldExit = true;
    }
    
    m_isRunning = false;
    logMessage("INFO", "Game loop ended", m_config.verbose);
}

void GameClient::Shutdown() {
    if (!m_isInitialized) {
        return;
    }
    
    logMessage("INFO", "Shutting down game client...", m_config.verbose);
    
    m_shouldExit = true;
    m_isRunning = false;
    
    // Shutdown managers in reverse order
    logMessage("INFO", "Shutting down GameStateManager...", m_config.verbose);
    m_gameStateManager.reset();
    
    logMessage("INFO", "Shutting down InputManager...", m_config.verbose);
    m_inputManager.reset();
    
    logMessage("INFO", "Shutting down NetworkManager...", m_config.verbose);
    if (m_networkManager) {
        m_networkManager->Disconnect();
        m_networkManager.reset();
    }
    
    logMessage("INFO", "Shutting down Renderer...", m_config.verbose);
    if (m_renderer) {
        m_renderer->Shutdown();
        m_renderer.reset();
    }
    
    if (m_config.verbose) {
        LogPerformanceStats();
    }
    
    m_isInitialized = false;
    logMessage("INFO", "GameClient shutdown complete", m_config.verbose);
}

void GameClient::GameLoop() {
    logMessage("INFO", "Entering main game loop", m_config.verbose);
    
    while (IsRunning()) {
        // Begin performance monitoring for this frame
        if (m_performanceMonitor) {
            m_performanceMonitor->BeginFrame();
        }
        if (m_frameRateLimiter) {
            m_frameRateLimiter->BeginFrame();
        }
        
        // Update timing for this frame
        UpdateTiming();
        
        // Process input events and system messages
        ProcessEvents();
        
        // Update game logic
        Update(m_deltaTime);
        
        // Update performance statistics
        UpdatePerformanceStats();
        
        // Optimize performance if needed
        OptimizePerformance();
        
        // Render the current frame (skip if performance is critical)
        if (!m_performanceMonitor || !m_performanceMonitor->ShouldSkipFrame()) {
            Render();
        } else {
            m_performanceMonitor->RecordFrameTime(m_deltaTime);
        }
        
        // End performance monitoring and maintain target frame rate
        if (m_performanceMonitor) {
            m_performanceMonitor->EndFrame();
        }
        if (m_frameRateLimiter) {
            m_frameRateLimiter->EndFrame();
        } else {
            LimitFrameRate();
        }
        
        m_frameCount++;
        
        // Log performance stats periodically
        if (m_config.verbose && m_frameCount % (static_cast<uint32_t>(TARGET_FPS) * 10) == 0) {
            LogPerformanceStats();
        }
    }
    
    logMessage("INFO", "Exiting main game loop", m_config.verbose);
}

void GameClient::ProcessEvents() {
    // Process SDL events and input
    if (m_inputManager && !m_inputManager->ProcessEvents()) {
        // ESC key or window close event
        RequestShutdown();
        return;
    }
    
    // Process network messages
    if (m_networkManager && m_networkManager->IsConnected()) {
        m_networkManager->ProcessMessages();
    }
}

void GameClient::Update(float deltaTime) {
    // Update game logic components
    
    // 1. Update interpolation for smooth entity movement
    if (m_gameStateManager) {
        m_gameStateManager->UpdateInterpolation();
    }
    
    // 2. Process input and send to server if needed
    if (m_inputManager && m_networkManager && m_networkManager->IsConnected()) {
        InputState inputState = m_inputManager->GetInputState();
        
        if (m_inputManager->ShouldSendInput()) {
            // Create and send input message
            protocol::InputMessage inputMsg;
            inputMsg.type = protocol::MessageType::Input;
            inputMsg.sequenceNumber = 1; // TODO: Implement proper sequence numbering
            inputMsg.directionX = inputState.directionX;
            inputMsg.directionY = inputState.directionY;
            
            m_networkManager->SendInput(inputMsg);
        }
    }
    
    // 3. Update camera to follow local player
    if (m_renderer && m_gameStateManager) {
        const Entity* localPlayer = m_gameStateManager->GetLocalPlayer();
        if (localPlayer) {
            // Get interpolated position for smooth camera following
            math::Vec2 interpolatedPos = localPlayer->getInterpolatedPosition();
            m_renderer->GetCamera().UpdateForPlayer(
                interpolatedPos.x, interpolatedPos.y, localPlayer->mass, deltaTime);
        }
    }
    
    // 4. Check for disconnection or errors
    if (m_networkManager && !m_networkManager->IsConnected()) {
        logMessage("ERROR", "Lost connection to server", m_config.verbose);
        RequestShutdown();
    }
}

void GameClient::Render() {
    if (!m_renderer || !m_renderer->IsInitialized()) {
        return;
    }
    
    // Begin frame rendering
    m_renderer->BeginFrame();
    
    // TODO: Render world boundaries when NetworkManager provides world bounds
    // For now, we'll render a default boundary or skip this
    
    // Render all entities
    if (m_gameStateManager) {
        const auto& entities = m_gameStateManager->GetEntities();
        uint32_t localPlayerId = m_gameStateManager->GetLocalPlayerId();
        
        // Render entities in depth order (pellets first, then players)
        // First pass: pellets
        for (const auto& [entityId, entity] : entities) {
            if (entity.type == protocol::EntityType::Pellet) {
                m_renderer->DrawEntity(entity, localPlayerId);
            }
        }
        
        // Second pass: players
        for (const auto& [entityId, entity] : entities) {
            if (entity.type == protocol::EntityType::Player) {
                m_renderer->DrawEntity(entity, localPlayerId);
            }
        }
    }
    
    // End frame rendering
    m_renderer->EndFrame();
}

void GameClient::UpdateTiming() {
    m_lastFrameTime = m_currentFrameTime;
    m_currentFrameTime = GetCurrentTimeMs();
    
    uint64_t frameTimeMs = m_currentFrameTime - m_lastFrameTime;
    m_deltaTime = static_cast<float>(frameTimeMs) / 1000.0f;
    
    // Clamp delta time to prevent large jumps
    if (m_deltaTime > 0.1f) {
        m_deltaTime = 0.1f;
    }
}

void GameClient::LimitFrameRate() {
    uint64_t frameEndTime = GetCurrentTimeMs();
    uint64_t frameTimeMs = frameEndTime - m_currentFrameTime;
    
    float targetFrameTimeMs = TARGET_FRAME_TIME * 1000.0f;
    
    if (frameTimeMs < static_cast<uint64_t>(targetFrameTimeMs)) {
        uint64_t sleepTimeMs = static_cast<uint64_t>(targetFrameTimeMs) - frameTimeMs;
        
        // Simple sleep implementation - in a real game we might use more precise timing
        #ifdef _WIN32
            Sleep(static_cast<DWORD>(sleepTimeMs));
        #else
            usleep(sleepTimeMs * 1000);
        #endif
    }
}

uint64_t GameClient::GetCurrentTimeMs() const {
    // Simple timing implementation using chrono
    auto now = std::chrono::steady_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
}

void GameClient::LogPerformanceStats() {
    if (m_frameCount == 0) return;
    
    if (m_performanceMonitor) {
        // Use enhanced performance monitoring
        m_performanceMonitor->LogPerformanceReport();
    } else {
        // Fallback to basic stats
        float avgFrameTime = m_deltaTime;
        float currentFPS = (m_deltaTime > 0.0f) ? (1.0f / m_deltaTime) : 0.0f;
        
        logMessage("INFO", "Performance - Frame: " + std::to_string(m_frameCount) + 
                          ", FPS: " + std::to_string(static_cast<int>(currentFPS)) +
                          ", Frame Time: " + std::to_string(avgFrameTime * 1000.0f) + "ms", 
                   m_config.verbose);
    }
}

void GameClient::UpdatePerformanceStats() {
    if (!m_performanceMonitor) return;
    
    // Update memory usage statistics
    size_t currentMemory = MemoryTracker::Instance().GetTotalUsage();
    m_performanceMonitor->UpdateMemoryUsage(currentMemory);
    
    // Update entity cache size
    if (m_gameStateManager) {
        const auto& entities = m_gameStateManager->GetEntities();
        m_performanceMonitor->UpdateEntityCacheSize(entities.size());
    }
    
    // Update network buffer sizes (simplified - no GetNetworkStats method available)
    if (m_networkManager) {
        // Record basic network statistics
        m_performanceMonitor->RecordNetworkSend(0); // Placeholder
        m_performanceMonitor->RecordNetworkReceive(0); // Placeholder
    }
    
    // Update render buffer size (simplified - no GetBufferSize method available)
    if (m_renderer) {
        m_performanceMonitor->UpdateRenderBufferSize(1024); // Placeholder
    }
}

void GameClient::OptimizePerformance() {
    if (!m_performanceMonitor) return;
    
    // Check if we need to optimize performance
    if (m_performanceMonitor->ShouldReduceQuality()) {
        // Reduce entity culling distance for better performance (simplified)
        float cullingDistance = m_performanceMonitor->GetRecommendedEntityCullingDistance();
        
        // Log optimization actions
        if (m_config.verbose) {
            logMessage("INFO", "Performance optimization activated - culling distance: " + 
                      std::to_string(cullingDistance), m_config.verbose);
        }
    }
}

// Signal handler for graceful shutdown
std::unique_ptr<GameClient> g_gameClient = nullptr;

void signalHandler(int signal) {
    logMessage("INFO", "Received signal " + std::to_string(signal) + ", shutting down...");
    if (g_gameClient) {
        g_gameClient->Shutdown();
        g_gameClient.reset();
    }
    std::exit(static_cast<int>(ExitCode::Success));
}

// Main application entry point
ExitCode runApplication(const ClientConfig& config) {
    try {
        // Create and initialize game client
        g_gameClient = std::make_unique<GameClient>(config);
        
        if (!g_gameClient->Initialize()) {
            logMessage("ERROR", "Failed to initialize game client");
            return ExitCode::InitializationFailed;
        }
        
        // Run the game
        g_gameClient->Run();
        
        // Cleanup
        g_gameClient->Shutdown();
        g_gameClient.reset();
        
        return ExitCode::Success;
        
    } catch (const std::exception& e) {
        logMessage("ERROR", "Exception occurred: " + std::string(e.what()));
        if (g_gameClient) {
            g_gameClient->Shutdown();
            g_gameClient.reset();
        }
        return ExitCode::UnknownError;
        
    } catch (...) {
        logMessage("ERROR", "Unknown exception occurred");
        if (g_gameClient) {
            g_gameClient->Shutdown();
            g_gameClient.reset();
        }
        return ExitCode::UnknownError;
    }
}

} // namespace agar

int main(int argc, char* argv[]) {
    using namespace agar;
    
    try {
        // Parse command line arguments
        ClientConfig config = parseArguments(argc, argv);
        
        // Handle help and version requests
        if (config.showHelp) {
            showUsage(argv[0]);
            return static_cast<int>(ExitCode::Success);
        }
        
        if (config.showVersion) {
            showVersion();
            return static_cast<int>(ExitCode::Success);
        }
        
        // Validate configuration
        if (!config.isValid()) {
            std::cerr << "Error: " << config.getValidationError() << std::endl;
            std::cerr << "Use --help for usage information." << std::endl;
            return static_cast<int>(ExitCode::InvalidArguments);
        }
        
        // Show startup information
        if (config.verbose) {
            showVersion();
            std::cout << std::endl;
        }
        
        logMessage("INFO", "Agar-lite Client starting...", config.verbose);
        
        // Set up signal handlers for graceful shutdown
        // Note: In a real implementation, we'd use proper signal handling
        // std::signal(SIGINT, signalHandler);
        // std::signal(SIGTERM, signalHandler);
        
        // Run the application
        ExitCode result = runApplication(config);
        
        if (result == ExitCode::Success) {
            logMessage("INFO", "Client exited successfully", config.verbose);
        } else {
            logMessage("ERROR", "Client exited with error code: " + std::to_string(static_cast<int>(result)), config.verbose);
        }
        
        return static_cast<int>(result);
        
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return static_cast<int>(ExitCode::UnknownError);
        
    } catch (...) {
        std::cerr << "Fatal error: Unknown exception" << std::endl;
        return static_cast<int>(ExitCode::UnknownError);
    }
}