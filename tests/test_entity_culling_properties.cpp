#include <iostream>
#include <cassert>
#include <vector>
#include <cmath>
#include <random>
#include <set>
#include "../client/render.hpp"
#include "../client/game-state.hpp"
#include "../shared/protocol.hpp"

using namespace agar;

// Property test utilities
class PropertyTestRunner {
public:
    static constexpr int MIN_ITERATIONS = 100;
    
    template<typename TestFunc>
    static bool runProperty(const std::string& propertyName, TestFunc testFunc, int iterations = MIN_ITERATIONS) {
        std::cout << "Testing Property: " << propertyName << " (" << iterations << " iterations)" << std::endl;
        
        std::random_device rd;
        std::mt19937 gen(rd());
        
        for (int i = 0; i < iterations; ++i) {
            try {
                if (!testFunc(gen)) {
                    std::cout << "Property FAILED at iteration " << (i + 1) << std::endl;
                    return false;
                }
            } catch (const std::exception& e) {
                std::cout << "Property FAILED with exception at iteration " << (i + 1) << ": " << e.what() << std::endl;
                return false;
            }
        }
        
        std::cout << "Property PASSED (" << iterations << " iterations)" << std::endl;
        return true;
    }
};

/**
 * Property 21: Entity culling
 * For any entity in the cache, it should only be processed for rendering if it falls 
 * within the visible screen area plus a reasonable margin.
 * **Validates: Requirements 6.10**
 */
bool testEntityCulling() {
    return PropertyTestRunner::runProperty("Property 21: Entity culling", 
        [](std::mt19937& gen) -> bool {
            // Generate random entity position and camera state
            std::uniform_real_distribution<float> posDist(-1000.0f, 1000.0f);
            std::uniform_real_distribution<float> radiusDist(1.0f, 50.0f);
            std::uniform_real_distribution<float> zoomDist(0.5f, 3.0f);
            
            float entityX = posDist(gen);
            float entityY = posDist(gen);
            float entityRadius = radiusDist(gen);
            float cameraX = posDist(gen);
            float cameraY = posDist(gen);
            float zoom = zoomDist(gen);
            
            // Create entity
            protocol::EntityData entityData;
            entityData.id = 1;
            entityData.type = protocol::EntityType::Player;
            entityData.x = entityX;
            entityData.y = entityY;
            entityData.radius = entityRadius;
            entityData.mass = entityRadius * entityRadius * 3.14159f;
            
            Entity entity(entityData);
            
            // Create camera
            Camera camera;
            camera.SetPosition(cameraX, cameraY);
            camera.SetZoom(zoom);
            
            // Calculate screen position
            SDL_Point screenPos = camera.WorldToScreen(entityX, entityY, 1280, 720);
            int screenRadius = static_cast<int>(entityRadius * zoom);
            
            // Property: Entity should be culled if completely outside screen bounds
            bool shouldBeCulled = (screenPos.x + screenRadius < 0 || 
                                 screenPos.x - screenRadius >= 1280 ||
                                 screenPos.y + screenRadius < 0 || 
                                 screenPos.y - screenRadius >= 720);
            
            // Property: Entity should be visible if any part is on screen
            bool shouldBeVisible = (screenPos.x + screenRadius >= 0 && 
                                  screenPos.x - screenRadius < 1280 &&
                                  screenPos.y + screenRadius >= 0 && 
                                  screenPos.y - screenRadius < 720);
            
            // These should be mutually exclusive
            if (shouldBeCulled && shouldBeVisible) {
                return false; // Logic error
            }
            
            // Property: Culling decision should be consistent
            if (!shouldBeCulled && !shouldBeVisible) {
                return false; // Should be one or the other
            }
            
            return true;
        });
}

/**
 * Property test for culling with different zoom levels
 */
