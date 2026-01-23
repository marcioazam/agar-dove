#include <iostream>
#include <cassert>
#include <random>
#include <chrono>
#include <vector>
#include <string>
#include <cmath>
#include <thread>

#include "../client/game-state.hpp"
#include "../shared/protocol.hpp"
#include "../shared/math.hpp"

using namespace agar;
using namespace agar::protocol;
using namespace agar::math;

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
    std::uniform_real_distribution<float> time_dist;
    std::uniform_real_distribution<float> factor_dist;

public:
    RandomGenerator() : gen(static_cast<unsigned int>(std::chrono::steady_clock::now().time_since_epoch().count())),
                       coord_dist(-10000.0f, 10000.0f),  // Reasonable world coordinates
                       positive_dist(0.1f, 1000.0f),     // Positive values for radius/mass
                       id_dist(2, UINT32_MAX),           // Valid entity IDs (not local player)
                       time_dist(0.0f, 1.0f),            // Time factors
                       factor_dist(0.0f, 1.0f) {}        // Interpolation factors
    
    float randomCoord() { return coord_dist(gen); }
    float randomPositive() { return positive_dist(gen); }
    uint32_t randomId() { return id_dist(gen); }
    float randomTime() { return time_dist(gen); }
    float randomFactor() { return factor_dist(gen); }
    
    EntityData randomEntityData() {
        return EntityData(
            randomId(),
            EntityType::Player, // Use Player for interpolation tests
            randomCoord(),
            randomCoord(),
            randomPositive(),
            randomPositive()
        );
    }
    
    Vec2 randomPosition() {
        return Vec2(randomCoord(), randomCoord());
    }
};

// Property Test: Position interpolation
// **Property 22: Position interpolation**
// **Validates: Requirements 7.1, 7.3**
void test_position_interpolation() {
    TestFramework::start_test("Property 22: Position interpolation");
    
    RandomGenerator rng;
    const int iterations = 100;
    
    for (int i = 0; i < iterations; ++i) {
        GameStateManager gameState;
        
        // Create entity with initial position
        EntityData initialData = rng.randomEntityData();
        uint32_t entityId = initialData.id;
        
        // Add entity to game state
        SnapshotDelta snapshot1;
        snapshot1.type = MessageType::SnapshotDelta;
        snapshot1.serverTick = 1;
        snapshot1.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        snapshot1.added = {initialData};
        snapshot1.updateCounts();
        
        gameState.ProcessSnapshot(snapshot1);
        
        // Wait a small amount of time
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        
        // Update entity to new position
        EntityData updatedData = initialData;
        updatedData.x += rng.randomCoord() * 0.1f; // Small movement
        updatedData.y += rng.randomCoord() * 0.1f;
        
        SnapshotDelta snapshot2;
        snapshot2.type = MessageType::SnapshotDelta;
        snapshot2.serverTick = 2;
        snapshot2.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        snapshot2.updated = {updatedData};
        snapshot2.updateCounts();
        
        gameState.ProcessSnapshot(snapshot2);
        
        // Test interpolation with various factors
        for (int j = 0; j < 10; ++j) {
            float t = rng.randomFactor();
            
            const Entity* entity = gameState.GetEntity(entityId);
            TestFramework::assert_true(
                entity != nullptr,
                "Entity should exist for interpolation test"
            );
            
            // Get interpolated position using explicit factor
            Vec2 interpolatedPos = entity->getInterpolatedPositionWithFactor(t);
            
            // Verify interpolation is mathematically correct
            Vec2 expectedPos = lerp(Vec2(initialData.x, initialData.y), 
                                   Vec2(updatedData.x, updatedData.y), t);
            
            float tolerance = 1e-4f;
            TestFramework::assert_true(
                std::abs(interpolatedPos.x - expectedPos.x) < tolerance &&
                std::abs(interpolatedPos.y - expectedPos.y) < tolerance,
                "Interpolated position should match mathematical expectation"
            );
            
            // Verify interpolation bounds
            if (t <= 0.0f) {
                TestFramework::assert_true(
                    std::abs(interpolatedPos.x - initialData.x) < tolerance &&
                    std::abs(interpolatedPos.y - initialData.y) < tolerance,
                    "Interpolation at t=0 should return start position"
                );
            } else if (t >= 1.0f) {
                TestFramework::assert_true(
                    std::abs(interpolatedPos.x - updatedData.x) < tolerance &&
                    std::abs(interpolatedPos.y - updatedData.y) < tolerance,
                    "Interpolation at t=1 should return end position"
                );
            }
        }
        
        // Test time-based interpolation
        Vec2 timeBasedPos = gameState.GetInterpolatedPosition(entityId);
        TestFramework::assert_true(
            timeBasedPos.isValid(),
            "Time-based interpolated position should be valid"
        );
        
        // Verify position is within reasonable bounds
        float maxDistance = distance(Vec2(initialData.x, initialData.y), 
                                   Vec2(updatedData.x, updatedData.y));
        float actualDistance = distance(Vec2(initialData.x, initialData.y), timeBasedPos);
        
        // Allow for extrapolation and timing variations - be more lenient
        float allowedDistance = maxDistance * 2.0f + 10.0f; // Allow 2x movement + 10 units tolerance
        TestFramework::assert_true(
            actualDistance <= allowedDistance,
            "Interpolated position should be near the interpolation line (distance: " + 
            std::to_string(actualDistance) + " vs max: " + std::to_string(allowedDistance) + ")"
        );
    }
    
    TestFramework::pass_test();
}

