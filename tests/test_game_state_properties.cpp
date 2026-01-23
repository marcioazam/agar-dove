#include <iostream>
#include <cassert>
#include <random>
#include <chrono>
#include <vector>
#include <string>
#include <cmath>

#include "../client/game-state.hpp"
#include "../shared/protocol.hpp"

using namespace agar;
using namespace agar::protocol;

// Simple test framework (reused from other tests)
class TestFramework {
private:
    static int tests_run;
    static int tests_passed;
    static std::string current_test;

public:
    static void start_test(const std::string& name) {
        current_test = name;
        tests_run++;
        std::cout << "Running test: " << name << "... ";
    }
    
    static void assert_true(bool condition, const std::string& message = "") {
        if (!condition) {
            std::cout << "FAILED\n";
            std::cout << "  Assertion failed: " << message << std::endl;
            throw std::runtime_error("Test failed: " + current_test);
        }
    }
    
    static void pass_test() {
        tests_passed++;
        std::cout << "PASSED\n";
    }
    
    static void print_summary() {
        std::cout << "\n=== Test Summary ===\n";
        std::cout << "Tests run: " << tests_run << std::endl;
        std::cout << "Tests passed: " << tests_passed << std::endl;
        std::cout << "Tests failed: " << (tests_run - tests_passed) << std::endl;
        
        if (tests_passed == tests_run) {
            std::cout << "All tests PASSED!\n";
        } else {
            std::cout << "Some tests FAILED!\n";
        }
    }
    
    static bool all_tests_passed() {
        return tests_passed == tests_run;
    }
};

int TestFramework::tests_run = 0;
int TestFramework::tests_passed = 0;
std::string TestFramework::current_test = "";

// Random number generator for property tests
class RandomGenerator {
private:
    std::mt19937 gen;
    std::uniform_real_distribution<float> coord_dist;
    std::uniform_real_distribution<float> positive_dist;
    std::uniform_int_distribution<uint32_t> id_dist;
    std::uniform_int_distribution<int> type_dist;

public:
    RandomGenerator() : gen(std::chrono::steady_clock::now().time_since_epoch().count()),
                       coord_dist(-50000.0f, 50000.0f), // Within world bounds
                       positive_dist(0.1f, 1000.0f),    // Positive values for radius/mass
                       id_dist(1, UINT32_MAX),          // Valid entity IDs
                       type_dist(1, 2) {}               // EntityType::Pellet or Player
    
    float randomCoord() { return coord_dist(gen); }
    float randomPositive() { return positive_dist(gen); }
    uint32_t randomId() { return id_dist(gen); }
    
    EntityType randomEntityType() {
        return static_cast<EntityType>(type_dist(gen));
    }
    
    EntityData randomEntityData() {
        return EntityData(
            randomId(),
            randomEntityType(),
            randomCoord(),
            randomCoord(),
            randomPositive(),
            randomPositive()
        );
    }
    
    // Generate invalid entity data for testing
    EntityData invalidEntityData() {
        EntityData data = randomEntityData();
        
        // Randomly make it invalid in different ways
        int invalidType = gen() % 5;
        switch (invalidType) {
            case 0: data.id = 0; break;  // Invalid ID
            case 1: data.x = std::numeric_limits<float>::quiet_NaN(); break;  // NaN coordinate
            case 2: data.radius = -1.0f; break;  // Negative radius
            case 3: data.mass = -1.0f; break;    // Negative mass
            case 4: data.x = 200000.0f; break;   // Out of bounds coordinate
        }
        
        return data;
    }
};

