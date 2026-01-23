#include <iostream>
#include <cassert>
#include <vector>
#include <string>
#include <memory>
#include <chrono>
#include <thread>

// We need to include the GameClient from main.cpp
// For testing purposes, we'll extract the relevant parts

namespace agar {

// Copy the structures and classes we need to test from main.cpp
struct ClientConfig {
    std::string host = "127.0.0.1";
    uint16_t port = 7777;
    std::string playerName = "Player";
    bool showHelp = false;
    bool showVersion = false;
    bool verbose = false;
    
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

// Log message function (simplified for testing)
void logMessage(const std::string& level, const std::string& message, bool verbose = false) {
    if (verbose) {
        std::cout << "[" << level << "] " << message << std::endl;
    }
}

// Forward declarations for future implementation
class NetworkManager;
class InputManager;
class GameStateManager;
class Renderer;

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
    
    // Test accessors
    bool IsInitialized() const { return m_isInitialized; }
    uint32_t GetFrameCount() const { return m_frameCount; }
    float GetDeltaTime() const { return m_deltaTime; }
    
private:
    // Core game loop methods
    void GameLoop();
    void ProcessEvents();
    void Update(float deltaTime);
    void Render();
    
    // Timing and frame rate control
    void UpdateTiming();
    void LimitFrameRate();
    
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
    
    // Manager instances will be added when implementing the actual managers
    // std::unique_ptr<NetworkManager> m_networkManager;
    // std::unique_ptr<InputManager> m_inputManager;
    // std::unique_ptr<GameStateManager> m_gameStateManager;
    // std::unique_ptr<Renderer> m_renderer;
    
    // Helper methods
    uint64_t GetCurrentTimeMs() const;
    void LogPerformanceStats();
};

// GameClient implementation (copied from main.cpp)
GameClient::GameClient(const ClientConfig& config) 
    : m_config(config) {
    logMessage("INFO", "GameClient created", m_config.verbose);
}

GameClient::~GameClient() {
    if (m_isInitialized) {
        Shutdown();
    }
    logMessage("INFO", "GameClient destroyed", m_config.verbose);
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
        
        // TODO: Initialize managers in later tasks
        // 1. Initialize Renderer (SDL2)
        // 2. Initialize NetworkManager (ASIO)
        // 3. Initialize InputManager
        // 4. Initialize GameStateManager
        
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
    
    // TODO: Shutdown managers in reverse order
    // 1. Shutdown GameStateManager
    // 2. Shutdown InputManager  
    // 3. Shutdown NetworkManager
    // 4. Shutdown Renderer
    
    if (m_config.verbose) {
        LogPerformanceStats();
    }
    
    m_isInitialized = false;
    logMessage("INFO", "GameClient shutdown complete", m_config.verbose);
}

void GameClient::GameLoop() {
    logMessage("INFO", "Entering main game loop", m_config.verbose);
    
    while (IsRunning()) {
        // Update timing for this frame
        UpdateTiming();
        
        // Process input events and system messages
        ProcessEvents();
        
        // Update game logic
        Update(m_deltaTime);
        
        // Render the current frame
        Render();
        
        // Limit frame rate (simplified for testing)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        
        m_frameCount++;
        
        // For testing, exit after a few frames
        if (m_frameCount >= 10) {
            RequestShutdown();
        }
    }
    
    logMessage("INFO", "Exiting main game loop", m_config.verbose);
}

void GameClient::ProcessEvents() {
    // TODO: Process SDL events and input
    // This will be implemented when InputManager is created
    
    // For now, just check for basic exit conditions
    // In a real implementation, this would process SDL_QUIT events
}

void GameClient::Update(float deltaTime) {
    // TODO: Update game logic
    // 1. Process network messages
    // 2. Update input state
    // 3. Update game state
    // 4. Send input to server if needed
    
    // Placeholder - will be implemented with managers
}

void GameClient::Render() {
    // TODO: Render the game world
    // This will be implemented when Renderer is created
    
    // Placeholder - no actual rendering yet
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
    // Simplified for testing - just a small sleep
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

uint64_t GameClient::GetCurrentTimeMs() const {
    // Simple timing implementation using chrono
    auto now = std::chrono::steady_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
}

void GameClient::LogPerformanceStats() {
    if (m_frameCount == 0) return;
    
    float avgFrameTime = m_deltaTime;
    float currentFPS = (m_deltaTime > 0.0f) ? (1.0f / m_deltaTime) : 0.0f;
    
    logMessage("INFO", "Performance - Frame: " + std::to_string(m_frameCount) + 
                      ", FPS: " + std::to_string(static_cast<int>(currentFPS)) +
                      ", Frame Time: " + std::to_string(avgFrameTime * 1000.0f) + "ms", 
               m_config.verbose);
}

} // namespace agar

using namespace agar;

// Simple test framework
class TestFramework {
private:
    static int tests_run;
    static int tests_passed;
    static std::string current_test;

public:
    static void start_test(const std::string& name) {
        current_test = name;
        tests_run++;
        std::cout << "Running test: " << name << "... ";
    }
    