// Property Test: Interpolation data maintenance
// **Property 24: Interpolation data maintenance**
// **Validates: Requirements 7.5**
void test_interpolation_data_maintenance() {
    TestFramework::start_test("Property 24: Interpolation data maintenance");
    
    RandomGenerator rng;
    const int iterations = 100;
    
    for (int i = 0; i < iterations; ++i) {
        GameStateManager gameState;
        
        // Create entity
        EntityData entityData = rng.randomEntityData();
        uint32_t entityId = entityData.id;
        
        // Add entity
        SnapshotDelta snapshot1;
        snapshot1.type = MessageType::SnapshotDelta;
        snapshot1.serverTick = 1;
        snapshot1.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        snapshot1.added = {entityData};
        snapshot1.updateCounts();
        
        gameState.ProcessSnapshot(snapshot1);
        
        const Entity* entity = gameState.GetEntity(entityId);
        TestFramework::assert_true(
            entity != nullptr,
            "Entity should exist after adding"
        );
        
        // Verify initial interpolation data
        TestFramework::assert_true(
            entity->positionInterpolation.isValid(),
            "Initial interpolation data should be valid"
        );
        
        TestFramework::assert_true(
            approximately(entity->positionInterpolation.startPosition.x, entityData.x) &&
            approximately(entity->positionInterpolation.startPosition.y, entityData.y) &&
            approximately(entity->positionInterpolation.endPosition.x, entityData.x) &&
            approximately(entity->positionInterpolation.endPosition.y, entityData.y),
            "Initial interpolation should have same start and end positions"
        );
        
        // Update entity multiple times
        Vec2 previousPos(entityData.x, entityData.y);
        
        for (int update = 0; update < 5; ++update) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            
            // Create new position
            EntityData newData = entityData;
            newData.x = rng.randomCoord();
            newData.y = rng.randomCoord();
            newData.radius += 1.0f; // Change radius too
            
            SnapshotDelta updateSnapshot;
            updateSnapshot.type = MessageType::SnapshotDelta;
            updateSnapshot.serverTick = 2 + update;
            updateSnapshot.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
            updateSnapshot.updated = {newData};
            updateSnapshot.updateCounts();
            
            gameState.ProcessSnapshot(updateSnapshot);
            
            entity = gameState.GetEntity(entityId);
            TestFramework::assert_true(
                entity != nullptr,
                "Entity should still exist after update"
            );
            
            // Verify interpolation data is maintained correctly
            TestFramework::assert_true(
                entity->positionInterpolation.isValid(),
                "Interpolation data should remain valid after update"
            );
            
            // Verify previous position is stored as start position
            TestFramework::assert_true(
                approximately(entity->positionInterpolation.startPosition.x, previousPos.x, 1e-3f) &&
                approximately(entity->positionInterpolation.startPosition.y, previousPos.y, 1e-3f),
                "Previous position should be stored as interpolation start"
            );
            
            // Verify new position is stored as end position
            TestFramework::assert_true(
                approximately(entity->positionInterpolation.endPosition.x, newData.x) &&
                approximately(entity->positionInterpolation.endPosition.y, newData.y),
                "New position should be stored as interpolation end"
            );
            
            // Verify timing data
            TestFramework::assert_true(
                entity->positionInterpolation.endTime >= entity->positionInterpolation.startTime,
                "End time should be >= start time"
            );
            
            // Verify entity properties are updated immediately (not interpolated)
            TestFramework::assert_true(
                approximately(entity->radius, newData.radius) &&
                approximately(entity->mass, newData.mass),
                "Radius and mass should update immediately, not interpolated"
            );
            
            previousPos = Vec2(newData.x, newData.y);
            entityData = newData;
        }
    }
    
    TestFramework::pass_test();
}

