/**
 * @file world_component_factory.cpp
 * @brief Implementation of world component factory
 */

#include "world_component_factory.hpp"
#include <iostream>

namespace agar {

// WorldComponentFactory implementation

Result<std::unique_ptr<IWorldState>, std::string> WorldComponentFactory::createWorldState(const WorldConfig& config) {
    if (enableValidation_) {
        auto validationResult = validateWorldConfig(config);
        if (!validationResult.isSuccess()) {
            return Result<std::unique_ptr<IWorldState>, std::string>::failure(
                "World config validation failed: " + validationResult.getError());
        }
    }
    
    try {
        auto worldState = std::make_unique<WorldState>(config);
        
        if (enableLogging_) {
            std::cout << "WorldComponentFactory: Created WorldState component" << std::endl;
        }
        
        return Result<std::unique_ptr<IWorldState>, std::string>::success(std::move(worldState));
    } catch (const std::exception& e) {
        return Result<std::unique_ptr<IWorldState>, std::string>::failure(
            "Failed to create WorldState: " + std::string(e.what()));
    }
}

Result<std::unique_ptr<IEntityManager>, std::string> WorldComponentFactory::createEntityManager() {
    try {
        auto entityManager = std::make_unique<EntityManager>();
        
        if (enableLogging_) {
            std::cout << "WorldComponentFactory: Created EntityManager component" << std::endl;
        }
        
        return Result<std::unique_ptr<IEntityManager>, std::string>::success(std::move(entityManager));
    } catch (const std::exception& e) {
        return Result<std::unique_ptr<IEntityManager>, std::string>::failure(
            "Failed to create EntityManager: " + std::string(e.what()));
    }
}

Result<std::unique_ptr<ISpatialManager>, std::string> WorldComponentFactory::createSpatialManager() {
    try {
        auto spatialManager = std::make_unique<SpatialManager>();
        
        if (enableLogging_) {
            std::cout << "WorldComponentFactory: Created SpatialManager component" << std::endl;
        }
        
        return Result<std::unique_ptr<ISpatialManager>, std::string>::success(std::move(spatialManager));
    } catch (const std::exception& e) {
        return Result<std::unique_ptr<ISpatialManager>, std::string>::failure(
            "Failed to create SpatialManager: " + std::string(e.what()));
    }
}

Result<WorldComponentFactory::WorldComponents, std::string> WorldComponentFactory::createWorldComponents(const WorldConfig& config) {
    WorldComponents components;
    
    // Create world state
    auto worldStateResult = createWorldState(config);
    if (!worldStateResult.isSuccess()) {
        return Result<WorldComponents, std::string>::failure(
            "Failed to create world state: " + worldStateResult.getError());
    }
    components.worldState = worldStateResult.getValue();
    
    // Create entity manager
    auto entityManagerResult = createEntityManager();
    if (!entityManagerResult.isSuccess()) {
        return Result<WorldComponents, std::string>::failure(
            "Failed to create entity manager: " + entityManagerResult.getError());
    }
    components.entityManager = entityManagerResult.getValue();
    
    // Create spatial manager
    auto spatialManagerResult = createSpatialManager();
    if (!spatialManagerResult.isSuccess()) {
        return Result<WorldComponents, std::string>::failure(
            "Failed to create spatial manager: " + spatialManagerResult.getError());
    }
    components.spatialManager = spatialManagerResult.getValue();
    
    // Setup component dependencies
    auto setupResult = setupComponentDependencies(components);
    if (!setupResult.isSuccess()) {
        return Result<WorldComponents, std::string>::failure(
            "Failed to setup component dependencies: " + setupResult.getError());
    }
    
    if (enableLogging_) {
        std::cout << "WorldComponentFactory: Created complete world component system" << std::endl;
    }
    
    return Result<WorldComponents, std::string>::success(std::move(components));
}

std::unique_ptr<IWorldComponentFactory> WorldComponentFactory::create(bool enableLogging, bool enableValidation) {
    auto factory = std::make_unique<WorldComponentFactory>();
    factory->enableLogging_ = enableLogging;
    factory->enableValidation_ = enableValidation;
    return factory;
}

// Private methods

Result<void, std::string> WorldComponentFactory::validateWorldConfig(const WorldConfig& config) const {
    if (!config.isValid()) {
        return Result<void, std::string>::failure("Invalid world configuration");
    }
    
    // Additional validation
    if (config.width < 100 || config.width > 32000) {
        return Result<void, std::string>::failure("World width must be between 100 and 32000");
    }
    
    if (config.height < 100 || config.height > 32000) {
        return Result<void, std::string>::failure("World height must be between 100 and 32000");
    }
    
    if (config.pelletCount < 100 || config.pelletCount > 50000) {
        return Result<void, std::string>::failure("Pellet count must be between 100 and 50000");
    }
    
    if (config.cellSize < 10.0f || config.cellSize > 1000.0f) {
        return Result<void, std::string>::failure("Cell size must be between 10.0 and 1000.0");
    }
    
    return Result<void, std::string>::success();
}

Result<void, std::string> WorldComponentFactory::setupComponentDependencies(WorldComponents& components) const {
    // Setup entity manager callback for spatial manager updates
    if (components.entityManager && components.spatialManager) {
        components.entityManager->setUpdateCallback(
            [spatialManager = components.spatialManager.get()](Entity* entity, const Vec2& oldPosition, const Vec2& newPosition) {
                auto result = spatialManager->updateEntity(entity, oldPosition, newPosition);
                if (!result.isSuccess()) {
                    std::cerr << "Warning: Failed to update entity in spatial index: " << result.getError() << std::endl;
                }
            });
    }
    
    // Setup spatial manager position generator from world state
    if (components.spatialManager && components.worldState) {
        components.spatialManager->setPositionGenerator(
            [worldState = components.worldState.get()](float margin) -> Vec2 {
                return worldState->generateRandomPosition(margin);
            });
    }
    
    return Result<void, std::string>::success();
}

// MockWorldComponentFactory implementation

Result<std::unique_ptr<IWorldState>, std::string> MockWorldComponentFactory::createWorldState(const WorldConfig& config) {
    if (shouldFail_) {
        return Result<std::unique_ptr<IWorldState>, std::string>::failure(errorMessage_);
    }
    
    // Return a real WorldState for now - in a full implementation, this would be a mock
    try {
        auto worldState = std::make_unique<WorldState>(config);
        return Result<std::unique_ptr<IWorldState>, std::string>::success(std::move(worldState));
    } catch (const std::exception& e) {
        return Result<std::unique_ptr<IWorldState>, std::string>::failure(
            "Mock WorldState creation failed: " + std::string(e.what()));
    }
}

Result<std::unique_ptr<IEntityManager>, std::string> MockWorldComponentFactory::createEntityManager() {
    if (shouldFail_) {
        return Result<std::unique_ptr<IEntityManager>, std::string>::failure(errorMessage_);
    }
    
    // Return a real EntityManager for now - in a full implementation, this would be a mock
    try {
        auto entityManager = std::make_unique<EntityManager>();
        return Result<std::unique_ptr<IEntityManager>, std::string>::success(std::move(entityManager));
    } catch (const std::exception& e) {
        return Result<std::unique_ptr<IEntityManager>, std::string>::failure(
            "Mock EntityManager creation failed: " + std::string(e.what()));
    }
}

Result<std::unique_ptr<ISpatialManager>, std::string> MockWorldComponentFactory::createSpatialManager() {
    if (shouldFail_) {
        return Result<std::unique_ptr<ISpatialManager>, std::string>::failure(errorMessage_);
    }
    
    // Return a real SpatialManager for now - in a full implementation, this would be a mock
    try {
        auto spatialManager = std::make_unique<SpatialManager>();
        return Result<std::unique_ptr<ISpatialManager>, std::string>::success(std::move(spatialManager));
    } catch (const std::exception& e) {
        return Result<std::unique_ptr<ISpatialManager>, std::string>::failure(
            "Mock SpatialManager creation failed: " + std::string(e.what()));
    }
}

Result<MockWorldComponentFactory::WorldComponents, std::string> MockWorldComponentFactory::createWorldComponents(const WorldConfig& config) {
    if (shouldFail_) {
        return Result<WorldComponents, std::string>::failure(errorMessage_);
    }
    
    WorldComponents components;
    
    // Create components using individual methods
    auto worldStateResult = createWorldState(config);
    if (!worldStateResult.isSuccess()) {
        return Result<WorldComponents, std::string>::failure(worldStateResult.getError());
    }
    components.worldState = worldStateResult.getValue();
    
    auto entityManagerResult = createEntityManager();
    if (!entityManagerResult.isSuccess()) {
        return Result<WorldComponents, std::string>::failure(entityManagerResult.getError());
    }
    components.entityManager = entityManagerResult.getValue();
    
    auto spatialManagerResult = createSpatialManager();
    if (!spatialManagerResult.isSuccess()) {
        return Result<WorldComponents, std::string>::failure(spatialManagerResult.getError());
    }
    components.spatialManager = spatialManagerResult.getValue();
    
    return Result<WorldComponents, std::string>::success(std::move(components));
}

void MockWorldComponentFactory::setMockBehavior(bool shouldFail, const std::string& errorMessage) {
    shouldFail_ = shouldFail;
    errorMessage_ = errorMessage;
}

} // namespace agar