// Property Test: Entity cache operations
// **Property 11: Entity cache operations**
// **Validates: Requirements 4.2, 4.3, 4.4**
void test_entity_cache_operations() {
    TestFramework::start_test("Property 11: Entity cache operations");
    
    RandomGenerator rng;
    const int iterations = 100;
    
    for (int i = 0; i < iterations; ++i) {
        GameStateManager gameState;
        
        // Create a snapshot with random entities
        SnapshotDelta snapshot;
        snapshot.type = MessageType::SnapshotDelta;
        snapshot.serverTick = i;
        
        // Generate random local player state
        EntityData localPlayer = rng.randomEntityData();
        localPlayer.id = 1; // Fixed local player ID
        snapshot.yourState = localPlayer;
        
        // Generate random entities to add
        std::vector<EntityData> entitiesToAdd;
        int numEntities = (rng.randomId() % 50) + 1; // 1-50 entities
        
        for (int j = 0; j < numEntities; ++j) {
            EntityData entity = rng.randomEntityData();
            // Ensure unique IDs and not same as local player
            entity.id = j + 2; // Start from 2 (local player is 1)
            entitiesToAdd.push_back(entity);
        }
        
        snapshot.added = entitiesToAdd;
        snapshot.updateCounts();
        
        // Process snapshot (add entities)
        gameState.ProcessSnapshot(snapshot);
        
        // Verify entities were added correctly
        TestFramework::assert_true(
            gameState.GetEntityCount() == entitiesToAdd.size(),
            "All entities should be added to cache"
        );
        
        TestFramework::assert_true(
            gameState.HasLocalPlayer(),
            "Local player should be set"
        );
        
        TestFramework::assert_true(
            gameState.GetLocalPlayerId() == localPlayer.id,
            "Local player ID should be correct"
        );
        
        // Verify each entity exists and has correct properties
        for (const auto& originalEntity : entitiesToAdd) {
            const Entity* cachedEntity = gameState.GetEntity(originalEntity.id);
            TestFramework::assert_true(
                cachedEntity != nullptr,
                "Added entity should exist in cache"
            );
            
            TestFramework::assert_true(
                cachedEntity->id == originalEntity.id &&
                std::abs(cachedEntity->x - originalEntity.x) < 1e-5f &&
                std::abs(cachedEntity->y - originalEntity.y) < 1e-5f &&
                std::abs(cachedEntity->radius - originalEntity.radius) < 1e-5f &&
                std::abs(cachedEntity->mass - originalEntity.mass) < 1e-5f &&
                cachedEntity->type == originalEntity.type,
                "Cached entity should have correct properties"
            );
        }
        
        // Test entity updates
        SnapshotDelta updateSnapshot;
        updateSnapshot.type = MessageType::SnapshotDelta;
        updateSnapshot.serverTick = i + 1;
        updateSnapshot.yourState = localPlayer; // Keep local player same
        
        // Update some entities
        std::vector<EntityData> entitiesToUpdate;
        for (size_t j = 0; j < std::min(size_t(10), entitiesToAdd.size()); ++j) {
            EntityData updatedEntity = entitiesToAdd[j];
            updatedEntity.x += 10.0f; // Move entity
            updatedEntity.y += 5.0f;
            updatedEntity.radius += 1.0f;
            entitiesToUpdate.push_back(updatedEntity);
        }
        
        updateSnapshot.updated = entitiesToUpdate;
        updateSnapshot.updateCounts();
        
        gameState.ProcessSnapshot(updateSnapshot);
        
        // Verify updates
        for (const auto& updatedEntity : entitiesToUpdate) {
            const Entity* cachedEntity = gameState.GetEntity(updatedEntity.id);
            TestFramework::assert_true(
                cachedEntity != nullptr &&
                std::abs(cachedEntity->x - updatedEntity.x) < 1e-5f &&
                std::abs(cachedEntity->y - updatedEntity.y) < 1e-5f &&
                std::abs(cachedEntity->radius - updatedEntity.radius) < 1e-5f,
                "Updated entity should have new properties"
            );
        }
        
        // Test entity removal
        SnapshotDelta removeSnapshot;
        removeSnapshot.type = MessageType::SnapshotDelta;
        removeSnapshot.serverTick = i + 2;
        removeSnapshot.yourState = localPlayer;
        
        // Remove some entities
        std::vector<uint32_t> entitiesToRemove;
        for (size_t j = 0; j < std::min(size_t(5), entitiesToAdd.size()); ++j) {
            entitiesToRemove.push_back(entitiesToAdd[j].id);
        }
        
        removeSnapshot.removed = entitiesToRemove;
        removeSnapshot.updateCounts();
        
        size_t expectedCountAfterRemoval = gameState.GetEntityCount() - entitiesToRemove.size();
        gameState.ProcessSnapshot(removeSnapshot);
        
        // Verify removals
        TestFramework::assert_true(
            gameState.GetEntityCount() == expectedCountAfterRemoval,
            "Entity count should decrease after removal"
        );
        
        for (uint32_t removedId : entitiesToRemove) {
            TestFramework::assert_true(
                gameState.GetEntity(removedId) == nullptr,
                "Removed entity should not exist in cache"
            );
        }
    }
    
    TestFramework::pass_test();
}

