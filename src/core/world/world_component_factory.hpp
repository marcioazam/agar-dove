/**
 * @file world_component_factory.hpp
 * @brief Factory for creating world management components with dependency injection
 * 
 * Provides a factory interface for creating world components (WorldState, EntityManager, 
 * SpatialManager) with proper dependency injection and interface-based design.
 */

#pragma once

#include "world_state.hpp"
#include "entity_manager.hpp"
#include "spatial_manager.hpp"
#include "../../include/agar_server/result.hpp"
#include <memory>

namespace agar {

/**
 * @brief Interface for world component factory
 * 
 * Defines the contract for creating world management components
 * with proper dependency injection and configuration.
 */
class IWorldComponentFactory {
public:
    virtual ~IWorldComponentFactory() = default;
    
    /**
     * @brief Create world state component
     * @param config World configuration
     * @return Result containing world state instance or error
     */
    virtual Result<std::unique_ptr<IWorldState>, std::string> createWorldState(const WorldConfig& config) = 0;
    
    /**
     * @brief Create entity manager component
     * @return Result containing entity manager instance or error
     */
    virtual Result<std::unique_ptr<IEntityManager>, std::string> createEntityManager() = 0;
    
    /**
     * @brief Create spatial manager component
     * @return Result containing spatial manager instance or error
     */
    virtual Result<std::unique_ptr<ISpatialManager>, std::string> createSpatialManager() = 0;
    
    /**
     * @brief Create complete world management system
     * @param config World configuration
     * @return Result containing configured components or error
     */
    struct WorldComponents {
        std::unique_ptr<IWorldState> worldState;
        std::unique_ptr<IEntityManager> entityManager;
        std::unique_ptr<ISpatialManager> spatialManager;
    };
    
    virtual Result<WorldComponents, std::string> createWorldComponents(const WorldConfig& config) = 0;
};

/**
 * @brief Default implementation of world component factory
 * 
 * Creates concrete implementations of world components with proper
 * configuration and dependency setup.
 */
class WorldComponentFactory : public IWorldComponentFactory {
public:
    /**
     * @brief Create world component factory
     */
    WorldComponentFactory() = default;
    
    ~WorldComponentFactory() override = default;
    
    // IWorldComponentFactory implementation
    Result<std::unique_ptr<IWorldState>, std::string> createWorldState(const WorldConfig& config) override;
    Result<std::unique_ptr<IEntityManager>, std::string> createEntityManager() override;
    Result<std::unique_ptr<ISpatialManager>, std::string> createSpatialManager() override;
    Result<WorldComponents, std::string> createWorldComponents(const WorldConfig& config) override;
    
    /**
     * @brief Create world component factory with custom configuration
     * @param enableLogging Enable component logging
     * @param enableValidation Enable component validation
     * @return Configured factory instance
     */
    static std::unique_ptr<IWorldComponentFactory> create(bool enableLogging = true, 
                                                         bool enableValidation = true);

private:
    // Configuration
    bool enableLogging_ = true;
    bool enableValidation_ = true;
    
    /**
     * @brief Validate world configuration
     * @param config Configuration to validate
     * @return Result indicating validation success or error
     */
    Result<void, std::string> validateWorldConfig(const WorldConfig& config) const;
    
    /**
     * @brief Setup component dependencies
     * @param components Components to configure
     * @return Result indicating setup success or error
     */
    Result<void, std::string> setupComponentDependencies(WorldComponents& components) const;
};

/**
 * @brief Mock world component factory for testing
 * 
 * Creates mock implementations of world components for unit testing
 * and dependency injection testing.
 */
class MockWorldComponentFactory : public IWorldComponentFactory {
public:
    MockWorldComponentFactory() = default;
    ~MockWorldComponentFactory() override = default;
    
    // IWorldComponentFactory implementation
    Result<std::unique_ptr<IWorldState>, std::string> createWorldState(const WorldConfig& config) override;
    Result<std::unique_ptr<IEntityManager>, std::string> createEntityManager() override;
    Result<std::unique_ptr<ISpatialManager>, std::string> createSpatialManager() override;
    Result<WorldComponents, std::string> createWorldComponents(const WorldConfig& config) override;
    
    /**
     * @brief Set mock behavior for component creation
     * @param shouldFail If true, component creation will fail
     * @param errorMessage Error message to return on failure
     */
    void setMockBehavior(bool shouldFail, const std::string& errorMessage = "Mock failure");

private:
    bool shouldFail_ = false;
    std::string errorMessage_ = "Mock failure";
};

} // namespace agar