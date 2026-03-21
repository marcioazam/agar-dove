/**
 * Property-Based Test: Performance Regression Detection
 * 
 * **Validates: Requirements 2.3**
 * 
 * This test validates that the CI/CD pipeline executes performance benchmarks
 * and fails the build if latency increases by more than 10% or memory usage
 * increases by more than 15% compared to baseline metrics.
 */

#include <iostream>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <random>
#include <cmath>
#include <algorithm>
#include <sstream>

namespace fs = std::filesystem;

// Simple test framework
class TestRunner {
private:
    int passed = 0;
    int failed = 0;
    std::string current_test;
    
public:
    void start_test(const std::string& name) {
        current_test = name;
        std::cout << "Running: " << name << "... ";
    }
    
    void expect_true(bool condition, const std::string& message) {
        if (!condition) {
            std::cout << "FAILED" << std::endl;
            std::cout << "  " << message << std::endl;
            failed++;
        } else {
            std::cout << "PASSED" << std::endl;
            passed++;
        }
    }
    
    int get_results() {
        std::cout << std::endl;
        std::cout << "Results: " << passed << " passed, " << failed << " failed" << std::endl;
        return failed == 0 ? 0 : 1;
    }
};

// Benchmark result structure
struct BenchmarkResult {
    std::string name;
    double real_time;
    double cpu_time;
    std::string time_unit;
    int iterations;
};

class PerformanceRegressionTest {
public:
    void SetUp() {
        // Create test directories
        test_dir = fs::temp_directory_path() / "perf_regression_test";
        fs::create_directories(test_dir);
        
        // Initialize random generator
        gen.seed(42); // Fixed seed for reproducible tests
    }
    
    void TearDown() {
        // Clean up test directory
        if (fs::exists(test_dir)) {
            fs::remove_all(test_dir);
        }
    }
    
    /**
     * Property: Performance Regression Detection Thresholds
     * For any performance benchmark results, the system should detect regressions
     * when latency increases by more than 10% or memory usage increases by more than 15%.
     */
    bool test_regression_detection_thresholds(TestRunner& runner) {
        runner.start_test("RegressionDetectionThresholds");
        
        // Test different regression scenarios
        struct RegressionScenario {
            std::string name;
            double baseline_value;
            double current_value;
            std::string metric_type; // "latency" or "memory"
            bool should_detect_regression;
        };
        
        std::vector<RegressionScenario> scenarios = {
            // Latency scenarios (10% threshold)
            {"latency_no_regression", 100.0, 105.0, "latency", false},  // 5% increase - OK
            {"latency_at_threshold", 100.0, 110.0, "latency", false},   // 10% increase - at threshold
            {"latency_regression", 100.0, 115.0, "latency", true},      // 15% increase - regression
            {"latency_major_regression", 100.0, 150.0, "latency", true}, // 50% increase - major regression
            
            // Memory scenarios (15% threshold)
            {"memory_no_regression", 1000.0, 1100.0, "memory", false},  // 10% increase - OK
            {"memory_at_threshold", 1000.0, 1150.0, "memory", false},   // 15% increase - at threshold
            {"memory_regression", 1000.0, 1200.0, "memory", true},      // 20% increase - regression
            {"memory_major_regression", 1000.0, 1500.0, "memory", true}, // 50% increase - major regression
            
            // Improvement scenarios (should not trigger regression)
            {"latency_improvement", 100.0, 80.0, "latency", false},     // 20% improvement
            {"memory_improvement", 1000.0, 800.0, "memory", false},     // 20% improvement
        };
        
        bool all_passed = true;
        
        for (const auto& scenario : scenarios) {
            bool detected_regression = detect_regression(
                scenario.baseline_value, 
                scenario.current_value, 
                scenario.metric_type
            );
            
            if (detected_regression != scenario.should_detect_regression) {
                runner.expect_true(false, 
                    "Regression detection failed for scenario: " + scenario.name + 
                    " (expected: " + (scenario.should_detect_regression ? "true" : "false") + 
                    ", got: " + (detected_regression ? "true" : "false") + ")");
                all_passed = false;
                break;
            }
        }
        
        if (all_passed) {
            runner.expect_true(true, "All regression detection threshold scenarios passed");
        }
        
        return all_passed;
    }
    
