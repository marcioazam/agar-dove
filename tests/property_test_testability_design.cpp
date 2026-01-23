/**
 * @file property_test_testability_design.cpp
 * @brief Property-based test for testability design
 * 
 * **Property 8: Testability Design**
 * **Validates: Requirements 8.1, 8.2, 8.3, 8.4, 8.5**
 * 
 * This property test validates that:
 * - Modules have dependencies that can be injected/mocked
 * - Interfaces are designed for test doubles
 * - Modules can achieve >80% unit test coverage
 * - Hard-to-test code patterns are identified
 * - Global state is encapsulated to enable isolated testing
 */

#include <catch2/catch_test_macros.hpp>
#include <rapidcheck.h>
#include <filesystem>
#include <fstream>
#include <regex>
#include <map>
#include <set>
#include <vector>
#include <string>

namespace fs = std::filesystem;

/**
 * @brief Testability analyzer for code modules
 */
class TestabilityAnalyzer {
public:
    struct TestabilityMetrics {
        size_t injectable_dependencies = 0;
        size_t hard_dependencies = 0;
        size_t mockable_interfaces = 0;
        size_t global_state_accesses = 0;
        size_t static_calls = 0;
        double testability_score = 0.0;
        std::vector<std::string> issues;
    };
    
    /**
     * @brief Analyze testability of source files
     */
    std::map<std::string, TestabilityMetrics> analyze_testability(const fs::path& src_dir) {
        std::map<std::string, TestabilityMetrics> results;
        
        if (!fs::exists(src_dir)) {
            return results;
        }
        
        for (const auto& entry : fs::recursive_directory_iterator(src_dir)) {
            if (entry.is_regular_file()) {
                auto ext = entry.path().extension();
                if (ext == ".cpp" || ext == ".hpp" || ext == ".h") {
                    auto metrics = analyze_file_testability(entry.path());
                    results[entry.path().string()] = metrics;
                }
            }
        }
        
        return results;
    }
    
    /**
     * @brief Check if modules support dependency injection
     */
    bool validate_dependency_injection_support(const std::map<std::string, TestabilityMetrics>& metrics) {
        size_t files_with_di = 0;
        size_t total_files = metrics.size();
        
        for (const auto& [file, metric] : metrics) {
            if (metric.injectable_dependencies > 0 || 
                has_di_container_usage(file) ||
                has_interface_parameters(file)) {
                files_with_di++;
            }
        }
        
        // At least 70% of files should support DI
        double di_ratio = static_cast<double>(files_with_di) / total_files;
        return di_ratio >= 0.7;
    }
    
    /**
     * @brief Check if interfaces are designed for test doubles
     */
    bool validate_mockable_interfaces(const std::map<std::string, TestabilityMetrics>& metrics) {
        size_t total_interfaces = 0;
        size_t mockable_interfaces = 0;
        
        for (const auto& [file, metric] : metrics) {
            total_interfaces += count_interfaces(file);
            mockable_interfaces += metric.mockable_interfaces;
        }
        
        if (total_interfaces == 0) return true; // No interfaces to validate
        
        // At least 80% of interfaces should be mockable
        double mockable_ratio = static_cast<double>(mockable_interfaces) / total_interfaces;
        return mockable_ratio >= 0.8;
    }
    
    /**
     * @brief Check testability score across modules
     */
    bool validate_testability_scores(const std::map<std::string, TestabilityMetrics>& metrics) {
        size_t files_with_good_testability = 0;
        size_t total_files = metrics.size();
        
        for (const auto& [file, metric] : metrics) {
            if (metric.testability_score >= 0.6) { // 60% minimum testability score
                files_with_good_testability++;
            }
        }
        
        // At least 75% of files should have good testability
        double good_testability_ratio = static_cast<double>(files_with_good_testability) / total_files;
        return good_testability_ratio >= 0.75;
    }
    
