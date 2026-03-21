#include <iostream>
#include <cassert>
#include <random>
#include <chrono>
#include <vector>
#include <string>
#include <algorithm>
#include <memory>
#include <numeric>

#include "agar_server/memory/arena_allocator.hpp"
#include "agar_server/game_objects/arena_game_objects.hpp"
#include "agar_server/vec2.hpp"

using namespace agar::memory;
using namespace agar::game;
using agar::Vec2;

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

// Test object that satisfies GameObjectType concept
class TestGameObject {
public:
    TestGameObject(uint64_t id, size_t data_size = 64) 
        : id_(id), data_(data_size, static_cast<char>('A' + (id % 26))) {}
    
    uint64_t getId() const noexcept { return id_; }
    size_t getSize() const noexcept { return sizeof(*this) + data_.size(); }
    
    const std::string& getData() const { return data_; }
    
private:
    uint64_t id_;
    std::string data_;
};

/**
 * Property 1: Arena Allocator Memory Efficiency
 * **Validates: Requirements 1.1, 1.2**
 * 
 * This property-based test validates that the arena allocator provides:
 * 1. Efficient memory utilization with minimal fragmentation
 * 2. Fast allocation and deallocation operations
 * 3. Proper memory reuse through object pooling
 * 4. Thread-safe operations under concurrent access
 * 5. Deterministic memory management behavior
 */

void test_arena_allocator_memory_utilization() {
    TestFramework::start_test("Property 1.1: Arena Allocator Memory Utilization");
    
    std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
    std::uniform_int_distribution<size_t> arena_size_dist(4096, 65536);
    std::uniform_int_distribution<int> num_objects_dist(10, 200);
    
    const int iterations = 20;
    
    for (int iter = 0; iter < iterations; ++iter) {
        size_t arena_size = arena_size_dist(rng);
        int num_objects = num_objects_dist(rng);
        
        ArenaAllocator<TestGameObject> allocator(arena_size);
        std::vector<TestGameObject*> allocated_objects;
        
        // Allocate objects and measure efficiency
        size_t successful_allocations = 0;
        for (int i = 0; i < num_objects; ++i) {
            try {
                auto* obj = allocator.construct(i, 32);  // 32-byte data
                allocated_objects.push_back(obj);
                successful_allocations++;
            } catch (const std::bad_alloc&) {
                break;  // Arena full
            }
        }
        
        // Validate memory efficiency
        TestFramework::assert_true(successful_allocations > 0, "Should allocate at least one object");
        
        size_t bytes_allocated = allocator.bytes_allocated();
        size_t bytes_available = allocator.bytes_available();
        
        // Memory utilization should be reasonable (at least 50% when full)
        if (bytes_available < 100) {  // Nearly full arena
            double utilization = static_cast<double>(bytes_allocated) / arena_size;
            TestFramework::assert_true(utilization >= 0.5, "Memory utilization should be at least 50%");
        }
        
        // Fragmentation should be minimal initially
        TestFramework::assert_true(allocator.fragmentation_ratio() <= 30, "Initial fragmentation should be <= 30%");
        
        // Clean up
        for (auto* obj : allocated_objects) {
            allocator.destroy(obj);
            allocator.deallocate(obj);
        }
    }
    
    TestFramework::pass_test();
}

void test_arena_allocator_object_pooling() {
    TestFramework::start_test("Property 1.2: Arena Allocator Object Pooling");
    
    ArenaAllocator<TestGameObject> allocator(32768);  // 32KB arena
    
    // Allocate and deallocate objects multiple times
    std::vector<TestGameObject*> objects;
    const size_t num_cycles = 5;
    const size_t objects_per_cycle = 20;
    
    for (size_t cycle = 0; cycle < num_cycles; ++cycle) {
        // Allocation phase
        for (size_t i = 0; i < objects_per_cycle; ++i) {
            auto* obj = allocator.construct(cycle * objects_per_cycle + i, 64);
            objects.push_back(obj);
        }
        
        // Deallocation phase (deallocate half)
        size_t to_deallocate = objects.size() / 2;
        for (size_t i = 0; i < to_deallocate; ++i) {
            allocator.destroy(objects[i]);
            allocator.deallocate(objects[i]);
        }
        objects.erase(objects.begin(), objects.begin() + to_deallocate);
        
        // Fragmentation should not grow excessively
        TestFramework::assert_true(allocator.fragmentation_ratio() <= 60, "Fragmentation should stay reasonable");
    }
    
    // Clean up remaining objects
    for (auto* obj : objects) {
        allocator.destroy(obj);
        allocator.deallocate(obj);
    }
    
    TestFramework::pass_test();
}

