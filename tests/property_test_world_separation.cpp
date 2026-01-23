/**
 * @file property_test_world_separation.cpp
 * @brief Property-based tests for world component separation
 * 
 * **Validates: Requirements 2.1, 2.2, 2.3, 2.4, 2.5**
 * 
 * This test suite validates that world management components maintain proper
 * single responsibility principle with clear separation of concerns between
 * WorldState, EntityManager, and SpatialManager.
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../src/core/world_state.hpp"
#include "../src/core/entity_manager.hpp"
#include "../src/core/spatial_manager.hpp"
#include "../src/core/world_manager.hpp"
#include <memory>
#include <vector>
#include <set>
#include <string>

using namespace agar;

/**
 * @brief Property 2: Single Responsibility Enforcement
 * 
 * **Validates: Requirements 2.1, 2.2, 2.3, 2.4, 2.5**
 * 
 * This property ensures that world management components maintain proper
 * single responsibility:
 * - WorldState manages only world configuration and boundaries
 * - EntityManager manages only entity lifecycle
 * - SpatialManager manages only spatial operations
 * - Each component has focused, non-overlapping responsibilities
 * - Components can operate independently within their domain
 */

namespace {

/**
 * @brief Test component responsibility boundaries
 */
struct ComponentResponsibilityTest {
    std::unique_ptr<WorldState> worldState;
    std::unique_ptr<EntityManager> entityManager;
    std::unique_ptr<SpatialManager> spatialManager;
    