// Property Test: Entity property storage
// **Property 12: Entity property storage**
// **Validates: Requirements 4.5, 4.6**
void test_entity_property_storage() {
    TestFramework::start_test("Property 12: Entity property storage");
    
    RandomGenerator rng;
    const int iterations = 100;
    
    for (int i = 0; i < iterations; ++i) {
        GameStateManager gameState;
        
        // Generate random entity data
        EntityData originalData = rng.randomEntityData();
        
        // Create snapshot with this entity
        SnapshotDelta snapshot;
        snapshot.type = MessageType::SnapshotDelta;
        snapshot.serverTick = i;
        snapshot.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        snapshot.added = {originalData};
        snapshot.updateCounts();
        
        gameState.ProcessSnapshot(snapshot);
        
        // Retrieve entity and verify all properties
        const Entity* entity = gameState.GetEntity(originalData.id);
        TestFramework::assert_true(
            entity != nullptr,
            "Entity should exist after adding"
        );
        
        // Verify ID (uint32_t)
        TestFramework::assert_true(
            entity->id == originalData.id,
            "Entity ID should be stored correctly"
        );
        
        // Verify position (float x, y)
        TestFramework::assert_true(
            std::abs(entity->x - originalData.x) < 1e-5f &&
            std::abs(entity->y - originalData.y) < 1e-5f,
            "Entity position should be stored correctly"
        );
        
        // Verify radius (float)
        TestFramework::assert_true(
            std::abs(entity->radius - originalData.radius) < 1e-5f,
            "Entity radius should be stored correctly"
        );
        
        // Verify mass (float)
        TestFramework::assert_true(
            std::abs(entity->mass - originalData.mass) < 1e-5f,
            "Entity mass should be stored correctly"
        );
        
        // Verify entity type
        TestFramework::assert_true(
            entity->type == originalData.type,
            "Entity type should be stored correctly"
        );
        
        // Verify interpolation data is initialized
        TestFramework::assert_true(
            entity->positionInterpolation.isValid() &&
            std::abs(entity->positionInterpolation.startPosition.x - originalData.x) < 1e-5f &&
            std::abs(entity->positionInterpolation.startPosition.y - originalData.y) < 1e-5f,
            "Interpolation data should be initialized correctly"
        );
        
        // Verify entity validation
        TestFramework::assert_true(
            entity->isValid(),
            "Valid entity data should produce valid entity"
        );
        
        // Test entity type distinction
        if (originalData.type == EntityType::Player) {
            TestFramework::assert_true(
                entity->type == EntityType::Player,
                "Player entities should be identified correctly"
            );
        } else if (originalData.type == EntityType::Pellet) {
            TestFramework::assert_true(
                entity->type == EntityType::Pellet,
                "Pellet entities should be identified correctly"
            );
        }
    }
    
    TestFramework::pass_test();
}

