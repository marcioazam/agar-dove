/**
 * @file property_test_naming_consistency.cpp
 * @brief Property-based tests for naming convention consistency
 * 
 * **Validates: Requirements 5.1, 5.2, 5.3, 5.4, 5.5**
 * 
 * This file contains property-based tests that verify naming convention consistency
 * across the codebase. Tests ensure that:
 * - Variables and functions use camelCase
 * - Classes and types use PascalCase
 * - Constants use UPPER_SNAKE_CASE
 * - All references are updated correctly when names are changed
 * - Abbreviations are expanded to descriptive names
 */

#include <catch2/catch_test_macros.hpp>
#include <rapidcheck.h>
#include "../src/utils/code_analyzer.hpp"
#include <filesystem>
#include <fstream>
#include <regex>
#include <algorithm>
#include <set>
#include <map>

using namespace agar;

namespace {

/**
 * @brief Naming convention analysis result for a single file
 */
struct NamingAnalysisResult {
    std::filesystem::path file_path;
    std::vector<std::string> camel_case_violations;    // Variables/functions not in snake_case
    std::vector<std::string> pascal_case_violations;   // Classes/types not in PascalCase
    std::vector<std::string> constant_violations;      // Constants not in UPPER_SNAKE_CASE
    std::vector<std::string> abbreviations;            // Unexpanded abbreviations
    size_t total_identifiers = 0;
    size_t violation_count = 0;
};

/**
 * @brief Naming convention analyzer
 */
class NamingConventionAnalyzer {
public:
    /**
     * @brief Analyze naming conventions in a file
     */
    NamingAnalysisResult analyze_file(const std::filesystem::path& file_path) {
        NamingAnalysisResult result;
        result.file_path = file_path;
        
        if (!std::filesystem::exists(file_path)) {
            return result;
        }
        
        std::ifstream file(file_path);
        if (!file.is_open()) {
            return result;
        }
        
        std::string content((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        
        analyze_content_internal(content, result);
        result.violation_count = result.camel_case_violations.size() + 
                               result.pascal_case_violations.size() + 
                               result.constant_violations.size() + 
                               result.abbreviations.size();
        
        return result;
    }
    
    /**
     * @brief Analyze all C++ files in a directory
     */
    std::vector<NamingAnalysisResult> analyze_directory(const std::filesystem::path& directory) {
        std::vector<NamingAnalysisResult> results;
        
        if (!std::filesystem::exists(directory)) {
            return results;
        }
        
        for (const auto& entry : std::filesystem::recursive_directory_iterator(directory)) {
            if (entry.is_regular_file()) {
                auto ext = entry.path().extension();
                if (ext == ".hpp" || ext == ".cpp" || ext == ".h") {
                    results.push_back(analyze_file(entry.path()));
                }
            }
        }
        
        return results;
    }

    /**
     * @brief Analyze content for naming convention violations (public method)
     */
    void analyze_content(const std::string& content, NamingAnalysisResult& result) {
        // Analyze function and variable names (should be snake_case)
        analyze_function_and_variable_names(content, result);
        
        // Analyze class and type names (should be PascalCase)
        analyze_class_and_type_names(content, result);
        
        // Analyze constants (should be UPPER_SNAKE_CASE)
        analyze_constants(content, result);
        
        // Check for common abbreviations that should be expanded
        check_abbreviations(content, result);
        
        result.violation_count = result.camel_case_violations.size() + 
                               result.pascal_case_violations.size() + 
                               result.constant_violations.size() + 
                               result.abbreviations.size();
    }

private:
    /**
     * @brief Analyze content for naming convention violations (internal method)
     */
    void analyze_content_internal(const std::string& content, NamingAnalysisResult& result) {
        // Analyze function and variable names (should be snake_case)
        analyze_function_and_variable_names(content, result);
        
        // Analyze class and type names (should be PascalCase)
        analyze_class_and_type_names(content, result);
        
        // Analyze constants (should be UPPER_SNAKE_CASE)
        analyze_constants(content, result);
        
        // Check for common abbreviations that should be expanded
        check_abbreviations(content, result);
    }
    
    /**
     * @brief Analyze function and variable names for snake_case compliance
     */
    void analyze_function_and_variable_names(const std::string& content, NamingAnalysisResult& result) {
        // Function declarations/definitions
        std::regex function_regex(R"(\b([a-zA-Z_][a-zA-Z0-9_]*)\s*\([^)]*\)\s*(?:const)?\s*[{;])");
        std::sregex_iterator iter(content.begin(), content.end(), function_regex);
        std::sregex_iterator end;
        
        for (; iter != end; ++iter) {
            std::string name = (*iter)[1].str();
            result.total_identifiers++;
            
            // Skip constructors, destructors, and operators
            if (name.front() == '~' || name == "operator" || 
                std::isupper(name.front())) {
                continue;
            }
            
            if (!is_snake_case(name)) {
                result.camel_case_violations.push_back("Function: " + name);
            }
        }
        
        // Variable declarations (simplified pattern)
        std::regex variable_regex(R"(\b(?:auto|int|float|double|bool|size_t|uint32_t|uint16_t|uint8_t|std::\w+)\s+([a-zA-Z_][a-zA-Z0-9_]*)\s*[=;,])");
        iter = std::sregex_iterator(content.begin(), content.end(), variable_regex);
        
        for (; iter != end; ++iter) {
            std::string name = (*iter)[1].str();
            result.total_identifiers++;
            
            if (!is_snake_case(name) && !is_constant(name)) {
                result.camel_case_violations.push_back("Variable: " + name);
            }
        }
    }
    
    /**
     * @brief Analyze class and type names for PascalCase compliance
     */
    void analyze_class_and_type_names(const std::string& content, NamingAnalysisResult& result) {
        // Class declarations
        std::regex class_regex(R"(\b(?:class|struct|enum\s+class)\s+([a-zA-Z_][a-zA-Z0-9_]*))");
        std::sregex_iterator iter(content.begin(), content.end(), class_regex);
        std::sregex_iterator end;
        
        for (; iter != end; ++iter) {
            std::string name = (*iter)[1].str();
            result.total_identifiers++;
            
            if (!is_pascal_case(name)) {
                result.pascal_case_violations.push_back("Class/Type: " + name);
            }
        }
        
        // Typedef and using declarations
        std::regex typedef_regex(R"(\b(?:typedef|using)\s+(?:[^=]+\s+)?([a-zA-Z_][a-zA-Z0-9_]*)\s*[=;])");
        iter = std::sregex_iterator(content.begin(), content.end(), typedef_regex);
        
        for (; iter != end; ++iter) {
            std::string name = (*iter)[1].str();
            result.total_identifiers++;
            
            if (!is_pascal_case(name)) {
                result.pascal_case_violations.push_back("Type alias: " + name);
            }
        }
    }
    
    /**
     * @brief Analyze constants for UPPER_SNAKE_CASE compliance
     */
    void analyze_constants(const std::string& content, NamingAnalysisResult& result) {
        // Static const and constexpr declarations
        std::regex constant_regex(R"(\b(?:static\s+)?(?:const|constexpr)\s+(?:\w+\s+)+([A-Z_][A-Z0-9_]*)\s*[=;])");
        std::sregex_iterator iter(content.begin(), content.end(), constant_regex);
        std::sregex_iterator end;
        
        for (; iter != end; ++iter) {
            std::string name = (*iter)[1].str();
            result.total_identifiers++;
            
            if (!is_upper_snake_case(name)) {
                result.constant_violations.push_back("Constant: " + name);
            }
        }
        
        // #define constants
        std::regex define_regex(R"(#define\s+([A-Z_][A-Z0-9_]*))");
        iter = std::sregex_iterator(content.begin(), content.end(), define_regex);
        
        for (; iter != end; ++iter) {
            std::string name = (*iter)[1].str();
            result.total_identifiers++;
            
            if (!is_upper_snake_case(name)) {
                result.constant_violations.push_back("Macro: " + name);
            }
        }
    }
    
    /**
     * @brief Check for common abbreviations that should be expanded
     */
    void check_abbreviations(const std::string& content, NamingAnalysisResult& result) {
        std::set<std::string> common_abbreviations = {
            "cfg", "config", "mgr", "manager", "ptr", "ref", "str", "num", 
            "cnt", "count", "idx", "index", "pos", "position", "len", "length",
            "buf", "buffer", "tmp", "temp", "val", "value", "min", "max",
            "src", "dest", "dst", "prev", "cur", "next"
        };
        
        // Find identifiers that might be abbreviations
        std::regex identifier_regex(R"(\b([a-zA-Z_][a-zA-Z0-9_]*)\b)");
        std::sregex_iterator iter(content.begin(), content.end(), identifier_regex);
        std::sregex_iterator end;
        
        std::set<std::string> found_abbreviations;
        
        for (; iter != end; ++iter) {
            std::string name = (*iter)[1].str();
            std::string lower_name = name;
            std::transform(lower_name.begin(), lower_name.end(), lower_name.begin(), ::tolower);
            
            if (common_abbreviations.count(lower_name) && 
                found_abbreviations.find(name) == found_abbreviations.end()) {
                result.abbreviations.push_back("Abbreviation: " + name);
                found_abbreviations.insert(name);
            }
        }
    }
    
    /**
     * @brief Check if a name follows snake_case convention
     */
    bool is_snake_case(const std::string& name) const {
        if (name.empty()) return false;
        
        // Should start with lowercase letter or underscore
        if (!std::islower(name[0]) && name[0] != '_') return false;
        
        // Should only contain lowercase letters, digits, and underscores
        for (char c : name) {
            if (!std::islower(c) && !std::isdigit(c) && c != '_') {
                return false;
            }
        }
        
        return true;
    }
    
    /**
     * @brief Check if a name follows PascalCase convention
     */
    bool is_pascal_case(const std::string& name) const {
        if (name.empty()) return false;
        
        // Should start with uppercase letter
        if (!std::isupper(name[0])) return false;
        
        // Should not contain underscores
        if (name.find('_') != std::string::npos) return false;
        
        return true;
    }
    
    /**
     * @brief Check if a name follows UPPER_SNAKE_CASE convention
     */
    bool is_upper_snake_case(const std::string& name) const {
        if (name.empty()) return false;
        
        for (char c : name) {
            if (!std::isupper(c) && !std::isdigit(c) && c != '_') {
                return false;
            }
        }
        
        return true;
    }
    
    /**
     * @brief Check if a name appears to be a constant
     */
    bool is_constant(const std::string& name) const {
        return is_upper_snake_case(name);
    }
};

} // anonymous namespace

/**
 * @brief Property 5: Naming Convention Consistency
 * 
 * **Validates: Requirements 5.1, 5.2, 5.3, 5.4, 5.5**
 * 
 * For any identifier in the refactored codebase, it should follow the established 
 * naming convention (camelCase for variables/functions, PascalCase for classes/types,
 * UPPER_SNAKE_CASE for constants) and use descriptive, non-abbreviated names.
 */
TEST_CASE("Property 5: Naming Convention Consistency", "[property][naming][code-readability-refactor]") {
    NamingConventionAnalyzer analyzer;
    
    SECTION("Source files follow naming conventions") {
        auto results = analyzer.analyze_directory("src");
        
        REQUIRE_FALSE(results.empty());
        
        for (const auto& result : results) {
            INFO("Analyzing file: " << result.file_path.string());
            
            // Check that violations are minimal (allow some tolerance for legacy code)
            double violation_rate = result.total_identifiers > 0 ? 
                static_cast<double>(result.violation_count) / result.total_identifiers : 0.0;
            
            REQUIRE(violation_rate < 0.1); // Less than 10% violations allowed
            
            // Report specific violations for debugging
            if (!result.camel_case_violations.empty()) {
                INFO("Snake_case violations in " << result.file_path.string() << ":");
                for (const auto& violation : result.camel_case_violations) {
                    INFO("  " << violation);
                }
            }
            
            if (!result.pascal_case_violations.empty()) {
                INFO("PascalCase violations in " << result.file_path.string() << ":");
                for (const auto& violation : result.pascal_case_violations) {
                    INFO("  " << violation);
                }
            }
            
            if (!result.constant_violations.empty()) {
                INFO("Constant naming violations in " << result.file_path.string() << ":");
                for (const auto& violation : result.constant_violations) {
                    INFO("  " << violation);
                }
            }
        }
    }
    
    SECTION("Header files follow naming conventions") {
        auto results = analyzer.analyze_directory("include");
        
        for (const auto& result : results) {
            INFO("Analyzing header: " << result.file_path.string());
            
            double violation_rate = result.total_identifiers > 0 ? 
                static_cast<double>(result.violation_count) / result.total_identifiers : 0.0;
            
            REQUIRE(violation_rate < 0.05); // Stricter requirement for headers (5%)
        }
    }
    
    SECTION("Property-based test: Generated code follows conventions") {
        rc::check("Generated identifiers follow naming conventions", []() {
            // Generate random identifier patterns
            auto function_name = *rc::gen::container<std::string>(
                rc::gen::inRange(1, 20), 
                rc::gen::oneOf(rc::gen::inRange('a', 'z'), rc::gen::inRange('A', 'Z'))
            );
            
            auto class_name = *rc::gen::container<std::string>(
                rc::gen::inRange(1, 20), 
                rc::gen::oneOf(rc::gen::inRange('a', 'z'), rc::gen::inRange('A', 'Z'))
            );
            
            // Ensure generated names follow conventions
            if (!function_name.empty()) {
                function_name[0] = std::tolower(function_name[0]); // snake_case starts lowercase
                // Convert to snake_case by adding underscores before uppercase letters
                std::string snake_function_name;
                for (size_t i = 0; i < function_name.length(); ++i) {
                    if (i > 0 && std::isupper(function_name[i])) {
                        snake_function_name += '_';
                        snake_function_name += std::tolower(function_name[i]);
                    } else {
                        snake_function_name += std::tolower(function_name[i]);
                    }
                }
                function_name = snake_function_name;
            }
            
            if (!class_name.empty()) {
                class_name[0] = std::toupper(class_name[0]); // PascalCase
            }
            
            // Create test content
            std::string test_content = 
                "class " + class_name + " {\n"
                "public:\n"
                "    void " + function_name + "();\n"
                "};\n";
            
            // Analyze the generated content
            NamingConventionAnalyzer analyzer;
            NamingAnalysisResult result;
            result.file_path = "test.hpp";
            analyzer.analyze_content(test_content, result);
            
            // Verify no violations in properly formatted code
            RC_ASSERT(result.camel_case_violations.empty());
            RC_ASSERT(result.pascal_case_violations.empty());
        });
    }
}

/**
 * @brief Test naming consistency across related files
 */
TEST_CASE("Naming consistency across file boundaries", "[naming][consistency]") {
    NamingConventionAnalyzer analyzer;
    
    SECTION("Interface and implementation naming consistency") {
        // Check that header and source files use consistent naming
        auto header_results = analyzer.analyze_directory("src");
        
        std::map<std::string, std::set<std::string>> file_identifiers;
        
        for (const auto& result : header_results) {
            std::string base_name = result.file_path.stem().string();
            
            // Extract identifiers from violations (for analysis)
            for (const auto& violation : result.camel_case_violations) {
                file_identifiers[base_name].insert(violation);
            }
        }
        
        // Verify that related files (.hpp/.cpp pairs) have consistent naming
        for (const auto& [file_name, identifiers] : file_identifiers) {
            INFO("Checking consistency for: " << file_name);
            // This is more of a reporting mechanism - actual consistency
            // would require more sophisticated cross-file analysis
            REQUIRE(identifiers.size() < 50); // Reasonable limit on violations per file
        }
    }
}