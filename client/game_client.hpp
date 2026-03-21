/**
 * @file game_client.hpp
 * @brief GameClient class — orchestrates the client-side game loop.
 *
 * Owns and coordinates all client subsystems:
 *   - Renderer (SDL2)
 *   - NetworkManager (ASIO)
 *   - InputManager
 *   - GameStateManager (entity cache + interpolation)
 *   - PerformanceMonitor / FrameRateLimiter
 *
 * Lifecycle: Construct → Initialize() → Run() → Shutdown()
 */

#pragma once

#include <memory>
#include <string>
#include <cstdint>
#include <atomic>

// Forward declarations to minimize header coupling
namespace agar {

struct ClientConfig;
class NetworkManager;
class InputManager;
class GameStateManager;
class Renderer;
class PerformanceMonitor;
class FrameRateLimiter;

/**
 * @brief Exit codes for different error conditions.
 */
enum class ExitCode : int {
    Success              = 0,
    InvalidArguments     = 1,
    InitializationFailed = 2,
    NetworkError         = 3,
    RenderError          = 4,
    UnknownError         = 99
};

/**
 * @brief Command-line argument structure for the client.
 */
struct ClientConfig {
    std::string host       = "127.0.0.1";
    uint16_t    port       = 7777;
    std::string playerName = "Player";
    bool showHelp          = false;
    bool showVersion       = false;
    bool verbose           = false;

    bool isValid() const {
        return !host.empty() &&
               port > 0 && port <= 65535 &&
               !playerName.empty() &&
               playerName.length() <= 31;
    }

    std::string getValidationError() const {
        if (host.empty())            return "Host cannot be empty";
        if (port == 0)               return "Port must be greater than 0";
        if (port > 65535)            return "Port must be less than 65536";
        if (playerName.empty())      return "Player name cannot be empty";
        if (playerName.length() > 31) return "Player name too long (max 31 characters)";
        return "";
    }
};

/**
 * @brief Main client application class.
 *
 * Encapsulates the full lifecycle of the desktop client:
 * initialization of subsystems, the 60 FPS game loop, and
 * graceful shutdown with proper resource cleanup.
 */
class GameClient {
public:
    explicit GameClient(const ClientConfig& config);
    ~GameClient();

    // Non-copyable, non-movable (owns unique resources)
    GameClient(const GameClient&)            = delete;
    GameClient& operator=(const GameClient&) = delete;

    // -- Lifecycle -----------------------------------------------------------

    /** @brief Initialize all subsystems and connect to server. */
    bool Initialize();

    /** @brief Run the main game loop (blocks until exit). */
    void Run();

    /** @brief Shutdown all subsystems in reverse init order. */
    void Shutdown();

    // -- Game loop control ---------------------------------------------------

    void RequestShutdown() { m_shouldExit = true; }
    bool IsRunning() const { return m_isRunning && !m_shouldExit; }

private:
    // -- Core game loop steps ------------------------------------------------
    void GameLoop();
    void ProcessEvents();
    void Update(float deltaTime);
    void Render();

    // -- Timing --------------------------------------------------------------
    void     UpdateTiming();
    void     LimitFrameRate();
    uint64_t GetCurrentTimeMs() const;

    // -- Performance ---------------------------------------------------------
    void UpdatePerformanceStats();
    void OptimizePerformance();
    void LogPerformanceStats();

    // -- State ---------------------------------------------------------------
    ClientConfig m_config;
    bool         m_isInitialized = false;
    bool         m_isRunning     = false;
    bool         m_shouldExit    = false;

    // -- Timing constants & variables ----------------------------------------
    static constexpr float TARGET_FPS        = 60.0f;
    static constexpr float TARGET_FRAME_TIME = 1.0f / TARGET_FPS;

    uint64_t m_lastFrameTime    = 0;
    uint64_t m_currentFrameTime = 0;
    float    m_deltaTime        = 0.0f;
    uint32_t m_frameCount       = 0;

    // -- Subsystem instances -------------------------------------------------
    std::unique_ptr<NetworkManager>    m_networkManager;
    std::unique_ptr<InputManager>      m_inputManager;
    std::unique_ptr<GameStateManager>  m_gameStateManager;
    std::unique_ptr<Renderer>          m_renderer;
    std::unique_ptr<PerformanceMonitor> m_performanceMonitor;
    std::unique_ptr<FrameRateLimiter>  m_frameRateLimiter;
};

} // namespace agar
