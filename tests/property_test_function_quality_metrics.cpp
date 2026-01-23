/**
 * @file property_test_function_quality_metrics.cpp
 * @brief Property-based tests for function quality metrics
 * 
 * **Validates: Requirements 4.1, 4.2, 4.3, 4.4, 4.5**
 * 
 * Tests that all functions in the refactored codebase meet quality standards:
 * - Functions ≤50 lines
 * - Cyclomatic complexity ≤10
 * - Nesting depth ≤3 levels
 * - Single logical operation per function
 */

#include <catch2/catch_test_macros.hpp>
#include <rapidcheck.h>
#include "../src/utils/code_analyzer.hpp"
#include <filesystem>
#include <fstream>
#include <regex>
#include <algorithm>

using namespace agar;

namespace {

/**
 * @brief Generate a C++ function with specified characteristics
 */
struct FunctionGenerator {
    size_t line_count;
    size_t complexity;
    size_t nesting_depth;
    std::string name;
    
    std::string generate() const {
        std::ostringstream oss;
        oss << "void " << name << "() {\n";
        
        // Generate function body with specified characteristics
        generate_body(oss, line_count - 2, complexity - 1, nesting_depth);
        
        oss << "}\n";
        return oss.str();
    }
    
private:
    void generate_body(std::ostringstream& oss, size_t remaining_lines, 
                      size_t remaining_complexity, size_t max_depth) const {
        size_t current_depth = 0;
        
        while (remaining_lines > 0 && (remaining_complexity > 0 || current_depth > 0)) {
            if (remaining_complexity > 0 && current_depth < max_depth) {
                // Add control flow statement
                oss << std::string(current_depth * 4, ' ') << "if (condition) {\n";
                current_depth++;
                remaining_complexity--;
                remaining_lines--;
            } else if (current_depth > 0) {
                // Close a block
                current_depth--;
                oss << std::string(current_depth * 4, ' ') << "}\n";
                remaining_lines--;
            } else {
                // Add simple statement
                oss << std::string(current_depth * 4, ' ') << "statement();\n";
                remaining_lines--;
            }
        }
        
        // Close any remaining blocks
        while (current_depth > 0) {
            current_depth--;
            oss << std::string(current_depth * 4, ' ') << "}\n";
        }
    }
};

/**
 * @brief Analyze function metrics from source code
 */
struct FunctionMetrics {
    size_t line_count = 0;
    size_t cyclomatic_complexity = 0;
    size_t nesting_depth = 0;
    bool has_single_responsibility = true;
    