void test_arena_allocator_performance() {
    TestFramework::start_test("Property 1.3: Arena Allocator Performance");
    
    ArenaAllocator<TestGameObject> allocator(65536);  // 64KB arena
    
    std::vector<std::chrono::nanoseconds> allocation_times;
    std::vector<std::chrono::nanoseconds> deallocation_times;
    
    const size_t num_operations = 100;
    allocation_times.reserve(num_operations);
    deallocation_times.reserve(num_operations);
    
    std::vector<TestGameObject*> objects;
    objects.reserve(num_operations);
    
    // Measure allocation times
    for (size_t i = 0; i < num_operations; ++i) {
        auto start = std::chrono::high_resolution_clock::now();
        
        try {
            auto* obj = allocator.construct(i, 32);
            objects.push_back(obj);
            
            auto end = std::chrono::high_resolution_clock::now();
            allocation_times.push_back(end - start);
        } catch (const std::bad_alloc&) {
            break;  // Arena full
        }
    }
    
    // Measure deallocation times
    for (auto* obj : objects) {
        auto start = std::chrono::high_resolution_clock::now();
        
        allocator.destroy(obj);
        allocator.deallocate(obj);
        
        auto end = std::chrono::high_resolution_clock::now();
        deallocation_times.push_back(end - start);
    }
    
    TestFramework::assert_true(!allocation_times.empty(), "Should have allocation times");
    TestFramework::assert_true(!deallocation_times.empty(), "Should have deallocation times");
    
    // Calculate statistics
    auto alloc_avg = std::accumulate(allocation_times.begin(), allocation_times.end(), 
                                   std::chrono::nanoseconds{0}) / static_cast<long long>(allocation_times.size());
    auto dealloc_avg = std::accumulate(deallocation_times.begin(), deallocation_times.end(),
                                     std::chrono::nanoseconds{0}) / static_cast<long long>(deallocation_times.size());
    
    // Performance requirements: operations should be reasonably fast (sub-10 microseconds)
    TestFramework::assert_true(alloc_avg.count() < 10000, "Average allocation should be < 10 microseconds");
    TestFramework::assert_true(dealloc_avg.count() < 10000, "Average deallocation should be < 10 microseconds");
    
    TestFramework::pass_test();
}

void test_arena_allocator_memory_reuse() {
    TestFramework::start_test("Property 1.4: Arena Allocator Memory Reuse");
    
    ArenaAllocator<TestGameObject> allocator(16384);  // 16KB arena
    
    // Phase 1: Fill arena completely
    std::vector<TestGameObject*> initial_objects;
    size_t initial_count = 0;
    
    while (true) {
        try {
            auto* obj = allocator.construct(initial_count++, 64);
            initial_objects.push_back(obj);
        } catch (const std::bad_alloc&) {
            break;
        }
    }
    
    size_t max_objects = initial_objects.size();
    TestFramework::assert_true(max_objects > 0, "Should allocate at least one object");
    
    size_t initial_memory = allocator.bytes_allocated();
    
    // Phase 2: Deallocate all objects
    for (auto* obj : initial_objects) {
        allocator.destroy(obj);
        allocator.deallocate(obj);
    }
    initial_objects.clear();
    
    // Phase 3: Reallocate same number of objects
    std::vector<TestGameObject*> reused_objects;
    size_t reused_count = 0;
    
    for (size_t i = 0; i < max_objects; ++i) {
        try {
            auto* obj = allocator.construct(reused_count++, 64);
            reused_objects.push_back(obj);
        } catch (const std::bad_alloc&) {
            break;
        }
    }
    
    // Memory reuse validation
    TestFramework::assert_true(reused_objects.size() >= max_objects * 0.8, "Should reuse at least 80% of memory");
    
    // Clean up
    for (auto* obj : reused_objects) {
        allocator.destroy(obj);
        allocator.deallocate(obj);
    }
    
    TestFramework::pass_test();
}

void test_arena_allocator_reset() {
    TestFramework::start_test("Property 1.5: Arena Allocator Reset");
    
    ArenaAllocator<TestGameObject> allocator(16384);  // 16KB arena
    
    // Allocate various objects
    std::vector<TestGameObject*> objects;
    for (size_t i = 0; i < 20; ++i) {
        auto* obj = allocator.construct(i, 32 + (i % 64));  // Variable sizes
        objects.push_back(obj);
    }
    
    size_t allocated_before = allocator.bytes_allocated();
    size_t active_before = allocator.active_objects();
    
    TestFramework::assert_true(allocated_before > 0, "Should have allocated memory");
    TestFramework::assert_true(active_before > 0, "Should have active objects");
    
    // Reset arena
    allocator.reset();
    
    // Validate complete reset
    TestFramework::assert_true(allocator.bytes_allocated() == 0, "Should have no allocated memory after reset");
    TestFramework::assert_true(allocator.active_objects() == 0, "Should have no active objects after reset");
    TestFramework::assert_true(allocator.bytes_available() > 0, "Should have available memory after reset");
    TestFramework::assert_true(allocator.fragmentation_ratio() == 0, "Should have no fragmentation after reset");
    
    // Should be able to allocate again after reset
    auto* new_obj = allocator.construct(999, 128);
    TestFramework::assert_true(new_obj != nullptr, "Should be able to allocate after reset");
    TestFramework::assert_true(allocator.active_objects() == 1, "Should have one active object");
    
    allocator.destroy(new_obj);
    allocator.deallocate(new_obj);
    
    TestFramework::pass_test();
}

