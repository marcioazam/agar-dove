/**
 * Main Benchmarks Runner
 * 
 * This executable runs performance benchmarks and outputs results in JSON format
 * compatible with the performance regression detection system.
 */

#include <iostream>
#include <chrono>
#include <vector>
#include <string>
#include <fstream>
#include <iomanip>
#include <cmath>
#include <algorithm>
#include <random>

// Forward declarations
void run_latency_benchmarks();
void run_throughput_benchmarks();
void run_memory_benchmarks();

// Benchmark result structure
struct BenchmarkResult {
    std::string name;
    double real_time;
    double cpu_time;
    std::string time_unit;
    int iterations;
};

// Global results storage
std::vector<BenchmarkResult> g_results;

// Utility functions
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
    
    double elapsed_us() {
        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end_time - start_time);
        return duration.count() / 1000.0; // Convert to microseconds
    }

private:
    std::chrono::high_resolution_clock::time_point start_time;
};

void add_benchmark_result(const std::string& name, double time_value, 
                         const std::string& unit, int iterations) {
    BenchmarkResult result;
    result.name = name;
    result.real_time = time_value;
    result.cpu_time = time_value; // Simplified - in real benchmarks these might differ
    result.time_unit = unit;
    result.iterations = iterations;
    g_results.push_back(result);
}

void output_json_results(const std::string& filename = "") {
    std::ostream* out = &std::cout;
    std::ofstream file;
    
    if (!filename.empty()) {
        file.open(filename);
        out = &file;
    }
    
    *out << "{\n";
    *out << "  \"benchmarks\": [\n";
    
    for (size_t i = 0; i < g_results.size(); ++i) {
        const auto& result = g_results[i];
        *out << "    {\n";
        *out << "      \"name\": \"" << result.name << "\",\n";
        *out << "      \"real_time\": " << std::fixed << std::setprecision(3) << result.real_time << ",\n";
        *out << "      \"cpu_time\": " << std::fixed << std::setprecision(3) << result.cpu_time << ",\n";
        *out << "      \"time_unit\": \"" << result.time_unit << "\",\n";
        *out << "      \"iterations\": " << result.iterations << "\n";
        *out << "    }";
        if (i < g_results.size() - 1) {
            *out << ",";
        }
        *out << "\n";
    }
    
    *out << "  ]\n";
    *out << "}\n";
}

void print_help() {
    std::cout << "Agar-lite Performance Benchmarks\n";
    std::cout << "Usage: benchmarks [options]\n";
    std::cout << "Options:\n";
    std::cout << "  --benchmark_format=json    Output results in JSON format\n";
    std::cout << "  --benchmark_out=<file>     Write results to file\n";
    std::cout << "  --help                     Show this help message\n";
}

int main(int argc, char* argv[]) {
    std::string output_format = "console";
    std::string output_file = "";
    
    // Parse command line arguments
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        
        if (arg == "--help") {
            print_help();
            return 0;
        } else if (arg.find("--benchmark_format=") == 0) {
            output_format = arg.substr(19);
        } else if (arg.find("--benchmark_out=") == 0) {
            output_file = arg.substr(16);
        }
    }
    
    std::cout << "=== Agar-lite Performance Benchmarks ===" << std::endl;
    std::cout << "Running comprehensive performance tests..." << std::endl;
    std::cout << std::endl;
    
    // Run all benchmark suites
    run_latency_benchmarks();
    run_throughput_benchmarks();
    run_memory_benchmarks();
    
    std::cout << std::endl;
    std::cout << "=== Benchmark Results ===" << std::endl;
    
    if (output_format == "json") {
        output_json_results(output_file);
    } else {
        // Console output
        for (const auto& result : g_results) {
            std::cout << result.name << ": " 
                      << std::fixed << std::setprecision(3) << result.real_time 
                      << " " << result.time_unit 
                      << " (" << result.iterations << " iterations)" << std::endl;
        }
    }
    
    std::cout << std::endl;
    std::cout << "✅ All benchmarks completed successfully" << std::endl;
    
    return 0;
}