    ComponentResponsibilityTest() {
        WorldConfig config;
        config.width = 1000;
        config.height = 1000;
        config.pelletCount = 100;
        config.cellSize = 50.0f;
        
        worldState = std::make_unique<WorldState>(config);
        entityManager = std::make_unique<EntityManager>();
        spatialManager = std::make_unique<SpatialManager>();
        
        // Initialize spatial manager
        spatialManager->initialize(config.cellSize, 
                                 worldState->getWorldMin(), 
                                 worldState->getWorldMax());
    }
};

/**
 * @brief Generate valid entity creation parameters
 */
EntityCreationParams generateValidEntityParams(uint32_t id, const Vec2& position) {
    EntityCreationParams params;
    params.id = id;
    params.position = position;
    params.mass = 10.0f;
    params.name = "TestEntity" + std::to_string(id);
    return params;
}

/**
 * @brief Check if WorldState maintains single responsibility
 */
bool validateWorldStateResponsibility(const WorldState& worldState) {
    // WorldState should only handle:
    // 1. World configuration
    // 2. World boundaries
    // 3. Position validation
    // 4. Random position generation
    // 5. World statistics
    
    // Test configuration access
    const auto& config = worldState.getConfig();
    if (!config.isValid()) {
        return false;
    }
    
    // Test boundary calculations
    Vec2 worldMin = worldState.getWorldMin();
    Vec2 worldMax = worldState.getWorldMax();
    if (!worldMin.isValid() || !worldMax.isValid()) {
        return false;
    }
    
    // Test position validation
    Vec2 validPos(config.width / 2.0f, config.height / 2.0f);
    Vec2 invalidPos(-100.0f, -100.0f);
    
    if (!worldState.isValidPosition(validPos) || worldState.isValidPosition(invalidPos)) {
        return false;
    }
    
    // Test position clamping
    Vec2 clampedPos = worldState.clampToWorldBounds(invalidPos);
    if (!worldState.isValidPosition(clampedPos)) {
        return false;
    }
    
    // WorldState should NOT handle:
    // - Entity creation/management
    // - Spatial indexing
    // - Collision detection
    
    return true;
}

/**
 * @brief Check if EntityManager maintains single responsibility
 */
bool validateEntityManagerResponsibility(EntityManager& entityManager) {
    // EntityManager should only handle:
    // 1. Entity creation
    // 2. Entity storage and retrieval
    // 3. Entity lifecycle management
    // 4. Entity validation
    
    // Test entity creation
    EntityCreationParams playerParams = generateValidEntityParams(1, Vec2(100.0f, 100.0f));
    auto playerResult = entityManager.createPlayer(playerParams);
    if (!playerResult.isSuccess()) {
        return false;
    }
    
    EntityCreationParams pelletParams = generateValidEntityParams(2, Vec2(200.0f, 200.0f));
    auto pelletResult = entityManager.createPellet(pelletParams);
    if (!pelletResult.isSuccess()) {
        return false;
    }
    
    // Test entity retrieval
    Player* player = entityManager.getPlayer(1);
    Pellet* pellet = entityManager.getPellet(2);
    if (!player || !pellet) {
        return false;
    }
    
    // Test entity counting
    if (entityManager.getEntityCount() != 2) {
        return false;
    }
    
    // Test entity validation
    auto validationResult = entityManager.validateEntities();
    if (!validationResult.isSuccess()) {
        return false;
    }
    
    // EntityManager should NOT handle:
    // - World boundaries
    // - Spatial indexing
    // - Collision detection
    
    return true;
}

/**
 * @brief Check if SpatialManager maintains single responsibility
 */
bool validateSpatialManagerResponsibility(SpatialManager& spatialManager, EntityManager& entityManager) {
    // SpatialManager should only handle:
    // 1. Spatial indexing
    // 2. Area queries
    // 3. Collision detection
    // 4. Position occupancy checks
    
    // Get entities from entity manager
    auto players = entityManager.getAllPlayers();
    auto pellets = entityManager.getAllPellets();
    
    // Test spatial indexing
    for (Player* player : players) {
        auto insertResult = spatialManager.insertEntity(player);
        if (!insertResult.isSuccess()) {
            return false;
        }
    }
    
    for (Pellet* pellet : pellets) {
        auto insertResult = spatialManager.insertEntity(pellet);
        if (!insertResult.isSuccess()) {
            return false;
        }
    }
    
    // Test area queries
    SpatialQueryParams queryParams;
    queryParams.center = Vec2(150.0f, 150.0f);
    queryParams.radius = 100.0f;
    queryParams.maxResults = 10;
    
    auto queryResult = spatialManager.queryArea(queryParams);
    if (!queryResult.isSuccess()) {
        return false;
    }
    
    // Test collision detection
    if (!players.empty()) {
        CollisionParams collisionParams;
        collisionParams.entityId = players[0]->getId();
        collisionParams.targetType = EntityType::PELLET;
        
        auto collisionResult = spatialManager.detectCollisions(collisionParams);
        if (!collisionResult.isSuccess()) {
            return false;
        }
    }
    
    // Test position occupancy
    auto occupancyResult = spatialManager.isPositionOccupied(Vec2(100.0f, 100.0f), 10.0f);
    if (!occupancyResult.isSuccess()) {
        return false;
    }
    
    // SpatialManager should NOT handle:
    // - Entity creation/destruction
    // - World configuration
    // - Entity lifecycle management
    
    return true;
}

/**
 * @brief Check component independence
 */
bool validateComponentIndependence() {
    // Each component should be able to operate independently
    // within its domain without requiring other components
    
    // Test WorldState independence
    WorldConfig config;
    config.width = 500;
    config.height = 500;
    
    try {
        WorldState independentWorldState(config);
        
        // Should be able to perform all world state operations
        Vec2 pos = independentWorldState.generateRandomPosition(10.0f);
        bool valid = independentWorldState.isValidPosition(pos);
        Vec2 clamped = independentWorldState.clampToWorldBounds(Vec2(-10.0f, -10.0f));
        
        if (!valid || !independentWorldState.isValidPosition(clamped)) {
            return false;
        }
    } catch (...) {
        return false;
    }
    
    // Test EntityManager independence
    try {
        EntityManager independentEntityManager;
        
        // Should be able to perform entity operations
        EntityCreationParams params = generateValidEntityParams(100, Vec2(50.0f, 50.0f));
        auto result = independentEntityManager.createPlayer(params);
        
        if (!result.isSuccess()) {
            return false;
        }
        
        if (independentEntityManager.getEntityCount() != 1) {
            return false;
        }
    } catch (...) {
        return false;
    }
    
    // Test SpatialManager independence (after initialization)
    try {
        SpatialManager independentSpatialManager;
        auto initResult = independentSpatialManager.initialize(50.0f, Vec2(0, 0), Vec2(500, 500));
        
        if (!initResult.isSuccess()) {
            return false;
        }
        
        // Should be able to perform spatial operations
        auto posResult = independentSpatialManager.findValidSpawnPosition(5.0f);
        if (!posResult.isSuccess()) {
            return false;
        }
    } catch (...) {
        return false;
    }
    
    return true;
}

/**
 * @brief Check component interface clarity
 */
bool validateComponentInterfaces() {
    ComponentResponsibilityTest test;
    
    // Each component should have clear, focused interfaces
    
    // WorldState interface should be focused on world properties
    const auto& config = test.worldState->getConfig();
    Vec2 worldMin = test.worldState->getWorldMin();
    Vec2 worldMax = test.worldState->getWorldMax();
    WorldStateStats stats = test.worldState->getStats();
    
    if (!config.isValid() || !worldMin.isValid() || !worldMax.isValid()) {
        return false;
    }
    
    // EntityManager interface should be focused on entity lifecycle
    EntityCreationParams params = generateValidEntityParams(1, Vec2(100.0f, 100.0f));
    auto createResult = test.entityManager->createPlayer(params);
    if (!createResult.isSuccess()) {
        return false;
    }
    
    auto entityStats = test.entityManager->getStats();
    if (entityStats.playersCreated != 1) {
        return false;
    }
    
    // SpatialManager interface should be focused on spatial operations
    Player* player = createResult.getValue();
    auto insertResult = test.spatialManager->insertEntity(player);
    if (!insertResult.isSuccess()) {
        return false;
    }
    
    auto spatialStats = test.spatialManager->getStats();
    if (spatialStats.totalEntities != 1) {
        return false;
    }
    
    return true;
}

} // anonymous namespace