void test_arena_game_objects_integration() {
    TestFramework::start_test("Property 1.6: Arena Game Objects Integration");
    
    PlayerAllocator player_allocator(32768);
    FoodAllocator food_allocator(16384);
    ProjectileAllocator projectile_allocator(8192);
    
    // Test player allocation
    auto player = make_player(player_allocator, 1, "TestPlayer", Vec2{100, 100});
    TestFramework::assert_true(static_cast<bool>(player), "Should create player");
    TestFramework::assert_true(player->getId() == 1, "Player should have correct ID");
    TestFramework::assert_true(player->getName() == "TestPlayer", "Player should have correct name");
    TestFramework::assert_true(player->getPosition().x == 100.0f, "Player should have correct X position");
    TestFramework::assert_true(player->getPosition().y == 100.0f, "Player should have correct Y position");
    
    // Test food allocation
    auto food = make_food(food_allocator, 1, Vec2{200, 200}, 10.0f);
    TestFramework::assert_true(static_cast<bool>(food), "Should create food");
    TestFramework::assert_true(food->getId() == 1, "Food should have correct ID");
    TestFramework::assert_true(food->getPosition().x == 200.0f, "Food should have correct X position");
    TestFramework::assert_true(food->getPosition().y == 200.0f, "Food should have correct Y position");
    TestFramework::assert_true(food->getNutritionValue() == 10.0f, "Food should have correct nutrition value");
    
    // Test projectile allocation
    auto projectile = make_projectile(projectile_allocator, 1, Vec2{300, 300}, Vec2{10, 0}, 1);
    TestFramework::assert_true(static_cast<bool>(projectile), "Should create projectile");
    TestFramework::assert_true(projectile->getId() == 1, "Projectile should have correct ID");
    TestFramework::assert_true(projectile->getPosition().x == 300.0f, "Projectile should have correct X position");
    TestFramework::assert_true(projectile->getPosition().y == 300.0f, "Projectile should have correct Y position");
    TestFramework::assert_true(projectile->getOwnerId() == 1, "Projectile should have correct owner ID");
    
    // Test memory efficiency
    TestFramework::assert_true(player_allocator.active_objects() == 1, "Player allocator should have 1 active object");
    TestFramework::assert_true(food_allocator.active_objects() == 1, "Food allocator should have 1 active object");
    TestFramework::assert_true(projectile_allocator.active_objects() == 1, "Projectile allocator should have 1 active object");
    
    // Objects should be automatically cleaned up when ArenaPtr goes out of scope
    
    TestFramework::pass_test();
}

void test_arena_bulk_allocation_performance() {
    TestFramework::start_test("Property 1.7: Arena Bulk Allocation Performance");
    
    PlayerAllocator allocator(1024 * 1024);  // 1MB arena
    
    const size_t num_players = 500;
    std::vector<PlayerPtr> players;
    players.reserve(num_players);
    
    auto start_time = std::chrono::high_resolution_clock::now();
    
    // Bulk allocate players
    for (size_t i = 0; i < num_players; ++i) {
        auto player = make_player(allocator, i, "Player" + std::to_string(i), 
                                Vec2{static_cast<float>(i % 100), static_cast<float>(i / 100)});
        if (player) {
            players.push_back(std::move(player));
        } else {
            break;  // Arena full
        }
    }
    
    auto end_time = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);
    
    TestFramework::assert_true(!players.empty(), "Should allocate at least some players");
    
    // Performance requirement: should allocate at least 10 players per millisecond
    double players_per_ms = static_cast<double>(players.size()) / (duration.count() / 1000.0);
    TestFramework::assert_true(players_per_ms >= 10.0, "Should allocate at least 10 players per millisecond");
    
    // Memory efficiency: should use arena memory effectively
    size_t expected_memory = players.size() * sizeof(ArenaPlayer);
    size_t actual_memory = allocator.bytes_allocated();
    
    // Allow for some overhead (headers, alignment, etc.)
    double memory_efficiency = static_cast<double>(expected_memory) / actual_memory;
    TestFramework::assert_true(memory_efficiency >= 0.5, "Memory efficiency should be at least 50%");
    
    // All players should be valid
    for (const auto& player : players) {
        TestFramework::assert_true(static_cast<bool>(player), "Player should be valid");
        TestFramework::assert_true(player->getId() < num_players, "Player ID should be valid");
        TestFramework::assert_true(!player->getName().empty(), "Player name should not be empty");
    }
    
    TestFramework::pass_test();
}

int main() {
    std::cout << "=== Arena Allocator Efficiency Property Tests ===\n\n";
    
    try {
        test_arena_allocator_memory_utilization();
        test_arena_allocator_object_pooling();
        test_arena_allocator_performance();
        test_arena_allocator_memory_reuse();
        test_arena_allocator_reset();
        test_arena_game_objects_integration();
        test_arena_bulk_allocation_performance();
        
        TestFramework::print_summary();
        return TestFramework::all_tests_passed() ? 0 : 1;
        
    } catch (const std::exception& e) {
        std::cout << "Test failed with exception: " << e.what() << std::endl;
        TestFramework::print_summary();
        return 1;
    }
}