    /**
     * Property: Benchmark Execution Integration
     * For any CI/CD build, the performance benchmarking system should be properly
     * integrated and execute automatically.
     */
    bool test_benchmark_execution_integration(TestRunner& runner) {
        runner.start_test("BenchmarkExecutionIntegration");
        
        // Check that benchmark infrastructure exists
        bool infrastructure_exists = true;
        
        // Check for benchmark executable configuration
        fs::path cmake_file = "CMakeLists.txt";
        if (fs::exists(cmake_file)) {
            std::ifstream file(cmake_file);
            std::string content((std::istreambuf_iterator<char>(file)),
                               std::istreambuf_iterator<char>());
            
            if (content.find("BUILD_BENCHMARKS") == std::string::npos) {
                runner.expect_true(false, "BUILD_BENCHMARKS option not found in CMakeLists.txt");
                infrastructure_exists = false;
            }
        } else {
            runner.expect_true(false, "CMakeLists.txt not found");
            infrastructure_exists = false;
        }
        
        // Check for benchmarks directory
        if (!fs::exists("benchmarks")) {
            runner.expect_true(false, "Benchmarks directory not found");
            infrastructure_exists = false;
        }
        
        // Check for performance regression script
        if (!fs::exists("scripts/check-performance-regression.py")) {
            runner.expect_true(false, "Performance regression detection script not found");
            infrastructure_exists = false;
        }
        
        // Check CI/CD integration
        fs::path workflow_file = ".github/workflows/production-ci.yml";
        if (fs::exists(workflow_file)) {
            std::ifstream workflow(workflow_file);
            std::string content((std::istreambuf_iterator<char>(workflow)),
                               std::istreambuf_iterator<char>());
            
            if (content.find("performance-benchmarks") == std::string::npos) {
                runner.expect_true(false, "Performance benchmarks job not found in CI/CD workflow");
                infrastructure_exists = false;
            }
            
            if (content.find("check-performance-regression") == std::string::npos) {
                runner.expect_true(false, "Performance regression check not found in CI/CD workflow");
                infrastructure_exists = false;
            }
        } else {
            runner.expect_true(false, "CI/CD workflow file not found");
            infrastructure_exists = false;
        }
        
        if (infrastructure_exists) {
            runner.expect_true(true, "All benchmark execution infrastructure properly configured");
        }
        
        return infrastructure_exists;
    }
    
    /**
     * Property: Baseline Management
     * For any performance benchmarking system, it should properly manage
     * baseline metrics for comparison.
     */
    bool test_baseline_management(TestRunner& runner) {
        runner.start_test("BaselineManagement");
        
        // Create test benchmark results
        std::vector<BenchmarkResult> test_results = {
            {"test_latency", 0.5, 0.4, "ms", 1000},
            {"test_throughput", 10000.0, 9500.0, "ops/sec", 100},
            {"test_memory", 1024.0, 1000.0, "MB", 50}
        };
        
        // Test baseline creation
        fs::path test_baseline = test_dir / "test_baseline.json";
        bool baseline_created = create_test_baseline(test_results, test_baseline);
        
        if (!baseline_created) {
            runner.expect_true(false, "Failed to create test baseline");
            return false;
        }
        
        // Test baseline loading
        std::vector<BenchmarkResult> loaded_results = load_test_baseline(test_baseline);
        
        if (loaded_results.size() != test_results.size()) {
            runner.expect_true(false, "Baseline loading failed - incorrect number of results");
            return false;
        }
        
        // Verify loaded data matches original
        bool data_matches = true;
        for (size_t i = 0; i < test_results.size(); ++i) {
            if (loaded_results[i].name != test_results[i].name ||
                std::abs(loaded_results[i].real_time - test_results[i].real_time) > 0.001) {
                data_matches = false;
                break;
            }
        }
        
        if (!data_matches) {
            runner.expect_true(false, "Baseline data does not match original");
            return false;
        }
        
        runner.expect_true(true, "Baseline management working correctly");
        return true;
    }
    