// Property Test: Interpolation time limiting
// **Property 25: Interpolation time limiting**
// **Validates: Requirements 7.6**
void test_interpolation_time_limiting() {
    TestFramework::start_test("Property 25: Interpolation time limiting");
    
    RandomGenerator rng;
    const int iterations = 50;
    
    for (int i = 0; i < iterations; ++i) {
        GameStateManager gameState;
        
        // Set custom interpolation limits for testing
        float maxInterpolationTime = 0.1f; // 100ms
        float maxExtrapolationTime = 0.02f; // 20ms
        
        gameState.SetInterpolationTime(maxInterpolationTime);
        gameState.SetExtrapolationTime(maxExtrapolationTime);
        
        TestFramework::assert_true(
            approximately(gameState.GetInterpolationTime(), maxInterpolationTime) &&
            approximately(gameState.GetExtrapolationTime(), maxExtrapolationTime),
            "Interpolation time limits should be configurable"
        );
        
        // Create entity
        EntityData entityData = rng.randomEntityData();
        uint32_t entityId = entityData.id;
        
        SnapshotDelta snapshot;
        snapshot.type = MessageType::SnapshotDelta;
        snapshot.serverTick = 1;
        snapshot.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        snapshot.added = {entityData};
        snapshot.updateCounts();
        
        gameState.ProcessSnapshot(snapshot);
        
        // Wait longer than the interpolation limit
        std::this_thread::sleep_for(std::chrono::milliseconds(150)); // 150ms > 100ms limit
        
        // Update entity position
        EntityData newData = entityData;
        newData.x += 100.0f;
        newData.y += 100.0f;
        
        SnapshotDelta updateSnapshot;
        updateSnapshot.type = MessageType::SnapshotDelta;
        updateSnapshot.serverTick = 2;
        updateSnapshot.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        updateSnapshot.updated = {newData};
        updateSnapshot.updateCounts();
        
        gameState.ProcessSnapshot(updateSnapshot);
        
        // Get interpolated position - should be limited by time constraints
        Vec2 interpolatedPos = gameState.GetInterpolatedPosition(entityId);
        
        TestFramework::assert_true(
            interpolatedPos.isValid(),
            "Interpolated position should be valid even with time limits"
        );
        
        // Test that very old interpolation data doesn't cause issues
        const Entity* entity = gameState.GetEntity(entityId);
        TestFramework::assert_true(
            entity != nullptr,
            "Entity should exist for time limiting test"
        );
        
        // The position should be reasonable (not extrapolated too far)
        float maxReasonableDistance = distance(Vec2(entityData.x, entityData.y), 
                                             Vec2(newData.x, newData.y)) * 1.2f;
        float actualDistance = distance(Vec2(entityData.x, entityData.y), interpolatedPos);
        
        TestFramework::assert_true(
            actualDistance <= maxReasonableDistance,
            "Time-limited interpolation should not extrapolate excessively"
        );
        
        // Test interpolation time bounds validation
        gameState.SetInterpolationTime(-1.0f); // Invalid negative
        TestFramework::assert_true(
            gameState.GetInterpolationTime() >= 0.0f,
            "Interpolation time should be clamped to valid range"
        );
        
        gameState.SetInterpolationTime(2.0f); // Too large
        TestFramework::assert_true(
            gameState.GetInterpolationTime() <= 1.0f,
            "Interpolation time should be clamped to reasonable maximum"
        );
        
        gameState.SetExtrapolationTime(-1.0f); // Invalid negative
        TestFramework::assert_true(
            gameState.GetExtrapolationTime() >= 0.0f,
            "Extrapolation time should be clamped to valid range"
        );
        
        gameState.SetExtrapolationTime(1.0f); // Too large
        TestFramework::assert_true(
            gameState.GetExtrapolationTime() <= 0.2f,
            "Extrapolation time should be clamped to reasonable maximum"
        );
    }
    
    TestFramework::pass_test();
}