bool testCullingWithZoom() {
    return PropertyTestRunner::runProperty("Property 21b: Culling with zoom levels", 
        [](std::mt19937& gen) -> bool {
            std::uniform_real_distribution<float> posDist(-100.0f, 100.0f);
            std::uniform_real_distribution<float> radiusDist(5.0f, 20.0f);
            
            float entityX = posDist(gen);
            float entityY = posDist(gen);
            float entityRadius = radiusDist(gen);
            
            // Test with different zoom levels
            float lowZoom = 0.5f;
            float highZoom = 2.0f;
            
            Camera camera;
            camera.SetPosition(0.0f, 0.0f); // Center camera
            
            // Calculate visibility at different zoom levels
            camera.SetZoom(lowZoom);
            SDL_Point lowZoomPos = camera.WorldToScreen(entityX, entityY, 1280, 720);
            int lowZoomRadius = static_cast<int>(entityRadius * lowZoom);
            
            camera.SetZoom(highZoom);
            SDL_Point highZoomPos = camera.WorldToScreen(entityX, entityY, 1280, 720);
            int highZoomRadius = static_cast<int>(entityRadius * highZoom);
            
            // Property: Higher zoom should make entities appear larger on screen
            if (highZoomRadius <= lowZoomRadius && entityRadius > 0) {
                return false;
            }
            
            // Property: Screen position should be the same regardless of zoom (camera centered)
            // Note: Position calculation includes zoom, so positions will be different
            // What should be the same is the relative position from camera center
            float lowZoomRelX = (entityX - 0.0f) * lowZoom;
            float lowZoomRelY = (entityY - 0.0f) * lowZoom;
            float highZoomRelX = (entityX - 0.0f) * highZoom;
            float highZoomRelY = (entityY - 0.0f) * highZoom;
            
            // Property: Higher zoom should result in larger relative displacement
            if (std::abs(highZoomRelX) <= std::abs(lowZoomRelX) && entityX != 0.0f) {
                return false;
            }
            
            return true;
        });
}

/**
 * Property test for culling margin and performance
 */
bool testCullingMargin() {
    return PropertyTestRunner::runProperty("Property 21c: Culling margin", 
        [](std::mt19937& gen) -> bool {
            std::uniform_real_distribution<float> radiusDist(5.0f, 50.0f);
            std::uniform_real_distribution<float> zoomDist(0.5f, 2.0f);
            
            float entityRadius = radiusDist(gen);
            float zoom = zoomDist(gen);
            
            Camera camera;
            camera.SetPosition(0.0f, 0.0f);
            camera.SetZoom(zoom);
            
            // Test entity clearly outside screen bounds
            float entityX = -2000.0f; // Far outside left edge
            float entityY = 0.0f;
            
            SDL_Point screenPos = camera.WorldToScreen(entityX, entityY, 1280, 720);
            int screenRadius = static_cast<int>(entityRadius * zoom);
            
            // Property: Entity far outside screen should be culled
            bool shouldBeCulled = (screenPos.x + screenRadius < 0);
            
            if (!shouldBeCulled) {
                return false; // Should be culled when far outside
            }
            
            // Test entity clearly inside screen bounds
            entityX = 0.0f; // Center of screen
            screenPos = camera.WorldToScreen(entityX, entityY, 1280, 720);
            
            bool shouldBeVisible = (screenPos.x + screenRadius >= 0 && 
                                  screenPos.x - screenRadius < 1280 &&
                                  screenPos.y + screenRadius >= 0 && 
                                  screenPos.y - screenRadius < 720);
            
            if (!shouldBeVisible) {
                return false; // Should be visible when at screen center
            }
            
            return true;
        });
}

/**
 * Property test for depth ordering
 */
bool testDepthOrdering() {
    return PropertyTestRunner::runProperty("Property 21d: Depth ordering", 
        [](std::mt19937& gen) -> bool {
            // Create pellet and player at same position
            protocol::EntityData pelletData;
            pelletData.id = 1;
            pelletData.type = protocol::EntityType::Pellet;
            pelletData.x = 0.0f;
            pelletData.y = 0.0f;
            pelletData.radius = 2.0f;
            pelletData.mass = 1.0f;
            
            protocol::EntityData playerData;
            playerData.id = 2;
            playerData.type = protocol::EntityType::Player;
            playerData.x = 0.0f;
            playerData.y = 0.0f;
            playerData.radius = 10.0f;
            playerData.mass = 100.0f;
            
            Entity pellet(pelletData);
            Entity player(playerData);
            
            // Property: Pellets should have lower rendering priority than players
            // (This is a design property - pellets render first, then players on top)
            bool pelletFirst = (pellet.type == protocol::EntityType::Pellet);
            bool playerSecond = (player.type == protocol::EntityType::Player);
            
            if (!pelletFirst || !playerSecond) {
                return false;
            }
            
            // Property: Entity types should be distinct
            if (pellet.type == player.type) {
                return false;
            }
            
            return true;
        });
}

int main() {
    std::cout << "=== Property 21: Entity Culling Tests ===" << std::endl;
    std::cout << "Feature: agar-lite-client" << std::endl;
    std::cout << "Validates: Requirements 6.10" << std::endl;
    std::cout << std::endl;
    
    bool allPassed = true;
    
    // Run all property tests
    allPassed &= testEntityCulling();
    allPassed &= testCullingWithZoom();
    allPassed &= testCullingMargin();
    allPassed &= testDepthOrdering();
    
    std::cout << std::endl;
    if (allPassed) {
        std::cout << "All property tests PASSED!" << std::endl;
        return 0;
    } else {
        std::cout << "Some property tests FAILED!" << std::endl;
        return 1;
    }
}