// Property Test: Entity ID validation
// **Property 13: Entity ID validation**
// **Validates: Requirements 4.8**
void test_entity_id_validation() {
    TestFramework::start_test("Property 13: Entity ID validation");
    
    RandomGenerator rng;
    const int iterations = 100;
    
    for (int i = 0; i < iterations; ++i) {
        GameStateManager gameState;
        
        // Test valid entity IDs
        uint32_t validId = rng.randomId(); // 1 to UINT32_MAX
        EntityData validEntity(validId, EntityType::Pellet, 0.0f, 0.0f, 5.0f, 10.0f);
        
        SnapshotDelta validSnapshot;
        validSnapshot.type = MessageType::SnapshotDelta;
        validSnapshot.serverTick = i;
        validSnapshot.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        validSnapshot.added = {validEntity};
        validSnapshot.updateCounts();
        
        gameState.ProcessSnapshot(validSnapshot);
        
        TestFramework::assert_true(
            gameState.GetEntity(validId) != nullptr,
            "Valid entity ID should be accepted"
        );
        
        // Test invalid entity IDs (ID = 0)
        EntityData invalidEntity(0, EntityType::Pellet, 0.0f, 0.0f, 5.0f, 10.0f);
        
        SnapshotDelta invalidSnapshot;
        invalidSnapshot.type = MessageType::SnapshotDelta;
        invalidSnapshot.serverTick = i + 1;
        invalidSnapshot.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        invalidSnapshot.added = {invalidEntity};
        invalidSnapshot.updateCounts();
        
        size_t countBeforeInvalid = gameState.GetEntityCount();
        gameState.ProcessSnapshot(invalidSnapshot);
        
        TestFramework::assert_true(
            gameState.GetEntityCount() == countBeforeInvalid,
            "Invalid entity ID (0) should be rejected"
        );
        
        TestFramework::assert_true(
            gameState.GetEntity(0) == nullptr,
            "Entity with ID 0 should not exist in cache"
        );
        
        // Test entity ID range validation
        TestFramework::assert_true(
            validId >= 1 && validId <= UINT32_MAX,
            "Valid entity IDs should be in range [1, UINT32_MAX]"
        );
        
        // Test removal with invalid ID
        SnapshotDelta removeInvalidSnapshot;
        removeInvalidSnapshot.type = MessageType::SnapshotDelta;
        removeInvalidSnapshot.serverTick = i + 2;
        removeInvalidSnapshot.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        removeInvalidSnapshot.removed = {0}; // Invalid ID
        removeInvalidSnapshot.updateCounts();
        
        size_t countBeforeInvalidRemoval = gameState.GetEntityCount();
        gameState.ProcessSnapshot(removeInvalidSnapshot);
        
        TestFramework::assert_true(
            gameState.GetEntityCount() == countBeforeInvalidRemoval,
            "Invalid removal ID should not affect entity count"
        );
        
        // Test update with invalid ID
        EntityData updateInvalidEntity(0, EntityType::Pellet, 10.0f, 10.0f, 5.0f, 10.0f);
        
        SnapshotDelta updateInvalidSnapshot;
        updateInvalidSnapshot.type = MessageType::SnapshotDelta;
        updateInvalidSnapshot.serverTick = i + 3;
        updateInvalidSnapshot.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        updateInvalidSnapshot.updated = {updateInvalidEntity};
        updateInvalidSnapshot.updateCounts();
        
        size_t countBeforeInvalidUpdate = gameState.GetEntityCount();
        gameState.ProcessSnapshot(updateInvalidSnapshot);
        
        TestFramework::assert_true(
            gameState.GetEntityCount() == countBeforeInvalidUpdate,
            "Invalid update ID should not add new entities"
        );
    }
    
    TestFramework::pass_test();
}