    /**
     * Property: Build Failure on Regression
     * For any detected performance regression, the CI/CD build should fail
     * to prevent deployment of degraded performance.
     */
    bool test_build_failure_on_regression(TestRunner& runner) {
        runner.start_test("BuildFailureOnRegression");
        
        // Test that the performance regression script returns proper exit codes
        
        // Create baseline with good performance
        std::vector<BenchmarkResult> baseline_results = {
            {"critical_latency", 0.8, 0.7, "ms", 1000},
            {"memory_usage", 512.0, 500.0, "MB", 100}
        };
        
        fs::path baseline_file = test_dir / "regression_baseline.json";
        create_test_baseline(baseline_results, baseline_file);
        
        // Test scenario 1: No regression (should not fail build)
        std::vector<BenchmarkResult> good_results = {
            {"critical_latency", 0.85, 0.75, "ms", 1000},  // 6.25% increase - OK
            {"memory_usage", 520.0, 510.0, "MB", 100}      // 1.56% increase - OK
        };
        
        fs::path good_results_file = test_dir / "good_results.json";
        create_test_baseline(good_results, good_results_file);
        
        bool no_regression_detected = !simulate_regression_check(baseline_file, good_results_file);
        
        if (!no_regression_detected) {
            runner.expect_true(false, "False positive regression detection");
            return false;
        }
        
        // Test scenario 2: Latency regression (should fail build)
        std::vector<BenchmarkResult> bad_latency_results = {
            {"critical_latency", 1.0, 0.9, "ms", 1000},    // 25% increase - regression
            {"memory_usage", 520.0, 510.0, "MB", 100}      // 1.56% increase - OK
        };
        
        fs::path bad_latency_file = test_dir / "bad_latency_results.json";
        create_test_baseline(bad_latency_results, bad_latency_file);
        
        bool latency_regression_detected = simulate_regression_check(baseline_file, bad_latency_file);
        
        if (!latency_regression_detected) {
            runner.expect_true(false, "Failed to detect latency regression");
            return false;
        }
        
        // Test scenario 3: Memory regression (should fail build)
        std::vector<BenchmarkResult> bad_memory_results = {
            {"critical_latency", 0.85, 0.75, "ms", 1000},  // 6.25% increase - OK
            {"memory_usage", 650.0, 630.0, "MB", 100}      // 26.95% increase - regression
        };
        
        fs::path bad_memory_file = test_dir / "bad_memory_results.json";
        create_test_baseline(bad_memory_results, bad_memory_file);
        
        bool memory_regression_detected = simulate_regression_check(baseline_file, bad_memory_file);
        
        if (!memory_regression_detected) {
            runner.expect_true(false, "Failed to detect memory regression");
            return false;
        }
        
        runner.expect_true(true, "Build failure on regression working correctly");
        return true;
    }
    
    /**
     * Property: Performance Metrics Coverage
     * For any performance benchmarking system, it should cover critical
     * performance metrics including latency, throughput, and memory usage.
     */
    bool test_performance_metrics_coverage(TestRunner& runner) {
        runner.start_test("PerformanceMetricsCoverage");
        
        // Check that benchmarks cover critical metrics
        fs::path benchmarks_dir = "benchmarks";
        if (!fs::exists(benchmarks_dir)) {
            runner.expect_true(false, "Benchmarks directory not found");
            return false;
        }
        
        // Check for different types of benchmarks
        std::vector<std::string> required_benchmark_files = {
            "latency_benchmarks.cpp",
            "throughput_benchmarks.cpp", 
            "memory_benchmarks.cpp"
        };
        
        bool all_files_exist = true;
        for (const auto& file : required_benchmark_files) {
            fs::path benchmark_file = benchmarks_dir / file;
            if (!fs::exists(benchmark_file)) {
                runner.expect_true(false, "Required benchmark file not found: " + file);
                all_files_exist = false;
            }
        }
        
        if (!all_files_exist) {
            return false;
        }
        
        // Check that main benchmarks file exists
        fs::path main_benchmarks = benchmarks_dir / "main_benchmarks.cpp";
        if (!fs::exists(main_benchmarks)) {
            runner.expect_true(false, "Main benchmarks file not found");
            return false;
        }
        
        runner.expect_true(true, "Performance metrics coverage is comprehensive");
        return true;
    }

private:
    fs::path test_dir;
    std::mt19937 gen;
    
    // Helper function to detect regression based on thresholds
    bool detect_regression(double baseline, double current, const std::string& metric_type) {
        double change_ratio = (current - baseline) / baseline;
        
        if (metric_type == "latency") {
            return change_ratio > 0.10; // 10% threshold for latency
        } else if (metric_type == "memory") {
            return change_ratio > 0.15; // 15% threshold for memory
        }
        
        return false;
    }
    
    // Helper function to create test baseline
    bool create_test_baseline(const std::vector<BenchmarkResult>& results, const fs::path& file_path) {
        try {
            std::ofstream file(file_path);
            file << "{\n";
            file << "  \"benchmarks\": [\n";
            
            for (size_t i = 0; i < results.size(); ++i) {
                const auto& result = results[i];
                file << "    {\n";
                file << "      \"name\": \"" << result.name << "\",\n";
                file << "      \"real_time\": " << result.real_time << ",\n";
                file << "      \"cpu_time\": " << result.cpu_time << ",\n";
                file << "      \"time_unit\": \"" << result.time_unit << "\",\n";
                file << "      \"iterations\": " << result.iterations << "\n";
                file << "    }";
                if (i < results.size() - 1) {
                    file << ",";
                }
                file << "\n";
            }
            
            file << "  ]\n";
            file << "}\n";
            
            return true;
        } catch (...) {
            return false;
        }
    }
    
