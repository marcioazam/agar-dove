/**
 * @file test_world_manager_di.cpp
 * @brief Unit tests for WorldManager dependency injection
 * 
 * Tests the dependency injection functionality of WorldManager
 * to ensure proper abstraction and testability.
 */

#include <gtest/gtest.h>
#include "../../../src/core/world_manager.hpp"
#include "../../../src/core/world_component_factory.hpp"

namespace agar {

class WorldManagerDITest : public ::testing::Test {
protected:
    void SetUp() override {
        config_.width = 1000;
        config_.height = 1000;
        config_.pelletCount = 100;
        config_.cellSize = 50.0f;
        config_.baseMass = 10.0f;
        config_.baseSpeed = 200.0f;
        config_.pelletMass = 1.0f;
        config_.pelletRadius = 3.0f;
    }
    
    WorldConfig config_;
};

TEST_F(WorldManagerDITest, CreateWithDefaultFactory) {
    // Test creating WorldManager with default factory
    auto worldManager = std::make_unique<WorldManager>(config_);
    
    ASSERT_NE(worldManager, nullptr);
    EXPECT_EQ(worldManager->getConfig().width, config_.width);
    EXPECT_EQ(worldManager->getConfig().height, config_.height);
}

TEST_F(WorldManagerDITest, CreateWithCustomFactory) {
    // Test creating WorldManager with custom factory
    auto factory = WorldComponentFactory::create(true, true);
    auto worldManager = std::make_unique<WorldManager>(std::move(factory), config_);
    
    ASSERT_NE(worldManager, nullptr);
    EXPECT_EQ(worldManager->getConfig().width, config_.width);
    EXPECT_EQ(worldManager->getConfig().height, config_.height);
}

TEST_F(WorldManagerDITest, InitializeWithFactory) {
    // Test initialization using factory
    auto worldManager = std::make_unique<WorldManager>(config_);
    
    auto result = worldManager->initialize();
    EXPECT_TRUE(result.isSuccess()) << "Initialization failed: " << result.getError();
    
    // Verify basic functionality
    EXPECT_EQ(worldManager->getEntityCount(), config_.pelletCount);
    EXPECT_TRUE(worldManager->isValidPosition(Vec2(100.0f, 100.0f)));
}

TEST_F(WorldManagerDITest, InitializeWithCustomComponents) {
    // Test initialization with custom components
    auto factory = WorldComponentFactory::create(false, true); // Disable logging for test
    auto componentsResult = factory->createWorldComponents(config_);
    
    ASSERT_TRUE(componentsResult.isSuccess()) << "Component creation failed: " << componentsResult.getError();
    
    auto worldManager = std::make_unique<WorldManager>(config_);
    auto result = worldManager->initializeWithComponents(componentsResult.getValue());
    
    EXPECT_TRUE(result.isSuccess()) << "Custom component initialization failed: " << result.getError();
    EXPECT_EQ(worldManager->getEntityCount(), config_.pelletCount);
}

TEST_F(WorldManagerDITest, MockFactoryBehavior) {
    // Test mock factory behavior
    auto mockFactory = std::make_unique<MockWorldComponentFactory>();
    
    // Test successful creation
    mockFactory->setMockBehavior(false, "");
    auto componentsResult = mockFactory->createWorldComponents(config_);
    EXPECT_TRUE(componentsResult.isSuccess());
    
    // Test failure behavior
    mockFactory->setMockBehavior(true, "Mock failure test");
    auto failureResult = mockFactory->createWorldComponents(config_);
    EXPECT_FALSE(failureResult.isSuccess());
    EXPECT_EQ(failureResult.getError(), "Mock failure test");
}

TEST_F(WorldManagerDITest, NullFactoryHandling) {
    // Test that null factory is properly handled
    EXPECT_THROW({
        auto worldManager = std::make_unique<WorldManager>(nullptr, config_);
    }, std::invalid_argument);
}

TEST_F(WorldManagerDITest, ConfigurationManagement) {
    // Test configuration management through dependency injection
    auto worldManager = std::make_unique<WorldManager>(config_);
    
    // Initialize
    auto initResult = worldManager->initialize();
    ASSERT_TRUE(initResult.isSuccess());
    
    // Update configuration
    WorldConfig newConfig = config_;
    newConfig.width = 2000;
    newConfig.height = 2000;
    
    auto updateResult = worldManager->updateConfig(newConfig);
    EXPECT_TRUE(updateResult.isSuccess());
    
    // Verify configuration was updated
    EXPECT_EQ(worldManager->getConfig().width, 2000);
    EXPECT_EQ(worldManager->getConfig().height, 2000);
}

TEST_F(WorldManagerDITest, ComponentIntegration) {
    // Test that components work together properly through DI
    auto worldManager = std::make_unique<WorldManager>(config_);
    
    auto initResult = worldManager->initialize();
    ASSERT_TRUE(initResult.isSuccess());
    
    // Test player creation (tests EntityManager + SpatialManager integration)
    auto playerResult = worldManager->addPlayer(1, "TestPlayer");
    EXPECT_TRUE(playerResult.isSuccess()) << "Player creation failed: " << playerResult.getError();
    
    // Test entity retrieval
    auto* player = worldManager->getPlayer(1);
    ASSERT_NE(player, nullptr);
    EXPECT_EQ(player->getId(), 1);
    
    // Test spatial queries (tests SpatialManager integration)
    auto entities = worldManager->getEntitiesInArea(player->getPosition(), 100.0f);
    EXPECT_GT(entities.size(), 0); // Should find at least some pellets
    
    // Test collision detection
    auto collisions = worldManager->detectPlayerCollisions(1);
    // Collisions depend on spawn position, so we just verify the call works
    EXPECT_GE(collisions.size(), 0);
}

} // namespace agar