// Test entity validation with various invalid data
void test_entity_data_validation() {
    TestFramework::start_test("Entity data validation");
    
    RandomGenerator rng;
    const int iterations = 50;
    
    for (int i = 0; i < iterations; ++i) {
        GameStateManager gameState;
        
        // Test with invalid entity data
        EntityData invalidData = rng.invalidEntityData();
        
        SnapshotDelta snapshot;
        snapshot.type = MessageType::SnapshotDelta;
        snapshot.serverTick = i;
        snapshot.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        snapshot.added = {invalidData};
        snapshot.updateCounts();
        
        size_t countBefore = gameState.GetEntityCount();
        gameState.ProcessSnapshot(snapshot);
        
        // Invalid data should be rejected
        TestFramework::assert_true(
            gameState.GetEntityCount() == countBefore,
            "Invalid entity data should be rejected"
        );
        
        TestFramework::assert_true(
            gameState.GetEntity(invalidData.id) == nullptr,
            "Invalid entity should not be added to cache"
        );
    }
    
    // Test specific validation cases
    {
        GameStateManager gameState;
        
        // Test NaN coordinates
        EntityData nanEntity(100, EntityType::Pellet, 
                           std::numeric_limits<float>::quiet_NaN(), 0.0f, 5.0f, 10.0f);
        
        SnapshotDelta nanSnapshot;
        nanSnapshot.type = MessageType::SnapshotDelta;
        nanSnapshot.serverTick = 1;
        nanSnapshot.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        nanSnapshot.added = {nanEntity};
        nanSnapshot.updateCounts();
        
        gameState.ProcessSnapshot(nanSnapshot);
        
        TestFramework::assert_true(
            gameState.GetEntity(100) == nullptr,
            "Entity with NaN coordinates should be rejected"
        );
        
        // Test out-of-bounds coordinates
        EntityData oobEntity(101, EntityType::Pellet, 200000.0f, 0.0f, 5.0f, 10.0f);
        
        SnapshotDelta oobSnapshot;
        oobSnapshot.type = MessageType::SnapshotDelta;
        oobSnapshot.serverTick = 2;
        oobSnapshot.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        oobSnapshot.added = {oobEntity};
        oobSnapshot.updateCounts();
        
        gameState.ProcessSnapshot(oobSnapshot);
        
        TestFramework::assert_true(
            gameState.GetEntity(101) == nullptr,
            "Entity with out-of-bounds coordinates should be rejected"
        );
        
        // Test negative radius/mass
        EntityData negativeEntity(102, EntityType::Pellet, 0.0f, 0.0f, -5.0f, 10.0f);
        
        SnapshotDelta negativeSnapshot;
        negativeSnapshot.type = MessageType::SnapshotDelta;
        negativeSnapshot.serverTick = 3;
        negativeSnapshot.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        negativeSnapshot.added = {negativeEntity};
        negativeSnapshot.updateCounts();
        
        gameState.ProcessSnapshot(negativeSnapshot);
        
        TestFramework::assert_true(
            gameState.GetEntity(102) == nullptr,
            "Entity with negative radius should be rejected"
        );
    }
    
    TestFramework::pass_test();
}

// Test cache size limits
void test_cache_size_limits() {
    TestFramework::start_test("Entity cache size limits");
    
    GameStateManager gameState;
    
    // Test that cache respects size limits
    // Note: We can't easily test the full 10,000 limit in a unit test,
    // but we can test the limit checking logic
    
    TestFramework::assert_true(
        !gameState.IsEntityCacheFull(),
        "Empty cache should not be full"
    );
    
    // Add some entities
    SnapshotDelta snapshot;
    snapshot.type = MessageType::SnapshotDelta;
    snapshot.serverTick = 1;
    snapshot.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
    
    // Add a reasonable number of entities for testing
    std::vector<EntityData> entities;
    for (int i = 2; i <= 100; ++i) {
        entities.emplace_back(i, EntityType::Pellet, 
                             static_cast<float>(i), static_cast<float>(i), 
                             5.0f, 10.0f);
    }
    
    snapshot.added = entities;
    snapshot.updateCounts();
    
    gameState.ProcessSnapshot(snapshot);
    
    TestFramework::assert_true(
        gameState.GetEntityCount() == entities.size(),
        "All entities should be added when under limit"
    );
    
    TestFramework::assert_true(
        !gameState.IsEntityCacheFull(),
        "Cache should not be full with small number of entities"
    );
    
    TestFramework::pass_test();
}

int main() {
    std::cout << "=== Game State Property Tests ===\n\n";
    
    try {
        test_entity_cache_operations();
        test_entity_property_storage();
        test_entity_id_validation();
        test_entity_data_validation();
        test_cache_size_limits();
        
        TestFramework::print_summary();
        return TestFramework::all_tests_passed() ? 0 : 1;
        
    } catch (const std::exception& e) {
        std::cout << "Test failed with exception: " << e.what() << std::endl;
        TestFramework::print_summary();
        return 1;
    }
}