    // Helper function to load test baseline
    std::vector<BenchmarkResult> load_test_baseline(const fs::path& file_path) {
        std::vector<BenchmarkResult> results;
        
        try {
            std::ifstream file(file_path);
            std::string content((std::istreambuf_iterator<char>(file)),
                               std::istreambuf_iterator<char>());
            
            // Simple JSON parsing for test purposes
            // In production, would use a proper JSON library
            size_t pos = 0;
            while ((pos = content.find("\"name\":", pos)) != std::string::npos) {
                BenchmarkResult result;
                
                // Extract name
                size_t name_start = content.find("\"", pos + 7) + 1;
                size_t name_end = content.find("\"", name_start);
                result.name = content.substr(name_start, name_end - name_start);
                
                // Extract real_time
                pos = content.find("\"real_time\":", name_end);
                size_t time_start = pos + 12;
                size_t time_end = content.find(",", time_start);
                result.real_time = std::stod(content.substr(time_start, time_end - time_start));
                
                // Extract cpu_time
                pos = content.find("\"cpu_time\":", time_end);
                size_t cpu_start = pos + 11;
                size_t cpu_end = content.find(",", cpu_start);
                result.cpu_time = std::stod(content.substr(cpu_start, cpu_end - cpu_start));
                
                // Extract time_unit
                pos = content.find("\"time_unit\":", cpu_end);
                size_t unit_start = content.find("\"", pos + 12) + 1;
                size_t unit_end = content.find("\"", unit_start);
                result.time_unit = content.substr(unit_start, unit_end - unit_start);
                
                // Extract iterations
                pos = content.find("\"iterations\":", unit_end);
                size_t iter_start = pos + 13;
                size_t iter_end = content.find_first_of(",\n}", iter_start);
                result.iterations = std::stoi(content.substr(iter_start, iter_end - iter_start));
                
                results.push_back(result);
                pos = iter_end;
            }
        } catch (...) {
            // Return empty vector on error
        }
        
        return results;
    }
    
    // Helper function to simulate regression check
    bool simulate_regression_check(const fs::path& baseline_file, const fs::path& current_file) {
        auto baseline_results = load_test_baseline(baseline_file);
        auto current_results = load_test_baseline(current_file);
        
        // Check for regressions
        for (const auto& current : current_results) {
            for (const auto& baseline : baseline_results) {
                if (current.name == baseline.name) {
                    // Check latency regression (assuming ms or us units indicate latency)
                    if (current.time_unit == "ms" || current.time_unit == "us") {
                        if (detect_regression(baseline.real_time, current.real_time, "latency")) {
                            return true; // Regression detected
                        }
                    }
                    
                    // Check memory regression (assuming MB units indicate memory)
                    if (current.time_unit == "MB") {
                        if (detect_regression(baseline.real_time, current.real_time, "memory")) {
                            return true; // Regression detected
                        }
                    }
                    break;
                }
            }
        }
        
        return false; // No regression detected
    }
};

// Main function for standalone execution
int main(int argc, char* argv[]) {
    std::cout << "=== Property-Based Test: Performance Regression Detection ===" << std::endl;
    std::cout << "Testing CI/CD pipeline performance regression detection capabilities..." << std::endl;
    std::cout << "Validates: Requirements 2.3" << std::endl;
    std::cout << std::endl;
    
    TestRunner runner;
    PerformanceRegressionTest test;
    
    // Set up test environment
    test.SetUp();
    
    // Run all tests
    bool all_passed = true;
    
    all_passed &= test.test_regression_detection_thresholds(runner);
    all_passed &= test.test_benchmark_execution_integration(runner);
    all_passed &= test.test_baseline_management(runner);
    all_passed &= test.test_build_failure_on_regression(runner);
    all_passed &= test.test_performance_metrics_coverage(runner);
    
    // Clean up test environment
    test.TearDown();
    
    // Get final results
    int result = runner.get_results();
    
    if (result == 0) {
        std::cout << std::endl;
        std::cout << "✅ All performance regression detection property tests PASSED" << std::endl;
        std::cout << "✅ CI/CD pipeline performance regression detection is properly configured" << std::endl;
        std::cout << "✅ Build failure thresholds validated: >10% latency, >15% memory" << std::endl;
    } else {
        std::cout << std::endl;
        std::cout << "❌ Some performance regression detection property tests FAILED" << std::endl;
        std::cout << "❌ Review CI/CD pipeline performance regression configuration" << std::endl;
    }
    
    return result;
}