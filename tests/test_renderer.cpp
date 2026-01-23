#include <iostream>
#include <cassert>
#include <vector>
#include <string>
#include <memory>
#include "../client/render.hpp"

using namespace agar;

// Test helper functions
void test_renderer_initialization() {
    std::cout << "Testing renderer initialization..." << std::endl;
    
    // Test default constructor
    Renderer renderer;
    assert(!renderer.IsInitialized());
    assert(renderer.GetWindowWidth() == 1280);
    assert(renderer.GetWindowHeight() == 720);
    
    // Test initialization
    bool result = renderer.Initialize();
    
    #ifdef SDL2_FOUND
    // With real SDL2, initialization might fail if no display available
    // This is acceptable in CI/headless environments
    if (result) {
        assert(renderer.IsInitialized());
    }
    #else
    // With mock SDL2, initialization should succeed
    assert(result);
    assert(renderer.IsInitialized());
    #endif
    
    // Test double initialization is safe
    bool second = renderer.Initialize();
    #ifndef SDL2_FOUND
    assert(second);
    assert(renderer.IsInitialized());
    #endif
    
    // Test shutdown
    renderer.Shutdown();
    assert(!renderer.IsInitialized());
    
    // Test multiple shutdowns are safe
    renderer.Shutdown();
    assert(!renderer.IsInitialized());
    
    std::cout << "✓ Renderer initialization tests passed" << std::endl;
}

void test_renderer_camera_system() {
    std::cout << "Testing renderer camera system..." << std::endl;
    
    Renderer renderer;
    renderer.Initialize();
    
    // Test default camera position
    SDL_Point center = renderer.WorldToScreen(0.0f, 0.0f);
    assert(center.x == 640); // WINDOW_WIDTH / 2
    assert(center.y == 360); // WINDOW_HEIGHT / 2
    
    // Test camera translation
    renderer.SetCamera(100.0f, 50.0f, 1.0f);
    
    SDL_Point origin = renderer.WorldToScreen(100.0f, 50.0f);
    assert(origin.x == 640); // Should be at screen center
    assert(origin.y == 360);
    
    SDL_Point offset = renderer.WorldToScreen(200.0f, 150.0f);
    assert(offset.x == 740); // 100 pixels right
    assert(offset.y == 460); // 100 pixels down
    
    // Test camera zoom
    renderer.SetCamera(0.0f, 0.0f, 2.0f);
    
    SDL_Point point = renderer.WorldToScreen(50.0f, 50.0f);
    assert(point.x == 740); // 50 * 2 + 640
    assert(point.y == 460); // 50 * 2 + 360
    
    // Test zoom clamping
    renderer.SetCamera(0.0f, 0.0f, 0.05f);
    SDL_Point point1 = renderer.WorldToScreen(10.0f, 10.0f);
    
    renderer.SetCamera(0.0f, 0.0f, 0.1f);
    SDL_Point point2 = renderer.WorldToScreen(10.0f, 10.0f);
    
    // Both should use minimum zoom of 0.1
    assert(point1.x == point2.x);
    assert(point1.y == point2.y);
    
    std::cout << "✓ Camera system tests passed" << std::endl;
}

void test_renderer_drawing_operations() {
    std::cout << "Testing renderer drawing operations..." << std::endl;
    
    Renderer renderer;
    renderer.Initialize();
    
    // Test frame management operations don't crash
    try {
        renderer.BeginFrame();
        renderer.EndFrame();
    } catch (...) {
        assert(false && "Frame operations should not throw");
    }
    
    // Test circle drawing operations don't crash
    SDL_Color testColor = {255, 0, 0, 255};
    
    try {
        renderer.DrawCircle(100, 100, 50, testColor);
        renderer.DrawFilledCircle(200, 200, 30, testColor);
        
        // Test edge cases
        renderer.DrawCircle(0, 0, 0, testColor); // Zero radius
        renderer.DrawCircle(-100, -100, 10, testColor); // Negative position
    } catch (...) {
        assert(false && "Drawing operations should not throw");
    }
    
    // Test world bounds drawing doesn't crash
    try {
        renderer.DrawWorldBounds(-1000.0f, -1000.0f, 1000.0f, 1000.0f);
        renderer.DrawWorldBounds(0.0f, 0.0f, 100.0f, 100.0f);
    } catch (...) {
        assert(false && "World bounds drawing should not throw");
    }
    
    std::cout << "✓ Drawing operations tests passed" << std::endl;
}

void test_renderer_constants() {
    std::cout << "Testing renderer constants..." << std::endl;
    
    // Test window dimensions
    assert(Renderer::WINDOW_WIDTH == 1280);
    assert(Renderer::WINDOW_HEIGHT == 720);
    
    // Test color constants
    assert(Renderer::PELLET_COLOR.r == 255);
    assert(Renderer::PELLET_COLOR.g == 255);
    assert(Renderer::PELLET_COLOR.b == 0);
    assert(Renderer::PELLET_COLOR.a == 255);
    
    assert(Renderer::PLAYER_COLOR.r == 0);
    assert(Renderer::PLAYER_COLOR.g == 255);
    assert(Renderer::PLAYER_COLOR.b == 0);
    assert(Renderer::PLAYER_COLOR.a == 255);
    
    assert(Renderer::LOCAL_PLAYER_COLOR.r == 0);
    assert(Renderer::LOCAL_PLAYER_COLOR.g == 0);
    assert(Renderer::LOCAL_PLAYER_COLOR.b == 255);
    assert(Renderer::LOCAL_PLAYER_COLOR.a == 255);
    
    std::cout << "✓ Constants tests passed" << std::endl;
}

void test_renderer_error_handling() {
    std::cout << "Testing renderer error handling..." << std::endl;
    
    Renderer renderer;
    
    // Test operations on uninitialized renderer are safe
    try {
        renderer.BeginFrame();
        renderer.EndFrame();
        renderer.SetCamera(0.0f, 0.0f, 1.0f);
        
        SDL_Color color = {255, 255, 255, 255};
        renderer.DrawCircle(100, 100, 50, color);
        renderer.DrawFilledCircle(100, 100, 50, color);
        renderer.DrawWorldBounds(0.0f, 0.0f, 100.0f, 100.0f);
    } catch (...) {
        assert(false && "Operations on uninitialized renderer should not throw");
    }
    
    // Test shutdown on uninitialized renderer is safe
    try {
        renderer.Shutdown();
    } catch (...) {
        assert(false && "Shutdown on uninitialized renderer should not throw");
    }
    
    std::cout << "✓ Error handling tests passed" << std::endl;
}

int main() {
    std::cout << "Running Renderer Unit Tests..." << std::endl;
    std::cout << "================================" << std::endl;
    
    try {
        test_renderer_initialization();
        test_renderer_camera_system();
        test_renderer_drawing_operations();
        test_renderer_constants();
        test_renderer_error_handling();
        
        std::cout << std::endl;
        std::cout << "All tests PASSED!" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "Test failed with unknown exception" << std::endl;
        return 1;
    }
}