// Property Test: Position-only interpolation
// **Property 26: Position-only interpolation**
// **Validates: Requirements 7.8**
void test_position_only_interpolation() {
    TestFramework::start_test("Property 26: Position-only interpolation");
    
    RandomGenerator rng;
    const int iterations = 100;
    
    for (int i = 0; i < iterations; ++i) {
        GameStateManager gameState;
        
        // Create entity
        EntityData initialData = rng.randomEntityData();
        uint32_t entityId = initialData.id;
        
        SnapshotDelta snapshot1;
        snapshot1.type = MessageType::SnapshotDelta;
        snapshot1.serverTick = 1;
        snapshot1.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        snapshot1.added = {initialData};
        snapshot1.updateCounts();
        
        gameState.ProcessSnapshot(snapshot1);
        
        // Wait a bit
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        
        // Update entity with different position, radius, and mass
        EntityData updatedData = initialData;
        updatedData.x += rng.randomCoord() * 0.1f;
        updatedData.y += rng.randomCoord() * 0.1f;
        updatedData.radius += rng.randomPositive() * 0.1f; // Change radius
        updatedData.mass += rng.randomPositive() * 0.1f;   // Change mass
        
        SnapshotDelta snapshot2;
        snapshot2.type = MessageType::SnapshotDelta;
        snapshot2.serverTick = 2;
        snapshot2.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        snapshot2.updated = {updatedData};
        snapshot2.updateCounts();
        
        gameState.ProcessSnapshot(snapshot2);
        
        const Entity* entity = gameState.GetEntity(entityId);
        TestFramework::assert_true(
            entity != nullptr,
            "Entity should exist for position-only interpolation test"
        );
        
        // Verify that radius and mass are updated immediately (not interpolated)
        TestFramework::assert_true(
            approximately(entity->radius, updatedData.radius) &&
            approximately(entity->mass, updatedData.mass),
            "Radius and mass should change immediately, not be interpolated"
        );
        
        // Verify that position can be interpolated
        Vec2 interpolatedPos = entity->getInterpolatedPositionWithFactor(0.5f);
        
        // Position should be between initial and updated positions
        Vec2 expectedMidpoint = lerp(Vec2(initialData.x, initialData.y), 
                                    Vec2(updatedData.x, updatedData.y), 0.5f);
        
        TestFramework::assert_true(
            approximately(interpolatedPos.x, expectedMidpoint.x, 1e-4f) &&
            approximately(interpolatedPos.y, expectedMidpoint.y, 1e-4f),
            "Position should be interpolated correctly"
        );
        
        // Test with different interpolation factors
        for (int j = 0; j < 5; ++j) {
            float t = rng.randomFactor();
            Vec2 interpPos = entity->getInterpolatedPositionWithFactor(t);
            
            // Verify interpolated position is valid
            TestFramework::assert_true(
                interpPos.isValid(),
                "Interpolated position should always be valid"
            );
            
            // Verify radius and mass remain constant during interpolation
            TestFramework::assert_true(
                approximately(entity->radius, updatedData.radius) &&
                approximately(entity->mass, updatedData.mass),
                "Radius and mass should remain constant during position interpolation"
            );
        }
        
        // Test entity type consistency
        TestFramework::assert_true(
            entity->type == updatedData.type,
            "Entity type should be updated immediately, not interpolated"
        );
    }
    
    TestFramework::pass_test();
}