    static FunctionMetrics analyze_function(const std::string& function_code) {
        FunctionMetrics metrics;
        
        // Count lines
        metrics.line_count = std::count(function_code.begin(), function_code.end(), '\n');
        
        // Calculate cyclomatic complexity (simplified)
        std::vector<std::string> complexity_keywords = {"if", "while", "for", "switch", "case", "catch"};
        metrics.cyclomatic_complexity = 1; // Base complexity
        
        for (const auto& keyword : complexity_keywords) {
            size_t pos = 0;
            while ((pos = function_code.find(keyword, pos)) != std::string::npos) {
                // Simple check to avoid counting in comments/strings
                if (pos == 0 || !std::isalnum(function_code[pos - 1])) {
                    if (pos + keyword.length() >= function_code.length() || 
                        !std::isalnum(function_code[pos + keyword.length()])) {
                        metrics.cyclomatic_complexity++;
                    }
                }
                pos += keyword.length();
            }
        }
        
        // Calculate nesting depth
        size_t current_depth = 0;
        for (char c : function_code) {
            if (c == '{') {
                current_depth++;
                metrics.nesting_depth = std::max(metrics.nesting_depth, current_depth);
            } else if (c == '}') {
                if (current_depth > 0) {
                    current_depth--;
                }
            }
        }
        
        // Check for single responsibility (simplified heuristic)
        // Functions with multiple distinct operations often have multiple return statements
        // or multiple distinct code blocks
        size_t return_count = 0;
        size_t pos = 0;
        while ((pos = function_code.find("return", pos)) != std::string::npos) {
            return_count++;
            pos += 6;
        }
        
        // Heuristic: more than 3 returns might indicate multiple responsibilities
        if (return_count > 3) {
            metrics.has_single_responsibility = false;
        }
        
        return metrics;
    }
};

/**
 * @brief Get all C++ source files in the project
 */
std::vector<std::filesystem::path> get_source_files() {
    std::vector<std::filesystem::path> files;
    
    for (const auto& dir : {"src", "include"}) {
        if (std::filesystem::exists(dir)) {
            for (const auto& entry : std::filesystem::recursive_directory_iterator(dir)) {
                if (entry.is_regular_file()) {
                    auto ext = entry.path().extension();
                    if (ext == ".cpp" || ext == ".hpp" || ext == ".h") {
                        files.push_back(entry.path());
                    }
                }
            }
        }
    }
    
    return files;
}

/**
 * @brief Extract functions from C++ source file
 */
std::vector<std::string> extract_functions(const std::filesystem::path& file_path) {
    std::vector<std::string> functions;
    
    std::ifstream file(file_path);
    if (!file.is_open()) {
        return functions;
    }
    
    std::string content((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
    
    // Simple regex to find function definitions
    // This is a simplified approach - a real implementation would use a proper parser
    std::regex function_regex(R"((\w+\s+)*\w+\s+\w+::\w+\s*\([^)]*\)\s*\{[^}]*\})");
    std::sregex_iterator iter(content.begin(), content.end(), function_regex);
    std::sregex_iterator end;
    
    for (; iter != end; ++iter) {
        functions.push_back(iter->str());
    }
    
    return functions;
}

} // anonymous namespace

TEST_CASE("Property 4: Function Quality Metrics", "[property][function-quality]") {
    // **Validates: Requirements 4.1, 4.2, 4.3, 4.4, 4.5**
    
    SECTION("Generated functions meet quality standards") {
        rc::check("Functions with good metrics pass quality checks", []() {
            auto line_count = *rc::gen::inRange<size_t>(5, 50);
            auto complexity = *rc::gen::inRange<size_t>(1, 10);
            auto nesting = *rc::gen::inRange<size_t>(1, 3);
            auto name = *rc::gen::container<std::string>(rc::gen::inRange(5, 20), 
                                                        rc::gen::elementOf({'a', 'b', 'c', 'd', 'e'}));
            
            FunctionGenerator generator{line_count, complexity, nesting, name};
            std::string function_code = generator.generate();
            
            auto metrics = FunctionMetrics::analyze_function(function_code);
            
            RC_ASSERT(metrics.line_count <= 50);
            RC_ASSERT(metrics.cyclomatic_complexity <= 10);
            RC_ASSERT(metrics.nesting_depth <= 3);
            RC_ASSERT(metrics.has_single_responsibility);
        });
    }
    
    SECTION("Functions exceeding limits are flagged") {
        rc::check("Functions exceeding limits are properly identified", []() {
            auto line_count = *rc::gen::inRange<size_t>(51, 100);
            auto complexity = *rc::gen::inRange<size_t>(11, 20);
            auto nesting = *rc::gen::inRange<size_t>(4, 8);
            auto name = *rc::gen::container<std::string>(rc::gen::inRange(5, 20), 
                                                        rc::gen::elementOf({'a', 'b', 'c', 'd', 'e'}));
            
            FunctionGenerator generator{line_count, complexity, nesting, name};
            std::string function_code = generator.generate();
            
            auto metrics = FunctionMetrics::analyze_function(function_code);
            
            // At least one metric should exceed limits
            bool exceeds_limits = (metrics.line_count > 50) ||
                                 (metrics.cyclomatic_complexity > 10) ||
                                 (metrics.nesting_depth > 3);
            
            RC_ASSERT(exceeds_limits);
        });
    }
}

TEST_CASE("Real codebase function quality validation", "[property][function-quality][integration]") {
    // **Validates: Requirements 4.1, 4.2, 4.3, 4.4, 4.5**
    
    auto source_files = get_source_files();
    
    REQUIRE(!source_files.empty());
    
    for (const auto& file_path : source_files) {
        DYNAMIC_SECTION("Analyzing functions in " << file_path.string()) {
            auto functions = extract_functions(file_path);
            
            for (const auto& function_code : functions) {
                auto metrics = FunctionMetrics::analyze_function(function_code);
                
                // Requirement 4.1: Functions should not exceed 50 lines
                INFO("Function exceeds 50 lines: " << metrics.line_count << " lines");
                CHECK(metrics.line_count <= 50);
                
                // Requirement 4.2: Cyclomatic complexity should be ≤10
                INFO("Function exceeds complexity limit: " << metrics.cyclomatic_complexity);
                CHECK(metrics.cyclomatic_complexity <= 10);
                
                // Requirement 4.3: Nesting depth should be ≤3
                INFO("Function exceeds nesting limit: " << metrics.nesting_depth << " levels");
                CHECK(metrics.nesting_depth <= 3);
                
                // Requirement 4.4: Functions should have single responsibility
                INFO("Function may have multiple responsibilities");
                CHECK(metrics.has_single_responsibility);
            }
        }
    }
}

TEST_CASE("Code analyzer integration for function metrics", "[property][function-quality][analyzer]") {
    // **Validates: Requirements 4.1, 4.2, 4.3, 4.4, 4.5**
    
    CodeAnalyzer analyzer;
    auto source_files = get_source_files();
    
    REQUIRE(!source_files.empty());
    
    rc::check("Code analyzer correctly identifies function quality issues", [&]() {
        auto file_index = *rc::gen::inRange<size_t>(0, source_files.size());
        const auto& file_path = source_files[file_index];
        
        auto analysis = analyzer.analyze_file(file_path);
        
        // If the file has quality issues, they should be properly identified
        if (analysis.needs_refactoring) {
            RC_ASSERT(!analysis.issues.empty());
            RC_ASSERT(!analysis.suggestions.empty());
        }
        
        // Metrics should be reasonable
        RC_ASSERT(analysis.metrics.line_count > 0);
        RC_ASSERT(analysis.metrics.cyclomatic_complexity >= 1);
        RC_ASSERT(analysis.metrics.nesting_depth >= 0);
        
        return true;
    });
}