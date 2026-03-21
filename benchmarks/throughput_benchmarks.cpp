/**
 * Throughput Benchmarks
 * 
 * Tests throughput-critical operations in the game server.
 */

#include <iostream>
#include <chrono>
#include <vector>
#include <random>
#include <algorithm>
#include <thread>
#include <numeric>

// External declarations
extern void add_benchmark_result(const std::string& name, double time_value, 
                                const std::string& unit, int iterations);

class Timer {
public:
    void start() {
        start_time = std::chrono::high_resolution_clock::now();
    }
    
    double elapsed_ms() {
        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end_time - start_time);
        return duration.count() / 1000000.0; // Convert to milliseconds
    }

private:
    std::chrono::high_resolution_clock::time_point start_time;
};

// Simple vector for game math
struct Vec2 {
    float x, y;
    Vec2(float x = 0, float y = 0) : x(x), y(y) {}
    Vec2 operator+(const Vec2& other) const { return Vec2(x + other.x, y + other.y); }
    Vec2 operator*(float scalar) const { return Vec2(x * scalar, y * scalar); }
};

// Game entity for throughput testing
struct GameEntity {
    Vec2 position;
    Vec2 velocity;
    float radius;
    int id;
    bool active;
    
    GameEntity(int id, Vec2 pos, Vec2 vel, float r) 
        : id(id), position(pos), velocity(vel), radius(r), active(true) {}
    
    void update(float dt) {
        if (active) {
            position = position + velocity * dt;
        }
    }
};

void benchmark_entity_updates() {
    const int entity_count = 10000;
    const int iterations = 100;
    std::vector<GameEntity> entities;
    std::mt19937 gen(42);
    std::uniform_real_distribution<float> pos_dist(-1000.0f, 1000.0f);
    std::uniform_real_distribution<float> vel_dist(-100.0f, 100.0f);
    std::uniform_real_distribution<float> radius_dist(5.0f, 25.0f);
    
    // Generate test entities
    for (int i = 0; i < entity_count; ++i) {
        entities.emplace_back(
            i,
            Vec2(pos_dist(gen), pos_dist(gen)),
            Vec2(vel_dist(gen), vel_dist(gen)),
            radius_dist(gen)
        );
    }
    
    Timer timer;
    timer.start();
    
    // Benchmark entity updates
    float dt = 1.0f / 60.0f; // 60 FPS
    for (int iter = 0; iter < iterations; ++iter) {
        for (auto& entity : entities) {
            entity.update(dt);
        }
    }
    
    double elapsed = timer.elapsed_ms();
    double total_updates = entity_count * iterations;
    double updates_per_second = total_updates / (elapsed / 1000.0);
    
    add_benchmark_result("entity_updates_throughput", updates_per_second, "ops/sec", static_cast<int>(total_updates));
    
    std::cout << "Entity updates: " << std::fixed << std::setprecision(0) 
              << updates_per_second << " updates/sec" << std::endl;
}

void benchmark_message_throughput() {
    const int message_count = 100000;
    
    // Simulate network message processing
    struct NetworkMessage {
        int type;
        int player_id;
        Vec2 data;
        float timestamp;
        
        bool validate() const {
            return type > 0 && player_id > 0 && timestamp >= 0;
        }
    };
    
    std::vector<NetworkMessage> messages;
    std::mt19937 gen(42);
    std::uniform_int_distribution<int> type_dist(1, 10);
    std::uniform_int_distribution<int> player_dist(1, 1000);
    std::uniform_real_distribution<float> pos_dist(-1000.0f, 1000.0f);
    std::uniform_real_distribution<float> time_dist(0.0f, 1000.0f);
    
    // Generate test messages
    for (int i = 0; i < message_count; ++i) {
        messages.push_back({
            type_dist(gen),
            player_dist(gen),
            Vec2(pos_dist(gen), pos_dist(gen)),
            time_dist(gen)
        });
    }
    
    Timer timer;
    timer.start();
    
    // Benchmark message processing throughput
    int processed = 0;
    for (const auto& msg : messages) {
        if (msg.validate()) {
            // Simulate message processing
            processed++;
        }
    }
    
    double elapsed = timer.elapsed_ms();
    double messages_per_second = message_count / (elapsed / 1000.0);
    
    add_benchmark_result("message_processing_throughput", messages_per_second, "msgs/sec", message_count);
    
    std::cout << "Message processing: " << std::fixed << std::setprecision(0) 
              << messages_per_second << " messages/sec (" << processed << " processed)" << std::endl;
}