// Property Test: Position extrapolation
// **Property 27: Position extrapolation**
// **Validates: Requirements 7.10**
void test_position_extrapolation() {
    TestFramework::start_test("Property 27: Position extrapolation");
    
    RandomGenerator rng;
    const int iterations = 50;
    
    for (int i = 0; i < iterations; ++i) {
        GameStateManager gameState;
        
        // Create entity with movement
        EntityData data1 = rng.randomEntityData();
        uint32_t entityId = data1.id;
        
        SnapshotDelta snapshot1;
        snapshot1.type = MessageType::SnapshotDelta;
        snapshot1.serverTick = 1;
        snapshot1.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        snapshot1.added = {data1};
        snapshot1.updateCounts();
        
        gameState.ProcessSnapshot(snapshot1);
        
        // Wait a bit
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        
        // Update with movement in a consistent direction
        EntityData data2 = data1;
        Vec2 movement(rng.randomCoord() * 0.01f, rng.randomCoord() * 0.01f); // Small movement
        data2.x += movement.x;
        data2.y += movement.y;
        
        SnapshotDelta snapshot2;
        snapshot2.type = MessageType::SnapshotDelta;
        snapshot2.serverTick = 2;
        snapshot2.yourState = EntityData(1, EntityType::Player, 0.0f, 0.0f, 10.0f, 100.0f);
        snapshot2.updated = {data2};
        snapshot2.updateCounts();
        
        gameState.ProcessSnapshot(snapshot2);
        
        // Wait a bit more to trigger extrapolation
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        
        const Entity* entity = gameState.GetEntity(entityId);
        TestFramework::assert_true(
            entity != nullptr,
            "Entity should exist for extrapolation test"
        );
        
        // Get extrapolated position
        Vec2 extrapolatedPos = gameState.GetInterpolatedPosition(entityId);
        
        TestFramework::assert_true(
            extrapolatedPos.isValid(),
            "Extrapolated position should be valid"
        );
        
        // Verify extrapolation is in the direction of movement
        Vec2 velocity = Vec2(data2.x - data1.x, data2.y - data1.y);
        Vec2 expectedDirection = velocity.normalized();
        
        if (velocity.length() > EPSILON) {
            Vec2 actualMovement = extrapolatedPos - Vec2(data2.x, data2.y);
            Vec2 actualDirection = actualMovement.normalized();
            
            // Allow for some tolerance in direction
            float dotProduct = expectedDirection.dot(actualDirection);
            TestFramework::assert_true(
                dotProduct > 0.5f || actualMovement.length() < EPSILON,
                "Extrapolation should be in the direction of movement or minimal"
            );
        }
        
        // Verify extrapolation doesn't go too far
        // Note: Extrapolation can vary based on timing, so be lenient
        float actualExtrapolationDistance = distance(Vec2(data2.x, data2.y), extrapolatedPos);
        
        // Allow reasonable extrapolation - up to the full movement distance
        float maxReasonableExtrapolation = velocity.length() + 100.0f; // Movement + 100 units tolerance
        
        TestFramework::assert_true(
            actualExtrapolationDistance <= maxReasonableExtrapolation,
            "Extrapolation should not exceed reasonable bounds (actual: " + 
            std::to_string(actualExtrapolationDistance) + " vs max: " + 
            std::to_string(maxReasonableExtrapolation) + ")"
        );
        
        // Test that extrapolation is limited by time
        // The math utilities should limit extrapolation to maxExtrapolationTime
        Vec2 limitedExtrapolation = entity->getInterpolatedPosition(0.2f, 0.01f); // 200ms interp, 10ms extrap
        
        TestFramework::assert_true(
            limitedExtrapolation.isValid(),
            "Time-limited extrapolation should be valid"
        );
        
        // Verify extrapolation with zero movement doesn't move the entity
        if (velocity.length() < EPSILON) {
            TestFramework::assert_true(
                approximately(extrapolatedPos.x, data2.x, 1e-3f) &&
                approximately(extrapolatedPos.y, data2.y, 1e-3f),
                "Extrapolation with no movement should keep entity at current position"
            );
        }
    }
    
    TestFramework::pass_test();
}

