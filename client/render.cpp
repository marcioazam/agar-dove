#include "render.hpp"
#include "game-state.hpp" // For Entity definition
#include <iostream>
#include <cmath>
#include <algorithm>

namespace agar {

// Define static color constants
const SDL_Color Renderer::PELLET_COLOR = {255, 255, 0, 255}; // Yellow
const SDL_Color Renderer::PLAYER_COLOR = {0, 255, 0, 255};   // Green
const SDL_Color Renderer::LOCAL_PLAYER_COLOR = {0, 0, 255, 255}; // Blue
const SDL_Color Renderer::BACKGROUND_COLOR = {0, 0, 0, 255}; // Black
const SDL_Color Renderer::BORDER_COLOR = {128, 128, 128, 255}; // Gray

// Camera implementation
Camera::Camera() 
    : m_x(0.0f), m_y(0.0f), m_zoom(BASE_ZOOM)
    , m_targetX(0.0f), m_targetY(0.0f), m_targetZoom(BASE_ZOOM)
    , m_worldMinX(0.0f), m_worldMinY(0.0f), m_worldMaxX(0.0f), m_worldMaxY(0.0f)
    , m_hasBounds(false)
{
}

void Camera::SetPosition(float x, float y) {
    m_x = x;
    m_y = y;
    m_targetX = x;
    m_targetY = y;
    ClampToWorldBounds();
}

void Camera::SetZoom(float zoom) {
    m_zoom = std::clamp(zoom, MIN_ZOOM, MAX_ZOOM);
    m_targetZoom = m_zoom;
}

void Camera::SetTarget(float x, float y) {
    m_targetX = x;
    m_targetY = y;
}

void Camera::SetWorldBounds(float minX, float minY, float maxX, float maxY) {
    m_worldMinX = minX;
    m_worldMinY = minY;
    m_worldMaxX = maxX;
    m_worldMaxY = maxY;
    m_hasBounds = true;
    ClampToWorldBounds();
}

void Camera::Update(float deltaTime) {
    // Smooth camera following
    float followFactor = 1.0f - std::exp(-FOLLOW_SPEED * deltaTime);
    m_x += (m_targetX - m_x) * followFactor;
    m_y += (m_targetY - m_y) * followFactor;
    
    // Smooth zoom changes
    float zoomFactor = 1.0f - std::exp(-ZOOM_SPEED * deltaTime);
    m_zoom += (m_targetZoom - m_zoom) * zoomFactor;
    
    ClampToWorldBounds();
}

void Camera::UpdateForPlayer(float playerX, float playerY, float playerMass, float deltaTime) {
    // Set target position to player position
    SetTarget(playerX, playerY);
    
    // Calculate zoom based on player mass
    float targetZoom = CalculateZoomForMass(playerMass);
    m_targetZoom = std::clamp(targetZoom, MIN_ZOOM, MAX_ZOOM);
    
    // Update camera with smooth following
    Update(deltaTime);
}

SDL_Point Camera::WorldToScreen(float worldX, float worldY, int screenWidth, int screenHeight) const {
    float screenX = (worldX - m_x) * m_zoom + screenWidth / 2.0f;
    float screenY = (worldY - m_y) * m_zoom + screenHeight / 2.0f;
    
    return {static_cast<int>(screenX), static_cast<int>(screenY)};
}

void Camera::ScreenToWorld(int screenX, int screenY, int screenWidth, int screenHeight, float& worldX, float& worldY) const {
    worldX = (screenX - screenWidth / 2.0f) / m_zoom + m_x;
    worldY = (screenY - screenHeight / 2.0f) / m_zoom + m_y;
}

void Camera::ClampToWorldBounds() {
    if (!m_hasBounds) {
        return;
    }
    
    // Calculate visible area at current zoom
    float halfViewWidth = (Renderer::WINDOW_WIDTH / 2.0f) / m_zoom;
    float halfViewHeight = (Renderer::WINDOW_HEIGHT / 2.0f) / m_zoom;
    
    // Calculate valid camera bounds
    float minValidX = m_worldMinX + halfViewWidth;
    float maxValidX = m_worldMaxX - halfViewWidth;
    float minValidY = m_worldMinY + halfViewHeight;
    float maxValidY = m_worldMaxY - halfViewHeight;
    
    // Only clamp if the world is larger than the view
    if (maxValidX >= minValidX) {
        m_x = std::clamp(m_x, minValidX, maxValidX);
        m_targetX = std::clamp(m_targetX, minValidX, maxValidX);
    } else {
        // World is smaller than view, center camera on world
        float worldCenterX = (m_worldMinX + m_worldMaxX) / 2.0f;
        m_x = worldCenterX;
        m_targetX = worldCenterX;
    }
    
    if (maxValidY >= minValidY) {
        m_y = std::clamp(m_y, minValidY, maxValidY);
        m_targetY = std::clamp(m_targetY, minValidY, maxValidY);
    } else {
        // World is smaller than view, center camera on world
        float worldCenterY = (m_worldMinY + m_worldMaxY) / 2.0f;
        m_y = worldCenterY;
        m_targetY = worldCenterY;
    }
}

float Camera::CalculateZoomForMass(float mass) const {
    // Larger players should see more of the world (lower zoom)
    // Smaller players should see less (higher zoom)
    float zoomFromMass = BASE_ZOOM - (mass * MASS_ZOOM_FACTOR);
    return std::clamp(zoomFromMass, MIN_ZOOM, MAX_ZOOM);
}

Renderer::Renderer() 
    : m_window(nullptr)
    , m_sdlRenderer(nullptr)
    , m_initialized(false)
    , m_cameraX(0.0f)
    , m_cameraY(0.0f)
    , m_cameraZoom(1.0f)
{
}

Renderer::~Renderer() {
    Shutdown();
}

bool Renderer::Initialize() {
    if (m_initialized) {
        return true;
    }
    
#ifdef SDL2_FOUND
    // Initialize SDL2 video subsystem
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        std::cerr << "SDL initialization failed: " << SDL_GetError() << std::endl;
        return false;
    }
    
