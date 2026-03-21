#pragma once

#include <chrono>
#include <cmath>

namespace agar {

// Note: SDL_Event is provided by SDL2 when available, or by mock in input.cpp

struct InputState {
    float directionX = 0.0f;
    float directionY = 0.0f;
    bool hasChanged = false;
    std::chrono::high_resolution_clock::time_point lastSentTime;
    uint32_t sequenceNumber = 0;
};

class InputManager {
public:
    InputManager();
    ~InputManager();
    
    // Core input processing
    bool Initialize();
    void Shutdown();
    
    // Event processing
    bool ProcessEvents();
    bool ShouldQuit() const { return m_shouldQuit; }
    
    // Input state management
    InputState GetInputState() const;
    bool ShouldSendInput() const;
    void MarkInputSent();
    
    // Window focus handling
    bool HasFocus() const { return m_hasFocus; }

protected:
    // Input processing (protected for testing)
    void ProcessMouseMotion(int mouseX, int mouseY);
    void ProcessKeyDown(int keyCode);
    void ProcessWindowEvent(int windowEvent);
    
    // Direction calculation (protected for testing)
    void CalculateDirection(int mouseX, int mouseY);
    float CalculateAngleDifference(float angle1, float angle2) const;
    void NormalizeDirection(float& dx, float& dy) const;
    
    // Input state
    InputState m_currentInput;
    InputState m_previousInput;
    
    // Window state
    bool m_hasFocus;
    bool m_shouldQuit;
    bool m_initialized;
    
    // Mouse state
    int m_lastMouseX;
    int m_lastMouseY;
    
    // Configuration constants
    static constexpr float DIRECTION_CHANGE_THRESHOLD = 0.1f; // radians (5.7 degrees)
    static constexpr float INPUT_SEND_INTERVAL = 0.05f;       // 20 Hz (50ms)
    static constexpr int WINDOW_WIDTH = 1280;
    static constexpr int WINDOW_HEIGHT = 720;
    static constexpr int SCREEN_CENTER_X = WINDOW_WIDTH / 2;  // 640
    static constexpr int SCREEN_CENTER_Y = WINDOW_HEIGHT / 2; // 360
};

} // namespace agar