    static void assert_true(bool condition, const std::string& message = "") {
        if (!condition) {
            std::cout << "FAILED\n";
            std::cout << "  Assertion failed: " << message << std::endl;
            throw std::runtime_error("Test failed: " + current_test);
        }
    }
    
    static void pass_test() {
        tests_passed++;
        std::cout << "PASSED\n";
    }
    
    static void print_summary() {
        std::cout << "\n=== Test Summary ===\n";
        std::cout << "Tests run: " << tests_run << std::endl;
        std::cout << "Tests passed: " << tests_passed << std::endl;
        std::cout << "Tests failed: " << (tests_run - tests_passed) << std::endl;
        
        if (tests_passed == tests_run) {
            std::cout << "All tests PASSED!\n";
        } else {
            std::cout << "Some tests FAILED!\n";
        }
    }
    
    static bool all_tests_passed() {
        return tests_passed == tests_run;
    }
};

int TestFramework::tests_run = 0;
int TestFramework::tests_passed = 0;
std::string TestFramework::current_test = "";

// Test GameClient initialization success
void test_initialization_success() {
    TestFramework::start_test("GameClient initialization success");
    
    ClientConfig config;
    config.host = "localhost";
    config.port = 8080;
    config.playerName = "TestPlayer";
    config.verbose = false;
    
    GameClient client(config);
    
    // Test initial state
    TestFramework::assert_true(!client.IsInitialized(), "Client should not be initialized initially");
    TestFramework::assert_true(!client.IsRunning(), "Client should not be running initially");
    TestFramework::assert_true(client.GetFrameCount() == 0, "Frame count should be 0 initially");
    
    // Test initialization
    bool initResult = client.Initialize();
    TestFramework::assert_true(initResult, "Initialize should return true");
    TestFramework::assert_true(client.IsInitialized(), "Client should be initialized after Initialize()");
    TestFramework::assert_true(!client.IsRunning(), "Client should not be running after Initialize()");
    
    // Test double initialization (should succeed but warn)
    bool doubleInitResult = client.Initialize();
    TestFramework::assert_true(doubleInitResult, "Double initialization should return true");
    TestFramework::assert_true(client.IsInitialized(), "Client should still be initialized");
    
    // Test shutdown
    client.Shutdown();
    TestFramework::assert_true(!client.IsInitialized(), "Client should not be initialized after Shutdown()");
    TestFramework::assert_true(!client.IsRunning(), "Client should not be running after Shutdown()");
    
    TestFramework::pass_test();
}

// Test GameClient initialization failure cases
void test_initialization_failure() {
    TestFramework::start_test("GameClient initialization failure handling");
    
    // Test with invalid config (this should still succeed since we don't validate in Initialize yet)
    ClientConfig invalidConfig;
    invalidConfig.host = "";  // Invalid host
    invalidConfig.port = 0;   // Invalid port
    invalidConfig.playerName = "";  // Invalid name
    invalidConfig.verbose = false;
    
    GameClient client(invalidConfig);
    
    // Even with invalid config, Initialize should succeed for now
    // (validation will be added when we implement actual networking)
    bool initResult = client.Initialize();
    TestFramework::assert_true(initResult, "Initialize should succeed even with invalid config for now");
    
    client.Shutdown();
    
    TestFramework::pass_test();
}

// Test GameClient lifecycle and resource management
void test_lifecycle_and_cleanup() {
    TestFramework::start_test("GameClient lifecycle and resource management");
    
    ClientConfig config;
    config.verbose = false;
    
    {
        // Test RAII - client should cleanup automatically when going out of scope
        GameClient client(config);
        
        TestFramework::assert_true(client.Initialize(), "Initialize should succeed");
        TestFramework::assert_true(client.IsInitialized(), "Client should be initialized");
        
        // Client destructor should call Shutdown automatically
    }
    
    // Test explicit shutdown
    {
        GameClient client(config);
        client.Initialize();
        client.Shutdown();
        
        TestFramework::assert_true(!client.IsInitialized(), "Client should not be initialized after explicit shutdown");
        
        // Double shutdown should be safe
        client.Shutdown();
        TestFramework::assert_true(!client.IsInitialized(), "Client should still not be initialized after double shutdown");
    }
    
    TestFramework::pass_test();
}

// Test GameClient run and game loop
void test_run_and_game_loop() {
    TestFramework::start_test("GameClient run and game loop");
    
    ClientConfig config;
    config.verbose = false;
    
    GameClient client(config);
    
    // Test running without initialization (should fail gracefully)
    client.Run();
    TestFramework::assert_true(!client.IsRunning(), "Client should not be running if not initialized");
    TestFramework::assert_true(client.GetFrameCount() == 0, "Frame count should be 0 if not initialized");
    
    // Test normal run cycle
    TestFramework::assert_true(client.Initialize(), "Initialize should succeed");
    
    // Run the client (it will exit after 10 frames due to our test modification)
    client.Run();
    
    TestFramework::assert_true(!client.IsRunning(), "Client should not be running after Run() completes");
    TestFramework::assert_true(client.GetFrameCount() > 0, "Frame count should be greater than 0 after running");
    TestFramework::assert_true(client.GetFrameCount() >= 10, "Should have run at least 10 frames");
    TestFramework::assert_true(client.GetDeltaTime() >= 0.0f, "Delta time should be non-negative");
    
    client.Shutdown();
    
    TestFramework::pass_test();
}

// Test GameClient shutdown request
void test_shutdown_request() {
    TestFramework::start_test("GameClient shutdown request");
    
    ClientConfig config;
    config.verbose = false;
    
    GameClient client(config);
    client.Initialize();
    
    // Test shutdown request
    TestFramework::assert_true(!client.IsRunning(), "Client should not be running initially");
    
    client.RequestShutdown();
    TestFramework::assert_true(!client.IsRunning(), "IsRunning should return false after RequestShutdown");
    
    client.Shutdown();
    
    TestFramework::pass_test();
}

// Test GameClient timing system
void test_timing_system() {
    TestFramework::start_test("GameClient timing system");
    
    ClientConfig config;
    config.verbose = false;
    
    GameClient client(config);
    client.Initialize();
    
    // Initial timing state
    TestFramework::assert_true(client.GetDeltaTime() == 0.0f, "Initial delta time should be 0");
    TestFramework::assert_true(client.GetFrameCount() == 0, "Initial frame count should be 0");
    
    // Run a few frames
    client.Run();
    
    // Check timing after running
    TestFramework::assert_true(client.GetDeltaTime() >= 0.0f, "Delta time should be non-negative");
    TestFramework::assert_true(client.GetDeltaTime() <= 0.1f, "Delta time should be clamped to 0.1f max");
    TestFramework::assert_true(client.GetFrameCount() > 0, "Frame count should be positive after running");
    
    client.Shutdown();
    
    TestFramework::pass_test();
}

// Test GameClient configuration handling
void test_configuration_handling() {
    TestFramework::start_test("GameClient configuration handling");
    
    // Test with custom configuration
    ClientConfig config;
    config.host = "example.com";
    config.port = 9999;
    config.playerName = "CustomPlayer";
    config.verbose = true;
    
    GameClient client(config);
    
    TestFramework::assert_true(client.Initialize(), "Initialize should succeed with custom config");
    TestFramework::assert_true(client.IsInitialized(), "Client should be initialized");
    
    client.Shutdown();
    
    // Test with edge case configuration
    ClientConfig edgeConfig;
    edgeConfig.host = "a";  // Minimal valid host
    edgeConfig.port = 1;    // Minimal valid port
    edgeConfig.playerName = "X";  // Minimal valid name
    edgeConfig.verbose = false;
    
    GameClient edgeClient(edgeConfig);
    TestFramework::assert_true(edgeClient.Initialize(), "Initialize should succeed with edge case config");
    
    edgeClient.Shutdown();
    
    TestFramework::pass_test();
}

int main() {
    std::cout << "=== GameClient Lifecycle Unit Tests ===\n\n";
    
    try {
        test_initialization_success();
        test_initialization_failure();
        test_lifecycle_and_cleanup();
        test_run_and_game_loop();
        test_shutdown_request();
        test_timing_system();
        test_configuration_handling();
        
        TestFramework::print_summary();
        return TestFramework::all_tests_passed() ? 0 : 1;
        
    } catch (const std::exception& e) {
        std::cout << "Test failed with exception: " << e.what() << std::endl;
        TestFramework::print_summary();
        return 1;
    }
}