    // Create window
    m_window = SDL_CreateWindow(
        "Agar-lite Client",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        WINDOW_WIDTH,
        WINDOW_HEIGHT,
        SDL_WINDOW_SHOWN
    );
    
    if (!m_window) {
        std::cerr << "Window creation failed: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return false;
    }
    
    // Create renderer with hardware acceleration and vsync
    m_sdlRenderer = SDL_CreateRenderer(
        m_window, 
        -1, 
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );
    
    if (!m_sdlRenderer) {
        std::cerr << "Renderer creation failed: " << SDL_GetError() << std::endl;
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
        SDL_Quit();
        return false;
    }
    
    // Set blend mode for alpha blending
    SDL_SetRenderDrawBlendMode(m_sdlRenderer, SDL_BLENDMODE_BLEND);
    
    m_initialized = true;
    std::cout << "Renderer initialized successfully" << std::endl;
    return true;
#else
    std::cout << "Renderer: SDL2 not available, using mock implementation" << std::endl;
    m_initialized = true;
    return true;
#endif
}

void Renderer::Shutdown() {
    if (!m_initialized) {
        return;
    }
    
#ifdef SDL2_FOUND
    if (m_sdlRenderer) {
        SDL_DestroyRenderer(m_sdlRenderer);
        m_sdlRenderer = nullptr;
    }
    
    if (m_window) {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }
    
    SDL_Quit();
#endif
    
    m_initialized = false;
    std::cout << "Renderer shutdown complete" << std::endl;
}

void Renderer::BeginFrame() {
    if (!m_initialized) {
        return;
    }
    
    // Clear screen to black
    SDL_SetRenderDrawColor(m_sdlRenderer, 
        BACKGROUND_COLOR.r, BACKGROUND_COLOR.g, BACKGROUND_COLOR.b, BACKGROUND_COLOR.a);
    SDL_RenderClear(m_sdlRenderer);
}

void Renderer::EndFrame() {
    if (!m_initialized) {
        return;
    }
    
    // Present the rendered frame
    SDL_RenderPresent(m_sdlRenderer);
}

void Renderer::SetCamera(float x, float y, float zoom) {
    // Legacy method for backward compatibility
    m_cameraX = x;
    m_cameraY = y;
    m_cameraZoom = std::max(0.1f, std::min(5.0f, zoom)); // Clamp zoom between 0.1 and 5.0
    
    // Also update the new camera system
    m_camera.SetPosition(x, y);
    m_camera.SetZoom(zoom);
}

SDL_Point Renderer::WorldToScreen(float worldX, float worldY) const {
    // Use the new camera system
    return m_camera.WorldToScreen(worldX, worldY, WINDOW_WIDTH, WINDOW_HEIGHT);
}

void Renderer::DrawCircle(int centerX, int centerY, int radius, SDL_Color color) {
    if (!m_initialized || radius <= 0) {
        return;
    }
    
    DrawCircleBresenham(centerX, centerY, radius, color);
}

void Renderer::DrawFilledCircle(int centerX, int centerY, int radius, SDL_Color color) {
    if (!m_initialized || radius <= 0) {
        return;
    }
    
    DrawFilledCircleBresenham(centerX, centerY, radius, color);
}

void Renderer::DrawEntity(const Entity& entity, uint32_t localPlayerId) {
    if (!m_initialized) {
        return;
    }
    
    // Transform world position to screen position using new camera system
    SDL_Point screenPos = m_camera.WorldToScreen(entity.x, entity.y, WINDOW_WIDTH, WINDOW_HEIGHT);
    
    // Calculate screen radius based on world radius and zoom
    int screenRadius = static_cast<int>(entity.radius * m_camera.GetZoom());
    
    // Skip if entity is completely outside screen bounds (culling)
    if (screenPos.x + screenRadius < 0 || screenPos.x - screenRadius >= WINDOW_WIDTH ||
        screenPos.y + screenRadius < 0 || screenPos.y - screenRadius >= WINDOW_HEIGHT) {
        return; // Culled for performance
    }
    
    // Choose color based on entity type and whether it's the local player
    SDL_Color color;
    if (entity.type == protocol::EntityType::PELLET) {
        color = PELLET_COLOR;
    } else if (entity.id == localPlayerId) {
        color = LOCAL_PLAYER_COLOR;
    } else {
        color = PLAYER_COLOR;
    }
    
    // Draw filled circle for the entity
    DrawFilledCircle(screenPos.x, screenPos.y, screenRadius, color);
}

