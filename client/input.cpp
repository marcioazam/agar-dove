#include "input.hpp"

#include <iostream>
#include <algorithm>

// Define M_PI if not available
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Mock SDL2 definitions for compilation when SDL2 is not available
#ifndef SDL_QUIT
#define SDL_QUIT 0x100
#define SDL_KEYDOWN 0x300
#define SDL_MOUSEMOTION 0x400
#define SDL_WINDOWEVENT 0x200
#define SDL_WINDOWEVENT_FOCUS_GAINED 12
#define SDL_WINDOWEVENT_FOCUS_LOST 13
#define SDLK_ESCAPE 27

namespace agar {
    struct SDL_Event {
        int type;
        struct {
            struct {
                int sym;
            } keysym;
        } key;
        struct {
            int x, y;
        } motion;
        struct {
            int event;
        } window;
    };
}

// Mock SDL functions
inline int SDL_PollEvent(agar::SDL_Event* event) {
    // Return 0 to indicate no events
    (void)event; // Suppress unused parameter warning
    return 0;
}

inline int SDL_GetMouseState(int* x, int* y) {
    if (x) *x = 640;
    if (y) *y = 360;
    return 0;
}
#endif

namespace agar {

InputManager::InputManager()
    : m_hasFocus(true)
    , m_shouldQuit(false)
    , m_initialized(false)
    , m_lastMouseX(SCREEN_CENTER_X)
    , m_lastMouseY(SCREEN_CENTER_Y) {
    
    // Initialize input state
    m_currentInput.directionX = 0.0f;
    m_currentInput.directionY = 0.0f;
    m_currentInput.hasChanged = false;
    m_currentInput.sequenceNumber = 0;
    m_currentInput.lastSentTime = std::chrono::high_resolution_clock::now();
    
    m_previousInput = m_currentInput;
}

InputManager::~InputManager() {
    Shutdown();
}

bool InputManager::Initialize() {
    if (m_initialized) {
        return true;
    }
    
    // SDL should already be initialized by the main application
    // We just need to set up our initial state
    
    m_initialized = true;
    return true;
}

void InputManager::Shutdown() {
    if (!m_initialized) {
        return;
    }
    
    m_initialized = false;
}

bool InputManager::ProcessEvents() {
    if (!m_initialized) {
        return false;
    }
    
    SDL_Event event;
    bool eventsProcessed = false;
    
    while (SDL_PollEvent(&event)) {
        eventsProcessed = true;
        
        switch (event.type) {
            case SDL_QUIT:
                m_shouldQuit = true;
                break;
                
            case SDL_KEYDOWN:
                ProcessKeyDown(event.key.keysym.sym);
                break;
                
            case SDL_MOUSEMOTION:
                if (m_hasFocus) {
                    ProcessMouseMotion(event.motion.x, event.motion.y);
                }
                break;
                
            case SDL_WINDOWEVENT:
                ProcessWindowEvent(event.window.event);
                break;
                
            default:
                // Ignore other events
                break;
        }
    }
    
    // If we have focus, also check current mouse position
    // This ensures we get mouse position even without motion events
    if (m_hasFocus) {
        int mouseX, mouseY;
        SDL_GetMouseState(&mouseX, &mouseY);
        
        // Only process if position changed
        if (mouseX != m_lastMouseX || mouseY != m_lastMouseY) {
            ProcessMouseMotion(mouseX, mouseY);
        }
    }
    
    return eventsProcessed;
}

InputState InputManager::GetInputState() const {
    return m_currentInput;
}

bool InputManager::ShouldSendInput() const {
    if (!m_initialized || !m_hasFocus) {
        return false;
    }
    
    // Check if direction changed significantly
    if (m_currentInput.hasChanged) {
        return true;
    }
    
    // Check if enough time has passed (20 Hz maximum)
    auto now = std::chrono::high_resolution_clock::now();
    auto elapsed = std::chrono::duration<float>(now - m_currentInput.lastSentTime).count();
    
    return elapsed >= INPUT_SEND_INTERVAL;
}

void InputManager::MarkInputSent() {
    m_currentInput.hasChanged = false;
    m_currentInput.lastSentTime = std::chrono::high_resolution_clock::now();
    m_currentInput.sequenceNumber++;
    
    // Store as previous input for comparison
    m_previousInput = m_currentInput;
}

void InputManager::ProcessMouseMotion(int mouseX, int mouseY) {
    // Clamp mouse coordinates to window boundaries
    mouseX = std::clamp(mouseX, 0, WINDOW_WIDTH - 1);
    mouseY = std::clamp(mouseY, 0, WINDOW_HEIGHT - 1);
    
    m_lastMouseX = mouseX;
    m_lastMouseY = mouseY;
    
    // Calculate new direction
    CalculateDirection(mouseX, mouseY);
}

void InputManager::ProcessKeyDown(int keyCode) {
    switch (keyCode) {
        case SDLK_ESCAPE:
            m_shouldQuit = true;
            break;
            
        default:
            // Ignore other keys
            break;
    }
}

void InputManager::ProcessWindowEvent(int windowEvent) {
    switch (windowEvent) {
        case SDL_WINDOWEVENT_FOCUS_GAINED:
            m_hasFocus = true;
            break;
            
        case SDL_WINDOWEVENT_FOCUS_LOST:
            m_hasFocus = false;
            // Reset input when losing focus
            m_currentInput.directionX = 0.0f;
            m_currentInput.directionY = 0.0f;
            m_currentInput.hasChanged = true;
            break;
            
        default:
            // Ignore other window events
            break;
    }
}

void InputManager::CalculateDirection(int mouseX, int mouseY) {
    // Calculate direction vector from screen center to mouse position
    float dx = static_cast<float>(mouseX - SCREEN_CENTER_X);
    float dy = static_cast<float>(mouseY - SCREEN_CENTER_Y);
    
    // Normalize the direction vector
    NormalizeDirection(dx, dy);
    
    // Calculate angle difference from previous direction
    float currentAngle = std::atan2(dy, dx);
    float previousAngle = std::atan2(m_currentInput.directionY, m_currentInput.directionX);
    float angleDiff = CalculateAngleDifference(currentAngle, previousAngle);
    
    // Check if direction changed significantly
    bool significantChange = (angleDiff >= DIRECTION_CHANGE_THRESHOLD);
    
    // Update current input state
    m_currentInput.directionX = dx;
    m_currentInput.directionY = dy;
    
    // Mark as changed if significant change detected
    if (significantChange) {
        m_currentInput.hasChanged = true;
    }
}

float InputManager::CalculateAngleDifference(float angle1, float angle2) const {
    // Calculate the absolute difference between two angles
    float diff = std::abs(angle1 - angle2);
    
    // Handle wrap-around (angles are in radians, -π to π)
    if (diff > static_cast<float>(M_PI)) {
        diff = 2.0f * static_cast<float>(M_PI) - diff;
    }
    
    return diff;
}

void InputManager::NormalizeDirection(float& dx, float& dy) const {
    // Calculate magnitude
    float magnitude = std::sqrt(dx * dx + dy * dy);
    
    // Avoid division by zero
    if (magnitude > 0.0001f) {
        dx /= magnitude;
        dy /= magnitude;
    } else {
        // If magnitude is too small, set to zero vector
        dx = 0.0f;
        dy = 0.0f;
    }
}

} // namespace agar