void benchmark_spatial_indexing() {
    const int entity_count = 5000;
    const int query_count = 1000;
    const int GRID_SIZE = 100;
    
    // Simple spatial grid for benchmarking
    struct SpatialGrid {
        std::vector<std::vector<int>> grid;
        
        SpatialGrid() : grid(GRID_SIZE * GRID_SIZE) {}
        
        int get_cell(const Vec2& pos) const {
            int x = static_cast<int>((pos.x + 1000.0f) / 20.0f);
            int y = static_cast<int>((pos.y + 1000.0f) / 20.0f);
            x = std::max(0, std::min(GRID_SIZE - 1, x));
            y = std::max(0, std::min(GRID_SIZE - 1, y));
            return y * GRID_SIZE + x;
        }
        
        void insert(int entity_id, const Vec2& pos) {
            int cell = get_cell(pos);
            grid[cell].push_back(entity_id);
        }
        
        void clear() {
            for (auto& cell : grid) {
                cell.clear();
            }
        }
    };
    
    std::vector<GameEntity> entities;
    std::mt19937 gen(42);
    std::uniform_real_distribution<float> pos_dist(-1000.0f, 1000.0f);
    std::uniform_real_distribution<float> vel_dist(-50.0f, 50.0f);
    
    // Generate test entities
    for (int i = 0; i < entity_count; ++i) {
        entities.emplace_back(
            i,
            Vec2(pos_dist(gen), pos_dist(gen)),
            Vec2(vel_dist(gen), vel_dist(gen)),
            10.0f
        );
    }
    
    Timer timer;
    timer.start();
    
    // Benchmark spatial indexing operations
    SpatialGrid grid;
    for (int query = 0; query < query_count; ++query) {
        grid.clear();
        
        // Insert all entities
        for (const auto& entity : entities) {
            grid.insert(entity.id, entity.position);
        }
    }
    
    double elapsed = timer.elapsed_ms();
    double operations_per_second = (entity_count * query_count) / (elapsed / 1000.0);
    
    add_benchmark_result("spatial_indexing_throughput", operations_per_second, "ops/sec", entity_count * query_count);
    
    std::cout << "Spatial indexing: " << std::fixed << std::setprecision(0) 
              << operations_per_second << " insertions/sec" << std::endl;
}

void benchmark_concurrent_operations() {
    const int operations_per_thread = 50000;
    const int thread_count = std::thread::hardware_concurrency();
    
    std::vector<std::thread> threads;
    std::vector<int> results(thread_count, 0);
    
    Timer timer;
    timer.start();
    
    // Launch worker threads
    for (int t = 0; t < thread_count; ++t) {
        threads.emplace_back([&results, t, operations_per_thread]() {
            std::mt19937 gen(42 + t);
            std::uniform_real_distribution<float> dist(0.0f, 1.0f);
            
            int local_result = 0;
            for (int i = 0; i < operations_per_thread; ++i) {
                // Simulate some computation
                float value = dist(gen);
                if (value > 0.5f) {
                    local_result++;
                }
            }
            results[t] = local_result;
        });
    }
    
    // Wait for all threads to complete
    for (auto& thread : threads) {
        thread.join();
    }
    
    double elapsed = timer.elapsed_ms();
    double total_operations = operations_per_thread * thread_count;
    double operations_per_second = total_operations / (elapsed / 1000.0);
    
    add_benchmark_result("concurrent_operations_throughput", operations_per_second, "ops/sec", static_cast<int>(total_operations));
    
    int total_result = 0;
    for (int result : results) {
        total_result += result;
    }
    
    std::cout << "Concurrent operations (" << thread_count << " threads): " 
              << std::fixed << std::setprecision(0) 
              << operations_per_second << " ops/sec (result: " << total_result << ")" << std::endl;
}

void run_throughput_benchmarks() {
    std::cout << "=== Throughput Benchmarks ===" << std::endl;
    
    benchmark_entity_updates();
    benchmark_message_throughput();
    benchmark_spatial_indexing();
    benchmark_concurrent_operations();
    
    std::cout << std::endl;
}