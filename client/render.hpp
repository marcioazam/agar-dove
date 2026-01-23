#pragma once

#include <cstdint>
#include <memory>
#include <string>

#ifdef SDL2_FOUND
#include <SDL2/SDL.h>
#else
// Mock SDL2 types for compilation when SDL2 is not available
typedef struct SDL_Window SDL_Window;
typedef struct SDL_Renderer SDL_Renderer;

struct SDL_Point {
    int x, y;
};

struct SDL_Color {
    uint8_t r, g, b, a;
};

// Mock SDL2 constants
#define SDL_INIT_VIDEO 0x00000020u
#define SDL_WINDOWPOS_CENTERED 0x2FFF0000u
#define SDL_WINDOW_SHOWN 0x00000004u
#define SDL_RENDERER_ACCELERATED 0x00000002u
#define SDL_RENDERER_PRESENTVSYNC 0x00000004u
#define SDL_BLENDMODE_BLEND 0x00000001u

// Mock SDL2 functions
inline int SDL_Init(uint32_t) { return -1; }
inline const char* SDL_GetError() { return "SDL2 not available"; }
inline SDL_Window* SDL_CreateWindow(const char*, int, int, int, int, uint32_t) { return nullptr; }
inline SDL_Renderer* SDL_CreateRenderer(SDL_Window*, int, uint32_t) { return nullptr; }
inline int SDL_SetRenderDrawBlendMode(SDL_Renderer*, int) { return 0; }
inline int SDL_SetRenderDrawColor(SDL_Renderer*, uint8_t, uint8_t, uint8_t, uint8_t) { return 0; }
inline int SDL_RenderClear(SDL_Renderer*) { return 0; }
inline void SDL_RenderPresent(SDL_Renderer*) {}
inline int SDL_RenderDrawPoint(SDL_Renderer*, int, int) { return 0; }
inline int SDL_RenderDrawLine(SDL_Renderer*, int, int, int, int) { return 0; }
inline void SDL_DestroyRenderer(SDL_Renderer*) {}
inline void SDL_DestroyWindow(SDL_Window*) {}
inline void SDL_Quit() {}
#endif

namespace agar {

struct Entity; // Forward declaration

/**
 * Camera system for following the player and managing view transforms
 */
class Camera {
public:
    Camera();
    
    // Camera control
    void SetPosition(float x, float y);
    void SetZoom(float zoom);
    void SetTarget(float x, float y);
    void SetWorldBounds(float minX, float minY, float maxX, float maxY);
    
    // Update camera (call each frame)
    void Update(float deltaTime);
    void UpdateForPlayer(float playerX, float playerY, float playerMass, float deltaTime);
    
    // Getters
    float GetX() const { return m_x; }
    float GetY() const { return m_y; }
    float GetZoom() const { return m_zoom; }
    float GetTargetX() const { return m_targetX; }
    float GetTargetY() const { return m_targetY; }
    
    // Transform utilities
    SDL_Point WorldToScreen(float worldX, float worldY, int screenWidth, int screenHeight) const;
    void ScreenToWorld(int screenX, int screenY, int screenWidth, int screenHeight, float& worldX, float& worldY) const;
    
private:
    // Current camera state
    float m_x, m_y;           // Current position
    float m_zoom;             // Current zoom level
    
    // Target state for smooth following
    float m_targetX, m_targetY; // Target position
    float m_targetZoom;         // Target zoom
    
    // World bounds
    float m_worldMinX, m_worldMinY, m_worldMaxX, m_worldMaxY;
    bool m_hasBounds;
    
    // Camera behavior constants
    static constexpr float FOLLOW_SPEED = 5.0f;        // Camera following speed
    static constexpr float ZOOM_SPEED = 3.0f;          // Zoom change speed
    static constexpr float MIN_ZOOM = 0.3f;            // Minimum zoom level
    static constexpr float MAX_ZOOM = 3.0f;            // Maximum zoom level
    static constexpr float BASE_ZOOM = 1.0f;           // Base zoom level
    static constexpr float MASS_ZOOM_FACTOR = 0.01f;   // How much mass affects zoom
    
    // Helper methods
    void ClampToWorldBounds();
    float CalculateZoomForMass(float mass) const;
};

/**
 * SDL2-based renderer for the Agar-lite client
 * Handles window creation, rendering loop, and basic drawing operations
 */
class Renderer {
public:
    Renderer();
    ~Renderer();
    
    // Core lifecycle
    bool Initialize();
    void Shutdown();
    
    // Frame management
    void BeginFrame();
    void EndFrame();
    
    // Camera and transform
    Camera& GetCamera() { return m_camera; }
    const Camera& GetCamera() const { return m_camera; }
    void SetCamera(float x, float y, float zoom); // Legacy method
    SDL_Point WorldToScreen(float worldX, float worldY) const;
    
    // Drawing operations
    void DrawCircle(int centerX, int centerY, int radius, SDL_Color color);
    void DrawFilledCircle(int centerX, int centerY, int radius, SDL_Color color);
    void DrawEntity(const Entity& entity, uint32_t localPlayerId = 0);
    void DrawWorldBounds(float minX, float minY, float maxX, float maxY);
    
    // Getters
    bool IsInitialized() const { return m_initialized; }
    int GetWindowWidth() const { return WINDOW_WIDTH; }
    int GetWindowHeight() const { return WINDOW_HEIGHT; }
    
    // Constants
    static constexpr int WINDOW_WIDTH = 1280;
    static constexpr int WINDOW_HEIGHT = 720;
    static const SDL_Color PELLET_COLOR;
    static const SDL_Color PLAYER_COLOR;
    static const SDL_Color LOCAL_PLAYER_COLOR;
    static const SDL_Color BACKGROUND_COLOR;
    static const SDL_Color BORDER_COLOR;
    
private:
    SDL_Window* m_window;
    SDL_Renderer* m_sdlRenderer;
    bool m_initialized;
    
    // Camera system
    Camera m_camera;
    
    // Legacy camera state (for backward compatibility)
    float m_cameraX;
    float m_cameraY;
    float m_cameraZoom;
    
    // Helper methods
    void DrawCircleBresenham(int centerX, int centerY, int radius, SDL_Color color);
    void DrawFilledCircleBresenham(int centerX, int centerY, int radius, SDL_Color color);
    bool IsPointInScreen(int x, int y) const;
};

} // namespace agar