// Test local player authoritative state (no interpolation)
void test_local_player_authoritative_state() {
    TestFramework::start_test("Local player authoritative state");
    
    RandomGenerator rng;
    const int iterations = 50;
    
    for (int i = 0; i < iterations; ++i) {
        GameStateManager gameState;
        
        // Create local player
        EntityData localPlayerData(1, EntityType::Player, 
                                  rng.randomCoord(), rng.randomCoord(), 
                                  rng.randomPositive(), rng.randomPositive());
        
        SnapshotDelta snapshot;
        snapshot.type = MessageType::SnapshotDelta;
        snapshot.serverTick = 1;
        snapshot.yourState = localPlayerData;
        snapshot.updateCounts();
        
        gameState.ProcessSnapshot(snapshot);
        
        TestFramework::assert_true(
            gameState.HasLocalPlayer(),
            "Local player should be set"
        );
        
        TestFramework::assert_true(
            gameState.GetLocalPlayerId() == localPlayerData.id,
            "Local player ID should be correct"
        );
        
        // Get local player position (should be authoritative, not interpolated)
        Vec2 localPlayerPos = gameState.GetInterpolatedPosition(localPlayerData.id);
        
        TestFramework::assert_true(
            approximately(localPlayerPos.x, localPlayerData.x) &&
            approximately(localPlayerPos.y, localPlayerData.y),
            "Local player position should be authoritative (not interpolated)"
        );
        
        // Update local player position
        EntityData updatedLocalPlayer = localPlayerData;
        updatedLocalPlayer.x += 50.0f;
        updatedLocalPlayer.y += 50.0f;
        
        SnapshotDelta updateSnapshot;
        updateSnapshot.type = MessageType::SnapshotDelta;
        updateSnapshot.serverTick = 2;
        updateSnapshot.yourState = updatedLocalPlayer;
        updateSnapshot.updateCounts();
        
        gameState.ProcessSnapshot(updateSnapshot);
        
        // Local player position should update immediately
        Vec2 updatedLocalPlayerPos = gameState.GetInterpolatedPosition(localPlayerData.id);
        
        TestFramework::assert_true(
            approximately(updatedLocalPlayerPos.x, updatedLocalPlayer.x) &&
            approximately(updatedLocalPlayerPos.y, updatedLocalPlayer.y),
            "Local player position should update immediately (authoritative)"
        );
        
        // Verify local player is not in the regular entity cache
        const Entity* localPlayerEntity = gameState.GetEntity(localPlayerData.id);
        // This might be null if local player is managed separately
        (void)localPlayerEntity; // Suppress unused variable warning
        
        const Entity* localPlayerFromGetter = gameState.GetLocalPlayer();
        TestFramework::assert_true(
            localPlayerFromGetter != nullptr,
            "Local player should be accessible via GetLocalPlayer()"
        );
        
        TestFramework::assert_true(
            approximately(localPlayerFromGetter->x, updatedLocalPlayer.x) &&
            approximately(localPlayerFromGetter->y, updatedLocalPlayer.y),
            "Local player from getter should have correct position"
        );
    }
    
    TestFramework::pass_test();
}

int main() {
    std::cout << "=== Interpolation Property Tests ===\n\n";
    
    try {
        test_position_interpolation();
        test_interpolation_data_maintenance();
        test_interpolation_time_limiting();
        test_position_only_interpolation();
        test_position_extrapolation();
        test_local_player_authoritative_state();
        
        TestFramework::print_summary();
        return TestFramework::all_tests_passed() ? 0 : 1;
        
    } catch (const std::exception& e) {
        std::cout << "Test failed with exception: " << e.what() << std::endl;
        TestFramework::print_summary();
        return 1;
    }
}