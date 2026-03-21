/**
 * Memory Benchmarks
 * 
 * Tests memory allocation and management performance.
 */

#include <iostream>
#include <chrono>
#include <vector>
#include <memory>
#include <random>
#include <algorithm>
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

// Simple game object for memory testing
struct GameObject {
    float x, y;
    float vx, vy;
    float radius;
    int id;
    bool active;
    
    GameObject(int id, float x, float y, float r) 
        : x(x), y(y), vx(0), vy(0), radius(r), id(id), active(true) {}
};

void benchmark_dynamic_allocation() {
    const int iterations = 10000;
    const int objects_per_iteration = 100;
    
    Timer timer;
    timer.start();
    
    // Benchmark dynamic allocation and deallocation
    for (int iter = 0; iter < iterations; ++iter) {
        std::vector<std::unique_ptr<GameObject>> objects;
        objects.reserve(objects_per_iteration);
        
        // Allocate objects
        for (int i = 0; i < objects_per_iteration; ++i) {
            objects.push_back(std::make_unique<GameObject>(i, 
                static_cast<float>(i), static_cast<float>(i), 10.0f));
        }
        
        // Objects are automatically deallocated when vector goes out of scope
    }
    
    double elapsed = timer.elapsed_ms();
    double total_allocations = iterations * objects_per_iteration;
    double allocations_per_second = total_allocations / (elapsed / 1000.0);
    
    add_benchmark_result("dynamic_allocation", allocations_per_second, "allocs/sec", static_cast<int>(total_allocations));
    
    std::cout << "Dynamic allocation: " << std::fixed << std::setprecision(0) 
              << allocations_per_second << " allocations/sec" << std::endl;
}

void benchmark_vector_memory_operations() {
    const int iterations = 1000;
    const int vector_size = 10000;
    
    Timer timer;
    timer.start();
    
    // Benchmark vector operations
    for (int iter = 0; iter < iterations; ++iter) {
        std::vector<GameObject> objects;
        objects.reserve(vector_size);
        
        // Fill vector
        for (int i = 0; i < vector_size; ++i) {
            objects.emplace_back(i, static_cast<float>(i), static_cast<float>(i), 5.0f);
        }
        
        // Simulate some operations
        for (auto& obj : objects) {
            obj.x += 1.0f;
            obj.y += 1.0f;
        }
        
        // Remove inactive objects (simulate cleanup)
        if (iter % 10 == 0) {
            objects.erase(
                std::remove_if(objects.begin(), objects.end(),
                    [](const GameObject& obj) { return !obj.active; }),
                objects.end()
            );
        }
    }
    
    double elapsed = timer.elapsed_ms();
    double operations_per_second = (iterations * vector_size) / (elapsed / 1000.0);
    
    add_benchmark_result("vector_operations", operations_per_second, "ops/sec", iterations * vector_size);
    
    std::cout << "Vector operations: " << std::fixed << std::setprecision(0) 
              << operations_per_second << " operations/sec" << std::endl;
}

// Simple object pool for benchmarking
template<typename T>
class ObjectPool {
private:
    std::vector<std::unique_ptr<T>> pool;
    std::vector<T*> available;
    
public:
    ObjectPool(size_t initial_size) {
        pool.reserve(initial_size);
        available.reserve(initial_size);
        
        for (size_t i = 0; i < initial_size; ++i) {
            auto obj = std::make_unique<T>(static_cast<int>(i), 0.0f, 0.0f, 10.0f);
            available.push_back(obj.get());
            pool.push_back(std::move(obj));
        }
    }
    
    T* acquire() {
        if (available.empty()) {
            return nullptr;
        }
        
        T* obj = available.back();
        available.pop_back();
        return obj;
    }
    
    void release(T* obj) {
        if (obj) {
            available.push_back(obj);
        }
    }
    
    size_t available_count() const {
        return available.size();
    }
};

void benchmark_object_pooling() {
    const int iterations = 10000;
    const int pool_size = 1000;
    const int operations_per_iteration = 100;
    
    ObjectPool<GameObject> pool(pool_size);
    
    Timer timer;
    timer.start();
    
    // Benchmark object pooling
    std::mt19937 gen(42);
    std::uniform_int_distribution<int> op_dist(0, 1); // 0 = acquire, 1 = release
    std::vector<GameObject*> active_objects;
    active_objects.reserve(pool_size);
    
    for (int iter = 0; iter < iterations; ++iter) {
        for (int op = 0; op < operations_per_iteration; ++op) {
            if (op_dist(gen) == 0 || active_objects.empty()) {
                // Acquire object
                GameObject* obj = pool.acquire();
                if (obj) {
                    active_objects.push_back(obj);
                }
            } else {
                // Release object
                if (!active_objects.empty()) {
                    GameObject* obj = active_objects.back();
                    active_objects.pop_back();
                    pool.release(obj);
                }
            }
        }
    }
    
    // Release all remaining objects
    for (GameObject* obj : active_objects) {
        pool.release(obj);
    }
    
    double elapsed = timer.elapsed_ms();
    double total_operations = iterations * operations_per_iteration;
    double operations_per_second = total_operations / (elapsed / 1000.0);
    
    add_benchmark_result("object_pooling", operations_per_second, "ops/sec", static_cast<int>(total_operations));
    
    std::cout << "Object pooling: " << std::fixed << std::setprecision(0) 
              << operations_per_second << " pool operations/sec" << std::endl;
}

void benchmark_memory_access_patterns() {
    const int iterations = 1000;
    const int array_size = 100000;
    
    // Create test data
    std::vector<float> data(array_size);
    std::mt19937 gen(42);
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    
    for (float& value : data) {
        value = dist(gen);
    }
    
    Timer timer;
    
    // Sequential access benchmark
    timer.start();
    volatile float sequential_sum = 0.0f;
    for (int iter = 0; iter < iterations; ++iter) {
        for (size_t i = 0; i < data.size(); ++i) {
            sequential_sum += data[i];
        }
    }
    double sequential_elapsed = timer.elapsed_ms();
    
    // Random access benchmark
    std::vector<size_t> indices(array_size);
    std::iota(indices.begin(), indices.end(), 0);
    std::shuffle(indices.begin(), indices.end(), gen);
    
    timer.start();
    volatile float random_sum = 0.0f;
    for (int iter = 0; iter < iterations; ++iter) {
        for (size_t idx : indices) {
            random_sum += data[idx];
        }
    }
    double random_elapsed = timer.elapsed_ms();
    
    double sequential_ops_per_sec = (iterations * array_size) / (sequential_elapsed / 1000.0);
    double random_ops_per_sec = (iterations * array_size) / (random_elapsed / 1000.0);
    
    add_benchmark_result("sequential_memory_access", sequential_ops_per_sec, "ops/sec", iterations * array_size);
    add_benchmark_result("random_memory_access", random_ops_per_sec, "ops/sec", iterations * array_size);
    
    std::cout << "Sequential memory access: " << std::fixed << std::setprecision(0) 
              << sequential_ops_per_sec << " ops/sec" << std::endl;
    std::cout << "Random memory access: " << std::fixed << std::setprecision(0) 
              << random_ops_per_sec << " ops/sec" << std::endl;
}

void run_memory_benchmarks() {
    std::cout << "=== Memory Benchmarks ===" << std::endl;
    
    benchmark_dynamic_allocation();
    benchmark_vector_memory_operations();
    benchmark_object_pooling();
    benchmark_memory_access_patterns();
    
    std::cout << std::endl;
}