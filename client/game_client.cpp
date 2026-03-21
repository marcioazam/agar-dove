/**
 * @file game_client.cpp
 * @brief GameClient implementation — subsystem init, game loop, shutdown.
 *
 * Extracted from the monolithic client/main.cpp to improve modularity.
 * Each subsystem is initialized in dependency order and torn down in reverse.
 */

#include "game_client.hpp"

#include <iostream>
#include <chrono>
#include <thread>

#ifdef _WIN32
    #include <windows.h>
#else
    #include <unistd.h>
#endif

#include "../shared/protocol.hpp"
#include "../shared/math.hpp"

#include "render.hpp"
#include "performance.hpp"
#include "error-handling.hpp"
#include "net.hpp"
#include "input.hpp"
#include "game-state.hpp"

namespace agar {

// ---------------------------------------------------------------------------
// Helpers (file-local)
// ---------------------------------------------------------------------------

static void logMessage(const std::string& level, const std::string& message,
                       bool /*verbose*/ = false) {
    std::cout << "[" << level << "] " << message << std::endl;
}

// ---------------------------------------------------------------------------
// Construction / Destruction
// ---------------------------------------------------------------------------

GameClient::GameClient(const ClientConfig& config)
    : m_config(config) {
    AGAR_ERROR_CONTEXT("GameClient::Constructor");

    auto& errorManager = ErrorManager::Instance();
    errorManager.SetLogToConsole(true);
    errorManager.SetLogToFile(true, "agar-client.log");

    errorManager.SetErrorHandler([this](const ErrorInfo& error) {
        if (error.severity >= ErrorSeverity::Error) {
            logMessage("ERROR", error.toString(), true);
        }
    });

    errorManager.SetCriticalErrorHandler([this](const ErrorInfo& error) -> bool {
        logMessage("CRITICAL", error.toString(), true);
        if (error.severity == ErrorSeverity::Fatal) {
            RequestShutdown();
            return true;
        }
        return false;
    });

    AGAR_LOG_INFO("GameClient created");

    m_performanceMonitor = std::make_unique<PerformanceMonitor>();
    m_frameRateLimiter   = std::make_unique<FrameRateLimiter>(TARGET_FPS);

    m_performanceMonitor->SetTargetFPS(TARGET_FPS);
    m_performanceMonitor->SetMemoryLimit(512 * 1024 * 1024); // 512 MB
    m_performanceMonitor->SetEntityLimit(10000);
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

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

bool GameClient::Initialize() {
    if (m_isInitialized) {
        logMessage("WARNING", "GameClient already initialized", m_config.verbose);
        return true;
    }

    logMessage("INFO", "Initializing game client...", m_config.verbose);
    logMessage("INFO", "Target server: " + m_config.host + ":" + std::to_string(m_config.port), m_config.verbose);
    logMessage("INFO", "Player name: " + m_config.playerName, m_config.verbose);

    try {
        // Timing
        m_lastFrameTime    = GetCurrentTimeMs();
        m_currentFrameTime = m_lastFrameTime;
        m_deltaTime        = 0.0f;
        m_frameCount       = 0;

        // Renderer
        logMessage("INFO", "Initializing Renderer (SDL2)...", m_config.verbose);
        m_renderer = std::make_unique<Renderer>();
        if (!m_renderer->Initialize()) {
            logMessage("ERROR", "Failed to initialize Renderer");
            return false;
        }

        // Network
        logMessage("INFO", "Initializing NetworkManager (ASIO)...", m_config.verbose);
        m_networkManager = std::make_unique<NetworkManager>();
        if (!m_networkManager->Initialize()) {
            logMessage("ERROR", "Failed to initialize NetworkManager");
            return false;
        }

        // Input
        logMessage("INFO", "Initializing InputManager...", m_config.verbose);
        m_inputManager = std::make_unique<InputManager>();
        if (!m_inputManager->Initialize()) {
            logMessage("ERROR", "Failed to initialize InputManager");
            return false;
        }

        // Game state
        logMessage("INFO", "Initializing GameStateManager...", m_config.verbose);
        m_gameStateManager = std::make_unique<GameStateManager>();

        // Network callbacks
        logMessage("INFO", "Setting up network callbacks...", m_config.verbose);
        m_networkManager->SetSnapshotDeltaCallback([this](const protocol::SnapshotDelta& snapshot) {
            if (m_config.verbose && m_frameCount % 60 == 0) {
                logMessage("DEBUG", "SnapshotDelta callback: tick=" + std::to_string(snapshot.serverTick) +
                           " playerId=" + std::to_string(snapshot.playerState.id), true);
            }
            m_gameStateManager->ProcessSnapshot(snapshot);
        });

        m_networkManager->SetErrorCallback([this](NetworkError error, const std::string& message) {
            logMessage("ERROR", "Network error: " + message);
            if (error == NetworkError::ConnectionLost || error == NetworkError::ConnectionFailed) {
                RequestShutdown();
            }
        });

        // Connect
        logMessage("INFO", "Connecting to server...", m_config.verbose);

        std::atomic<bool> connectionComplete{false};
        std::atomic<bool> connectionSuccess{false};

        m_networkManager->ConnectAndJoin(m_config.host, m_config.port, m_config.playerName,
            [this, &connectionComplete, &connectionSuccess](bool success, const std::string& error) {
                if (!success) {
                    logMessage("ERROR", "Failed to connect to server: " + error);
                    connectionSuccess = false;
                } else {
                    logMessage("INFO", "Connected to server successfully", m_config.verbose);
                    connectionSuccess = true;
                }
                connectionComplete = true;
            },
            [this](const protocol::JoinAccept& joinAccept) {
                logMessage("INFO", "Joined game with player ID: " + std::to_string(joinAccept.playerId), m_config.verbose);
            }
        );

        // Wait with timeout
        auto startTime = std::chrono::steady_clock::now();
        constexpr auto CONNECTION_TIMEOUT = std::chrono::seconds(10);

        while (!connectionComplete) {
            if (std::chrono::steady_clock::now() - startTime > CONNECTION_TIMEOUT) {
                logMessage("ERROR", "Connection timeout");
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }

        if (!connectionSuccess) {
            logMessage("ERROR", "Failed to establish connection");
            return false;
        }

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
    m_isRunning  = true;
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
    m_isRunning  = false;

    // Reverse init order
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

// ---------------------------------------------------------------------------
// Game Loop
// ---------------------------------------------------------------------------

void GameClient::GameLoop() {
    logMessage("INFO", "Entering main game loop", m_config.verbose);
    logMessage("INFO", "Game loop started - use --verbose for detailed debug output", true);

    while (IsRunning()) {
        if (m_config.verbose && m_frameCount % 120 == 0 && m_frameCount > 0) {
            logMessage("DEBUG", "GameLoop frame=" + std::to_string(m_frameCount) +
                       " deltaTime=" + std::to_string(m_deltaTime * 1000.0f) + "ms", true);
        }

        if (m_performanceMonitor) { m_performanceMonitor->BeginFrame(); }
        if (m_frameRateLimiter)   { m_frameRateLimiter->BeginFrame(); }

        UpdateTiming();
        ProcessEvents();
        Update(m_deltaTime);
        UpdatePerformanceStats();
        OptimizePerformance();

        if (!m_performanceMonitor || !m_performanceMonitor->ShouldSkipFrame()) {
            Render();
        } else {
            m_performanceMonitor->RecordFrameTime(m_deltaTime);
        }

        if (m_performanceMonitor) { m_performanceMonitor->EndFrame(); }
        if (m_frameRateLimiter) {
            m_frameRateLimiter->EndFrame();
        } else {
            LimitFrameRate();
        }

        m_frameCount++;

        if (m_config.verbose && m_frameCount % (static_cast<uint32_t>(TARGET_FPS) * 10) == 0) {
            LogPerformanceStats();
        }
    }

    logMessage("INFO", "Exiting main game loop", m_config.verbose);
}

// ---------------------------------------------------------------------------
// ProcessEvents
// ---------------------------------------------------------------------------

void GameClient::ProcessEvents() {
    if (m_inputManager && !m_inputManager->ProcessEvents()) {
        logMessage("INFO", "Shutdown requested via input event", m_config.verbose);
        RequestShutdown();
        return;
    }

    if (m_networkManager && m_networkManager->IsConnected()) {
        m_networkManager->ProcessMessages();
    } else if (m_networkManager && m_config.verbose && m_frameCount % 120 == 0) {
        logMessage("DEBUG", "ProcessEvents: NetworkManager not connected, state=" +
                   std::to_string(static_cast<int>(m_networkManager->GetConnectionState())), true);
    }
}

// ---------------------------------------------------------------------------
// Update
// ---------------------------------------------------------------------------

void GameClient::Update(float deltaTime) {
    // 1. Interpolation
    if (m_gameStateManager) {
        m_gameStateManager->UpdateInterpolation();
    }

    // 2. Input → server
    if (m_inputManager && m_networkManager && m_networkManager->IsConnected()) {
        InputState inputState = m_inputManager->GetInputState();

        if (m_inputManager->ShouldSendInput()) {
            protocol::InputMessage inputMsg;
            inputMsg.sequenceNumber = 1; // TODO: proper sequence numbering
            inputMsg.directionX = inputState.directionX;
            inputMsg.directionY = inputState.directionY;
            m_networkManager->SendInput(inputMsg);
        }
    }

    // 3. Camera follow
    static bool cameraInitialized = false;
    if (m_renderer && m_gameStateManager) {
        const Entity* localPlayer = m_gameStateManager->GetLocalPlayer();
        if (localPlayer) {
            math::Vec2 interpolatedPos = localPlayer->getInterpolatedPosition();

            if (!cameraInitialized) {
                m_renderer->GetCamera().SetPosition(interpolatedPos.x, interpolatedPos.y);
                cameraInitialized = true;
                logMessage("INFO", "Camera initialized at player position (" +
                           std::to_string(interpolatedPos.x) + "," +
                           std::to_string(interpolatedPos.y) + ")", true);
            }

            m_renderer->GetCamera().UpdateForPlayer(
                interpolatedPos.x, interpolatedPos.y, localPlayer->mass, deltaTime);

            if (m_config.verbose && m_frameCount % 60 == 0) {
                auto& cam = m_renderer->GetCamera();
                logMessage("DEBUG", "Camera at (" + std::to_string(cam.GetX()) + "," +
                           std::to_string(cam.GetY()) + ") following player at (" +
                           std::to_string(interpolatedPos.x) + "," +
                           std::to_string(interpolatedPos.y) + ")", true);
            }
        } else {
            if (m_config.verbose && m_frameCount % 60 == 0) {
                logMessage("DEBUG", "No local player found for camera update", true);
            }
        }
    }

    // 4. Disconnection check
    if (m_networkManager) {
        auto state = m_networkManager->GetConnectionState();
        if (state == ConnectionState::Error || state == ConnectionState::Disconnected) {
            if (m_networkManager->GetPlayerId() > 0) {
                logMessage("ERROR", "Lost connection to server", m_config.verbose);
            }
            RequestShutdown();
        }
    }
}

// ---------------------------------------------------------------------------
// Render
// ---------------------------------------------------------------------------

void GameClient::Render() {
    if (!m_renderer || !m_renderer->IsInitialized()) {
        return;
    }

    m_renderer->BeginFrame();
    m_renderer->DrawWorldBounds(0.0f, 0.0f, 2000.0f, 2000.0f);

    if (m_gameStateManager) {
        const auto& entities     = m_gameStateManager->GetEntities();
        uint32_t localPlayerId   = m_gameStateManager->GetLocalPlayerId();
        const Entity* localPlayer = m_gameStateManager->GetLocalPlayer();

        if (m_config.verbose && m_frameCount % 60 == 0) {
            logMessage("DEBUG", "Render: localPlayerId=" + std::to_string(localPlayerId) +
                       ", entities=" + std::to_string(entities.size()) +
                       ", hasLocalPlayer=" + std::to_string(localPlayer != nullptr), true);
        }

        // Depth order: pellets → other players → local player
        for (const auto& [entityId, entity] : entities) {
            if (entity.type == protocol::EntityType::PELLET) {
                m_renderer->DrawEntity(entity, localPlayerId);
            }
        }
        for (const auto& [entityId, entity] : entities) {
            if (entity.type == protocol::EntityType::PLAYER) {
                m_renderer->DrawEntity(entity, localPlayerId);
            }
        }

        if (localPlayer && localPlayerId > 0) {
            m_renderer->DrawEntity(*localPlayer, localPlayerId);
        }
    }

    m_renderer->EndFrame();
}

// ---------------------------------------------------------------------------
// Timing
// ---------------------------------------------------------------------------

void GameClient::UpdateTiming() {
    m_lastFrameTime    = m_currentFrameTime;
    m_currentFrameTime = GetCurrentTimeMs();

    uint64_t frameTimeMs = m_currentFrameTime - m_lastFrameTime;
    m_deltaTime = static_cast<float>(frameTimeMs) / 1000.0f;

    // Clamp to prevent large jumps
    if (m_deltaTime > 0.1f) {
        m_deltaTime = 0.1f;
    }
}

void GameClient::LimitFrameRate() {
    uint64_t frameEndTime = GetCurrentTimeMs();
    uint64_t frameTimeMs  = frameEndTime - m_currentFrameTime;
    float targetMs        = TARGET_FRAME_TIME * 1000.0f;

    if (frameTimeMs < static_cast<uint64_t>(targetMs)) {
        uint64_t sleepMs = static_cast<uint64_t>(targetMs) - frameTimeMs;
#ifdef _WIN32
        Sleep(static_cast<DWORD>(sleepMs));
#else
        usleep(sleepMs * 1000);
#endif
    }
}

uint64_t GameClient::GetCurrentTimeMs() const {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count();
}

// ---------------------------------------------------------------------------
// Performance
// ---------------------------------------------------------------------------

void GameClient::LogPerformanceStats() {
    if (m_frameCount == 0) return;

    if (m_performanceMonitor) {
        m_performanceMonitor->LogPerformanceReport();
    } else {
        float currentFPS = (m_deltaTime > 0.0f) ? (1.0f / m_deltaTime) : 0.0f;
        logMessage("INFO", "Performance - Frame: " + std::to_string(m_frameCount) +
                          ", FPS: " + std::to_string(static_cast<int>(currentFPS)) +
                          ", Frame Time: " + std::to_string(m_deltaTime * 1000.0f) + "ms",
                   m_config.verbose);
    }
}

void GameClient::UpdatePerformanceStats() {
    if (!m_performanceMonitor) return;

    size_t currentMemory = MemoryTracker::Instance().GetTotalUsage();
    m_performanceMonitor->UpdateMemoryUsage(currentMemory);

    if (m_gameStateManager) {
        const auto& entities = m_gameStateManager->GetEntities();
        m_performanceMonitor->UpdateEntityCacheSize(entities.size());
    }

    if (m_networkManager) {
        m_performanceMonitor->RecordNetworkSend(0);
        m_performanceMonitor->RecordNetworkReceive(0);
    }

    if (m_renderer) {
        m_performanceMonitor->UpdateRenderBufferSize(1024);
    }
}

void GameClient::OptimizePerformance() {
    if (!m_performanceMonitor) return;

    if (m_performanceMonitor->ShouldReduceQuality()) {
        float cullingDistance = m_performanceMonitor->GetRecommendedEntityCullingDistance();
        if (m_config.verbose) {
            logMessage("INFO", "Performance optimization activated - culling distance: " +
                      std::to_string(cullingDistance), m_config.verbose);
        }
    }
}

} // namespace agar