TEST_CASE("Property 2: Single Responsibility Enforcement", "[property][world][separation]") {
    
    SECTION("World components maintain single responsibility") {
        ComponentResponsibilityTest test;
        
        // Test each component's responsibility boundaries
        REQUIRE(validateWorldStateResponsibility(*test.worldState));
        REQUIRE(validateEntityManagerResponsibility(*test.entityManager));
        REQUIRE(validateSpatialManagerResponsibility(*test.spatialManager, *test.entityManager));
    }
    
    SECTION("Components operate independently") {
        REQUIRE(validateComponentIndependence());
    }
    
    SECTION("Component interfaces are clear and focused") {
        REQUIRE(validateComponentInterfaces());
    }
    
    SECTION("Property-based test for component separation") {
        auto separationProperty = rc::check("World components maintain separation", []() {
            // Generate test parameters
            auto worldWidth = *rc::gen::inRange(200, 2000);
            auto worldHeight = *rc::gen::inRange(200, 2000);
            auto pelletCount = *rc::gen::inRange(10, 500);
            auto cellSize = *rc::gen::inRange(20.0f, 200.0f);
            
            // Create configuration
            WorldConfig config;
            config.width = worldWidth;
            config.height = worldHeight;
            config.pelletCount = pelletCount;
            config.cellSize = cellSize;
            
            RC_PRE(config.isValid());
            
            // Test component creation and basic operations
            try {
                // WorldState should handle world properties
                WorldState worldState(config);
                RC_ASSERT(worldState.getConfig().width == worldWidth);
                RC_ASSERT(worldState.getConfig().height == worldHeight);
                
                Vec2 randomPos = worldState.generateRandomPosition(10.0f);
                RC_ASSERT(worldState.isValidPosition(randomPos));
                
                // EntityManager should handle entity lifecycle
                EntityManager entityManager;
                
                EntityCreationParams playerParams;
                playerParams.id = 1;
                playerParams.position = Vec2(worldWidth / 2.0f, worldHeight / 2.0f);
                playerParams.mass = 10.0f;
                playerParams.name = "TestPlayer";
                
                auto playerResult = entityManager.createPlayer(playerParams);
                RC_ASSERT(playerResult.isSuccess());
                RC_ASSERT(entityManager.getEntityCount() == 1);
                
                // SpatialManager should handle spatial operations
                SpatialManager spatialManager;
                auto initResult = spatialManager.initialize(cellSize, 
                                                          worldState.getWorldMin(), 
                                                          worldState.getWorldMax());
                RC_ASSERT(initResult.isSuccess());
                
                Player* player = playerResult.getValue();
                auto insertResult = spatialManager.insertEntity(player);
                RC_ASSERT(insertResult.isSuccess());
                
                // Test that each component focuses on its responsibility
                // WorldState: position validation
                Vec2 testPos(worldWidth + 100.0f, worldHeight + 100.0f);
                RC_ASSERT(!worldState.isValidPosition(testPos));
                Vec2 clampedPos = worldState.clampToWorldBounds(testPos);
                RC_ASSERT(worldState.isValidPosition(clampedPos));
                
                // EntityManager: entity retrieval
                Player* retrievedPlayer = entityManager.getPlayer(1);
                RC_ASSERT(retrievedPlayer != nullptr);
                RC_ASSERT(retrievedPlayer->getId() == 1);
                
                // SpatialManager: area queries
                SpatialQueryParams queryParams;
                queryParams.center = player->getPosition();
                queryParams.radius = 50.0f;
                queryParams.maxResults = 10;
                
                auto queryResult = spatialManager.queryArea(queryParams);
                RC_ASSERT(queryResult.isSuccess());
                
            } catch (const std::exception& e) {
                RC_FAIL("Component separation test failed: " + std::string(e.what()));
            }
        });
        
        REQUIRE(separationProperty.succeed);
    }
    
    SECTION("Integrated world manager maintains component separation") {
        // Test that WorldManager properly delegates to components
        // without violating single responsibility
        
        WorldConfig config;
        config.width = 800;
        config.height = 600;
        config.pelletCount = 50;
        config.cellSize = 40.0f;
        
        WorldManager worldManager(config);
        auto initResult = worldManager.initialize();
        REQUIRE(initResult.isSuccess());
        
        // Test that WorldManager delegates appropriately
        
        // World state operations should be delegated to WorldState
        REQUIRE(worldManager.isValidPosition(Vec2(400.0f, 300.0f)));
        REQUIRE(!worldManager.isValidPosition(Vec2(-100.0f, -100.0f)));
        
        Vec2 clamped = worldManager.clampToWorldBounds(Vec2(1000.0f, 1000.0f));
        REQUIRE(worldManager.isValidPosition(clamped));
        
        // Entity operations should be delegated to EntityManager
        auto playerResult = worldManager.addPlayer(1, "TestPlayer");
        REQUIRE(playerResult.isSuccess());
        
        Player* player = worldManager.getPlayer(1);
        REQUIRE(player != nullptr);
        REQUIRE(player->getId() == 1);
        
        // Spatial operations should be delegated to SpatialManager
        auto entities = worldManager.getEntitiesInArea(player->getPosition(), 100.0f);
        REQUIRE(!entities.empty()); // Should find pellets
        
        auto visibleEntities = worldManager.getVisibleEntities(1, 200.0f);
        REQUIRE(!visibleEntities.empty()); // Should find pellets
        
        // Validate that components maintain their boundaries
        auto validationResult = worldManager.validateWorldState();
        REQUIRE(validationResult.isSuccess());
    }
    
    SECTION("Component error handling maintains separation") {
        ComponentResponsibilityTest test;
        
        // Each component should handle its own errors appropriately
        
        // WorldState error handling
        WorldConfig invalidConfig;
        invalidConfig.width = 0; // Invalid
        
        try {
            WorldState invalidWorldState(invalidConfig);
            REQUIRE(false); // Should throw
        } catch (const std::exception&) {
            // Expected
        }
        
        // EntityManager error handling
        EntityCreationParams invalidParams;
        invalidParams.id = 0; // Invalid
        invalidParams.position = Vec2(100.0f, 100.0f);
        
        auto invalidResult = test.entityManager->createPlayer(invalidParams);
        REQUIRE(!invalidResult.isSuccess());
        
        // SpatialManager error handling
        SpatialQueryParams invalidQuery;
        invalidQuery.center = Vec2(0.0f, 0.0f);
        invalidQuery.radius = -10.0f; // Invalid
        
        auto invalidQueryResult = test.spatialManager->queryArea(invalidQuery);
        REQUIRE(!invalidQueryResult.isSuccess());
    }
}