void Renderer::DrawWorldBounds(float minX, float minY, float maxX, float maxY) {
    if (!m_initialized) {
        return;
    }
    
    // Transform world bounds to screen coordinates using new camera system
    SDL_Point topLeft = m_camera.WorldToScreen(minX, minY, WINDOW_WIDTH, WINDOW_HEIGHT);
    SDL_Point topRight = m_camera.WorldToScreen(maxX, minY, WINDOW_WIDTH, WINDOW_HEIGHT);
    SDL_Point bottomLeft = m_camera.WorldToScreen(minX, maxY, WINDOW_WIDTH, WINDOW_HEIGHT);
    SDL_Point bottomRight = m_camera.WorldToScreen(maxX, maxY, WINDOW_WIDTH, WINDOW_HEIGHT);
    
    // Set border color
    SDL_SetRenderDrawColor(m_sdlRenderer, 
        BORDER_COLOR.r, BORDER_COLOR.g, BORDER_COLOR.b, BORDER_COLOR.a);
    
    // Draw border lines
    SDL_RenderDrawLine(m_sdlRenderer, topLeft.x, topLeft.y, topRight.x, topRight.y);       // Top
    SDL_RenderDrawLine(m_sdlRenderer, topRight.x, topRight.y, bottomRight.x, bottomRight.y); // Right
    SDL_RenderDrawLine(m_sdlRenderer, bottomRight.x, bottomRight.y, bottomLeft.x, bottomLeft.y); // Bottom
    SDL_RenderDrawLine(m_sdlRenderer, bottomLeft.x, bottomLeft.y, topLeft.x, topLeft.y);     // Left
}

void Renderer::DrawCircleBresenham(int centerX, int centerY, int radius, SDL_Color color) {
    if (radius <= 0) return;
    
    SDL_SetRenderDrawColor(m_sdlRenderer, color.r, color.g, color.b, color.a);
    
    int x = 0;
    int y = radius;
    int d = 3 - 2 * radius;
    
    while (y >= x) {
        // Draw 8 octants of the circle
        SDL_RenderDrawPoint(m_sdlRenderer, centerX + x, centerY + y);
        SDL_RenderDrawPoint(m_sdlRenderer, centerX - x, centerY + y);
        SDL_RenderDrawPoint(m_sdlRenderer, centerX + x, centerY - y);
        SDL_RenderDrawPoint(m_sdlRenderer, centerX - x, centerY - y);
        SDL_RenderDrawPoint(m_sdlRenderer, centerX + y, centerY + x);
        SDL_RenderDrawPoint(m_sdlRenderer, centerX - y, centerY + x);
        SDL_RenderDrawPoint(m_sdlRenderer, centerX + y, centerY - x);
        SDL_RenderDrawPoint(m_sdlRenderer, centerX - y, centerY - x);
        
        x++;
        if (d > 0) {
            y--;
            d = d + 4 * (x - y) + 10;
        } else {
            d = d + 4 * x + 6;
        }
    }
}

void Renderer::DrawFilledCircleBresenham(int centerX, int centerY, int radius, SDL_Color color) {
    if (radius <= 0) return;
    
    SDL_SetRenderDrawColor(m_sdlRenderer, color.r, color.g, color.b, color.a);
    
    // Optimized filled circle using horizontal lines
    int x = 0;
    int y = radius;
    int d = 3 - 2 * radius;
    
    // Draw initial horizontal lines
    SDL_RenderDrawLine(m_sdlRenderer, centerX - radius, centerY, centerX + radius, centerY);
    
    while (y > x) {
        x++;
        if (d > 0) {
            y--;
            d = d + 4 * (x - y) + 10;
        } else {
            d = d + 4 * x + 6;
        }
        
        // Draw horizontal lines for each y level
        SDL_RenderDrawLine(m_sdlRenderer, centerX - x, centerY + y, centerX + x, centerY + y);
        SDL_RenderDrawLine(m_sdlRenderer, centerX - x, centerY - y, centerX + x, centerY - y);
        
        if (x != y) {
            SDL_RenderDrawLine(m_sdlRenderer, centerX - y, centerY + x, centerX + y, centerY + x);
            SDL_RenderDrawLine(m_sdlRenderer, centerX - y, centerY - x, centerX + y, centerY - x);
        }
    }
}

bool Renderer::IsPointInScreen(int x, int y) const {
    return x >= 0 && x < WINDOW_WIDTH && y >= 0 && y < WINDOW_HEIGHT;
}

} // namespace agar