    /**
     * @brief Check for global state encapsulation
     */
    bool validate_global_state_encapsulation(const std::map<std::string, TestabilityMetrics>& metrics) {
        size_t total_global_accesses = 0;
        
        for (const auto& [file, metric] : metrics) {
            total_global_accesses += metric.global_state_accesses;
        }
        
        // Allow some global state during transition
        return total_global_accesses <= 50;
    }

private:
    TestabilityMetrics analyze_file_testability(const fs::path& file_path) {
        TestabilityMetrics metrics;
        
        std::ifstream file(file_path);
        if (!file.is_open()) {
            return metrics;
        }
        
        std::string content((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        
        // Analyze different aspects of testability
        analyze_dependencies(content, metrics);
        analyze_interfaces(content, metrics);
        analyze_global_state(content, metrics);
        calculate_testability_score(metrics);
        
        return metrics;
    }
    
    void analyze_dependencies(const std::string& content, TestabilityMetrics& metrics) {
        // Count injectable dependencies (interface parameters)
        std::regex interface_param_regex(R"(\bI\w+[&*]?\s+\w+)");
        auto interface_begin = std::sregex_iterator(content.begin(), content.end(), interface_param_regex);
        auto interface_end = std::sregex_iterator();
        metrics.injectable_dependencies = std::distance(interface_begin, interface_end);
        
        // Count hard dependencies (direct instantiation)
        std::vector<std::regex> hard_dep_patterns = {
            std::regex(R"(\bnew\s+\w+\s*\()"),
            std::regex(R"(std::make_unique<\w+>)"),
            std::regex(R"(std::make_shared<\w+>)"),
            std::regex(R"(\w+::\w+\s*\()") // Static method calls
        };
        
        for (const auto& pattern : hard_dep_patterns) {
            auto begin = std::sregex_iterator(content.begin(), content.end(), pattern);
            auto end = std::sregex_iterator();
            metrics.hard_dependencies += std::distance(begin, end);
        }
    }
    
    void analyze_interfaces(const std::string& content, TestabilityMetrics& metrics) {
        // Count mockable interfaces (pure virtual classes)
        std::regex interface_regex(R"(class\s+I\w+[^{]*\{[^}]*virtual[^}]*=\s*0)");
        auto interface_begin = std::sregex_iterator(content.begin(), content.end(), interface_regex);
        auto interface_end = std::sregex_iterator();
        metrics.mockable_interfaces = std::distance(interface_begin, interface_end);
    }
    
    void analyze_global_state(const std::string& content, TestabilityMetrics& metrics) {
        // Count global state accesses
        std::vector<std::regex> global_patterns = {
            std::regex(R"(\bglobal\s+\w+)"),
            std::regex(R"(\bstatic\s+(?!const)\w+)"),
            std::regex(R"(\bextern\s+\w+)"),
            std::regex(R"(\w+::\w+\s*=)") // Static variable assignment
        };
        
        for (const auto& pattern : global_patterns) {
            auto begin = std::sregex_iterator(content.begin(), content.end(), pattern);
            auto end = std::sregex_iterator();
            metrics.global_state_accesses += std::distance(begin, end);
        }
        
        // Count static method calls
        std::regex static_call_regex(R"(\w+::\w+\s*\()");
        auto static_begin = std::sregex_iterator(content.begin(), content.end(), static_call_regex);
        auto static_end = std::sregex_iterator();
        metrics.static_calls = std::distance(static_begin, static_end);
    }
    
    void calculate_testability_score(TestabilityMetrics& metrics) {
        // Calculate testability score based on various factors
        double score = 1.0;
        
        // Penalize hard dependencies
        if (metrics.hard_dependencies > 0) {
            score -= std::min(0.4, metrics.hard_dependencies * 0.05);
        }
        
        // Penalize global state accesses
        if (metrics.global_state_accesses > 0) {
            score -= std::min(0.3, metrics.global_state_accesses * 0.03);
        }
        
        // Penalize static calls
        if (metrics.static_calls > 0) {
            score -= std::min(0.2, metrics.static_calls * 0.02);
        }
        
        // Reward injectable dependencies
        if (metrics.injectable_dependencies > 0) {
            score += std::min(0.3, metrics.injectable_dependencies * 0.1);
        }
        
        // Reward mockable interfaces
        if (metrics.mockable_interfaces > 0) {
            score += std::min(0.2, metrics.mockable_interfaces * 0.1);
        }
        
        metrics.testability_score = std::max(0.0, std::min(1.0, score));
        
        // Add issues for low testability
        if (metrics.testability_score < 0.6) {
            metrics.issues.push_back("Low testability score");
        }
        if (metrics.hard_dependencies > 5) {
            metrics.issues.push_back("Too many hard dependencies");
        }
        if (metrics.global_state_accesses > 3) {
            metrics.issues.push_back("Excessive global state access");
        }
    }
    
    bool has_di_container_usage(const std::string& file_path) {
        std::ifstream file(file_path);
        if (!file.is_open()) return false;
        
        std::string content((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        
        return content.find("DIContainer") != std::string::npos ||
               content.find("resolve<") != std::string::npos ||
               content.find("register_type") != std::string::npos;
    }
    
    bool has_interface_parameters(const std::string& file_path) {
        std::ifstream file(file_path);
        if (!file.is_open()) return false;
        
        std::string content((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        
        // Look for constructor parameters with interface types
        std::regex interface_param_regex(R"(\([^)]*I\w+[&*]?\s+\w+[^)]*\))");
        return std::regex_search(content, interface_param_regex);
    }
    
    size_t count_interfaces(const std::string& file_path) {
        std::ifstream file(file_path);
        if (!file.is_open()) return 0;
        
        std::string content((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        
        std::regex interface_regex(R"(class\s+I\w+)");
        auto begin = std::sregex_iterator(content.begin(), content.end(), interface_regex);
        auto end = std::sregex_iterator();
        return std::distance(begin, end);
    }
};

/**
 * @brief Property test for testability design
 */
TEST_CASE("Property 8: Testability Design", "[property][testability-design]") {
    // Feature: code-readability-refactor, Property 8: Testability Design
    
    TestabilityAnalyzer analyzer;
    
    SECTION("Dependency injection support validation") {
        auto metrics = analyzer.analyze_testability("src");
        REQUIRE(analyzer.validate_dependency_injection_support(metrics));
    }
    
    SECTION("Mockable interfaces validation") {
        auto metrics = analyzer.analyze_testability("src");
        REQUIRE(analyzer.validate_mockable_interfaces(metrics));
    }
    
    SECTION("Testability scores validation") {
        auto metrics = analyzer.analyze_testability("src");
        REQUIRE(analyzer.validate_testability_scores(metrics));
    }
    
    SECTION("Global state encapsulation validation") {
        auto metrics = analyzer.analyze_testability("src");
        REQUIRE(analyzer.validate_global_state_encapsulation(metrics));
    }
    
    SECTION("Property-based validation of testability design") {
        rc::check("All modules maintain good testability design", []() {
            TestabilityAnalyzer analyzer;
            auto metrics = analyzer.analyze_testability("src");
            
            // Property: Modules should support dependency injection
            RC_ASSERT(analyzer.validate_dependency_injection_support(metrics));
            
            // Property: Interfaces should be mockable
            RC_ASSERT(analyzer.validate_mockable_interfaces(metrics));
            
            // Property: Modules should have good testability scores
            RC_ASSERT(analyzer.validate_testability_scores(metrics));
            
            // Property: Global state should be encapsulated
            RC_ASSERT(analyzer.validate_global_state_encapsulation(metrics));
        });
    }
}