/**
 * @brief Integration test for world component separation
 */
TEST_CASE("World component separation integration test", "[integration][world][separation]") {
    
    SECTION("Components work together while maintaining separation") {
        WorldConfig config;
        config.width = 1000;
        config.height = 1000;
        config.pelletCount = 100;
        config.cellSize = 50.0f;
        
        // Create components
        auto worldState = std::make_unique<WorldState>(config);
        auto entityManager = std::make_unique<EntityManager>();
        auto spatialManager = std::make_unique<SpatialManager>();
        
        // Initialize spatial manager with world boundaries
        auto initResult = spatialManager->initialize(config.cellSize, 
                                                   worldState->getWorldMin(), 
                                                   worldState->getWorldMax());
        REQUIRE(initResult.isSuccess());
        
        // Create entities through entity manager
        std::vector<uint32_t> playerIds;
        for (uint32_t i = 1; i <= 5; ++i) {
            Vec2 position = worldState->generateRandomPosition(20.0f);
            REQUIRE(worldState->isValidPosition(position));
            
            EntityCreationParams params = generateValidEntityParams(i, position);
            auto playerResult = entityManager->createPlayer(params);
            REQUIRE(playerResult.isSuccess());
            
            // Add to spatial index
            Player* player = playerResult.getValue();
            auto insertResult = spatialManager->insertEntity(player);
            REQUIRE(insertResult.isSuccess());
            
            playerIds.push_back(i);
        }
        
        // Test that each component maintains its responsibility
        
        // WorldState: world properties and validation
        REQUIRE(worldState->getEntityCount() == 0); // WorldState doesn't track entities
        REQUIRE(worldState->isValidPosition(Vec2(500.0f, 500.0f)));
        
        // EntityManager: entity lifecycle
        REQUIRE(entityManager->getEntityCount() == 5);
        for (uint32_t id : playerIds) {
            Player* player = entityManager->getPlayer(id);
            REQUIRE(player != nullptr);
            REQUIRE(player->getId() == id);
        }
        
        // SpatialManager: spatial operations
        auto spatialStats = spatialManager->getStats();
        REQUIRE(spatialStats.totalEntities == 5);
        
        // Test area queries
        SpatialQueryParams queryParams;
        queryParams.center = Vec2(500.0f, 500.0f);
        queryParams.radius = 1000.0f; // Large radius to find all entities
        queryParams.maxResults = 10;
        
        auto queryResult = spatialManager->queryArea(queryParams);
        REQUIRE(queryResult.isSuccess());
        REQUIRE(queryResult.getValue().size() == 5);
        
        // Test component validation
        auto worldValidation = worldState->validateState();
        REQUIRE(worldValidation.isSuccess());
        
        auto entityValidation = entityManager->validateEntities();
        REQUIRE(entityValidation.isSuccess());
        
        auto spatialValidation = spatialManager->validateSpatialIndex();
        REQUIRE(spatialValidation.isSuccess());
    }
}