/**
 * Latency Benchmarks
 * 
 * Tests various latency-critical operations in the game server.
 */

#include <iostream>
#include <chrono>
#include <vector>
#include <random>
#include <algorithm>
#include <cmath>

// External declarations
extern void add_benchmark_result(const std::string& name, double time_value, 
                                const std::string& unit, int iterations);

class Timer {
public:
    void start() {
        start_time = std::chrono::high_resolution_clock::now();
    }
    
    double elapsed_us() {
        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end_time - start_time);
        return duration.count() / 1000.0; // Convert to microseconds
    }

private:
    std::chrono::high_resolution_clock::time_point start_time;
};

// Simple vector operations (simulating game math)
struct Vec2 {
    float x, y;
    
    Vec2(float x = 0, float y = 0) : x(x), y(y) {}
    
    Vec2 operator+(const Vec2& other) const {
        return Vec2(x + other.x, y + other.y);
    }
    
    Vec2 operator-(const Vec2& other) const {
        return Vec2(x - other.x, y - other.y);
    }
    
    float length() const {
        return std::sqrt(x * x + y * y);
    }
    
    float distance_to(const Vec2& other) const {
        return (*this - other).length();
    }
};

// Simulate game entity
struct GameEntity {
    Vec2 position;
    float radius;
    int id;
    
    GameEntity(int id, Vec2 pos, float r) : id(id), position(pos), radius(r) {}
};

void benchmark_vector_operations() {
    const int iterations = 10000;
    std::vector<Vec2> vectors;
    std::mt19937 gen(42); // Fixed seed for reproducible results
    std::uniform_real_distribution<float> dist(-1000.0f, 1000.0f);
    
    // Generate test data
    for (int i = 0; i < iterations; ++i) {
        vectors.emplace_back(dist(gen), dist(gen));
    }
    
    Timer timer;
    timer.start();
    
    // Benchmark vector operations
    volatile float result = 0.0f; // Prevent optimization
    for (int i = 0; i < iterations - 1; ++i) {
        result += vectors[i].distance_to(vectors[i + 1]);
    }
    
    double elapsed = timer.elapsed_us();
    double avg_time = elapsed / iterations;
    
    add_benchmark_result("vector_distance_calculation", avg_time, "us", iterations);
    
    std::cout << "Vector operations: " << std::fixed << std::setprecision(3) 
              << avg_time << " μs per operation" << std::endl;
}

void benchmark_collision_detection() {
    const int iterations = 5000;
    std::vector<GameEntity> entities;
    std::mt19937 gen(42);
    std::uniform_real_distribution<float> pos_dist(-500.0f, 500.0f);
    std::uniform_real_distribution<float> radius_dist(5.0f, 50.0f);
    
    // Generate test entities
    for (int i = 0; i < 100; ++i) {
        entities.emplace_back(i, Vec2(pos_dist(gen), pos_dist(gen)), radius_dist(gen));
    }
    
    Timer timer;
    timer.start();
    
    // Benchmark collision detection
    int collision_count = 0;
    for (int iter = 0; iter < iterations; ++iter) {
        for (size_t i = 0; i < entities.size(); ++i) {
            for (size_t j = i + 1; j < entities.size(); ++j) {
                float distance = entities[i].position.distance_to(entities[j].position);
                if (distance < entities[i].radius + entities[j].radius) {
                    collision_count++;
                }
            }
        }
    }
    
    double elapsed = timer.elapsed_us();
    double avg_time = elapsed / iterations;
    
    add_benchmark_result("collision_detection", avg_time, "us", iterations);
    
    std::cout << "Collision detection: " << std::fixed << std::setprecision(3) 
              << avg_time << " μs per frame (" << collision_count << " collisions detected)" << std::endl;
}

void benchmark_spatial_query() {
    const int iterations = 1000;
    const int entity_count = 1000;
    std::vector<GameEntity> entities;
    std::mt19937 gen(42);
    std::uniform_real_distribution<float> pos_dist(-1000.0f, 1000.0f);
    std::uniform_real_distribution<float> radius_dist(5.0f, 25.0f);
    
    // Generate test entities
    for (int i = 0; i < entity_count; ++i) {
        entities.emplace_back(i, Vec2(pos_dist(gen), pos_dist(gen)), radius_dist(gen));
    }
    
    Timer timer;
    timer.start();
    
    // Benchmark spatial queries (find entities within range)
    int found_count = 0;
    Vec2 query_center(0, 0);
    float query_radius = 100.0f;
    
    for (int iter = 0; iter < iterations; ++iter) {
        for (const auto& entity : entities) {
            if (entity.position.distance_to(query_center) <= query_radius) {
                found_count++;
            }
        }
    }
    
    double elapsed = timer.elapsed_us();
    double avg_time = elapsed / iterations;
    
    add_benchmark_result("spatial_query", avg_time, "us", iterations);
    
    std::cout << "Spatial query: " << std::fixed << std::setprecision(3) 
              << avg_time << " μs per query (" << found_count / iterations << " avg entities found)" << std::endl;
}

void benchmark_message_processing() {
    const int iterations = 10000;
    
    // Simulate message processing latency
    struct Message {
        int type;
        int player_id;
        Vec2 position;
        float timestamp;
    };
    
    std::vector<Message> messages;
    std::mt19937 gen(42);
    std::uniform_int_distribution<int> type_dist(1, 5);
    std::uniform_int_distribution<int> player_dist(1, 1000);
    std::uniform_real_distribution<float> pos_dist(-1000.0f, 1000.0f);
    std::uniform_real_distribution<float> time_dist(0.0f, 1000.0f);
    
    // Generate test messages
    for (int i = 0; i < iterations; ++i) {
        messages.push_back({
            type_dist(gen),
            player_dist(gen),
            Vec2(pos_dist(gen), pos_dist(gen)),
            time_dist(gen)
        });
    }
    
    Timer timer;
    timer.start();
    
    // Benchmark message processing
    volatile int processed = 0;
    for (const auto& msg : messages) {
        // Simulate message validation and processing
        if (msg.type > 0 && msg.player_id > 0) {
            if (msg.position.length() < 2000.0f) {
                processed++;
            }
        }
    }
    
    double elapsed = timer.elapsed_us();
    double avg_time = elapsed / iterations;
    
    add_benchmark_result("message_processing", avg_time, "us", iterations);
    
    std::cout << "Message processing: " << std::fixed << std::setprecision(3) 
              << avg_time << " μs per message (" << processed << " processed)" << std::endl;
}

void run_latency_benchmarks() {
    std::cout << "=== Latency Benchmarks ===" << std::endl;
    
    benchmark_vector_operations();
    benchmark_collision_detection();
    benchmark_spatial_query();
    benchmark_message_processing();
    
    std::cout << std::endl;
}