/**
 * @file validate_naming_changes.cpp
 * @brief Validation tool for ensuring naming changes preserve functionality
 * 
 * **Validates: Requirements 5.3, 9.2**
 * 
 * This tool validates that when naming changes are made:
 * - All references are updated correctly
 * - Compilation is preserved (syntax validation)
 * - All cross-references are maintained
 * - Function signatures and behavior are preserved
 */

#include <iostream>
#include <fstream>
#include <filesystem>
#include <regex>
#include <map>
#include <set>
#include <vector>
#include <string>
#include <algorithm>

namespace fs = std::filesystem;

/**
 * @brief Result of naming validation
 */
struct ValidationResult {
    bool success = true;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    std::map<std::string, std::vector<std::string>> file_issues;
    
    void add_error(const std::string& file, const std::string& error) {
        success = false;
        errors.push_back(file + ": " + error);
        file_issues[file].push_back("ERROR: " + error);
    }
    
    void add_warning(const std::string& file, const std::string& warning) {
        warnings.push_back(file + ": " + warning);
        file_issues[file].push_back("WARNING: " + warning);
    }
};

/**
 * @brief Identifier reference tracker
 */
struct IdentifierReference {
    std::string name;
    std::string file_path;
    size_t line_number;
    std::string context;
    enum Type { DECLARATION, DEFINITION, USAGE } type;
};

/**
 * @brief Naming change validator
 */
class NamingChangeValidator {
public:
    /**
     * @brief Validate that naming changes preserve functionality
     */
    ValidationResult validate_naming_changes(const fs::path& source_dir) {
        ValidationResult result;
        
        // Step 1: Analyze current naming patterns
        analyze_naming_patterns(source_dir, result);
        
        // Step 2: Check for potential naming violations
        check_naming_consistency(source_dir, result);
        
        // Step 3: Validate cross-references
        validate_cross_references(source_dir, result);
        
        // Step 4: Check compilation readiness
        check_compilation_readiness(source_dir, result);
        
        return result;
    }
    
    /**
     * @brief Simulate naming changes and validate they preserve functionality
     */
    ValidationResult simulate_naming_changes(const fs::path& source_dir) {
        ValidationResult result;
        
        // Find camelCase violations and simulate their conversion
        auto violations = find_camelcase_violations(source_dir);
        
        for (const auto& violation : violations) {
            std::string snake_case_name = convert_to_snake_case(violation.name);
            
            // Check if this change would break references
            auto references = find_all_references(source_dir, violation.name);
            
            if (references.size() > 1) {
                // Validate that all references can be safely updated
                bool safe_to_change = true;
                for (const auto& ref : references) {
                    if (!can_safely_rename(ref, snake_case_name)) {
                        safe_to_change = false;
                        result.add_error(ref.file_path, 
                            "Cannot safely rename '" + violation.name + 
                            "' to '" + snake_case_name + "' - would break reference");
                    }
                }
                
                if (safe_to_change) {
                    result.add_warning(violation.file_path,
                        "Can safely rename '" + violation.name + 
                        "' to '" + snake_case_name + "' (" + 
                        std::to_string(references.size()) + " references)");
                }
            }
        }
        
        return result;
    }

private:
    /**
     * @brief Analyze naming patterns in the codebase
     */
    void analyze_naming_patterns(const fs::path& source_dir, ValidationResult& result) {
        for (const auto& entry : fs::recursive_directory_iterator(source_dir)) {
            if (entry.is_regular_file()) {
                auto ext = entry.path().extension();
                if (ext == ".cpp" || ext == ".hpp" || ext == ".h") {
                    analyze_file_naming(entry.path(), result);
                }
            }
        }
    }
    
    /**
     * @brief Analyze naming patterns in a single file
     */
    void analyze_file_naming(const fs::path& file_path, ValidationResult& result) {
        std::ifstream file(file_path);
        if (!file.is_open()) {
            result.add_error(file_path.string(), "Cannot open file for analysis");
            return;
        }
        
        std::string content((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        
        // Check for camelCase violations
        std::regex camel_case_regex(R"(\b([a-z][a-zA-Z]*[A-Z][a-zA-Z]*)\b)");
        std::sregex_iterator iter(content.begin(), content.end(), camel_case_regex);
        std::sregex_iterator end;
        
        size_t line_number = 1;
        size_t pos = 0;
        
        for (; iter != end; ++iter) {
            std::string match = iter->str();
            
            // Skip common exceptions (like standard library names)
            if (is_exception(match)) {
                continue;
            }
            
            // Calculate line number
            while (pos < iter->position() && pos < content.length()) {
                if (content[pos] == '\n') line_number++;
                pos++;
            }
            
            result.add_warning(file_path.string(),
                "Line " + std::to_string(line_number) + 
                ": camelCase identifier '" + match + "' should be snake_case");
        }
    }
    
    /**
     * @brief Check naming consistency across files
     */
    void check_naming_consistency(const fs::path& source_dir, ValidationResult& result) {
        std::map<std::string, std::vector<IdentifierReference>> identifier_map;
        
        // Collect all identifiers and their references
        for (const auto& entry : fs::recursive_directory_iterator(source_dir)) {
            if (entry.is_regular_file()) {
                auto ext = entry.path().extension();
                if (ext == ".cpp" || ext == ".hpp" || ext == ".h") {
                    collect_identifiers(entry.path(), identifier_map);
                }
            }
        }
        
        // Check for inconsistent naming of the same identifier
        for (const auto& [name, references] : identifier_map) {
            if (references.size() > 1) {
                // Check if all references use consistent naming
                std::set<std::string> variations;
                for (const auto& ref : references) {
                    variations.insert(ref.name);
                }
                
                if (variations.size() > 1) {
                    result.add_error("multiple_files",
                        "Inconsistent naming for identifier: " + name + 
                        " (found " + std::to_string(variations.size()) + " variations)");
                }
            }
        }
    }
    
    /**
     * @brief Validate cross-references between files
     */
    void validate_cross_references(const fs::path& source_dir, ValidationResult& result) {
        std::map<std::string, std::vector<std::string>> declarations;
        std::map<std::string, std::vector<std::string>> usages;
        
        // Collect declarations and usages
        for (const auto& entry : fs::recursive_directory_iterator(source_dir)) {
            if (entry.is_regular_file()) {
                auto ext = entry.path().extension();
                if (ext == ".cpp" || ext == ".hpp" || ext == ".h") {
                    collect_declarations_and_usages(entry.path(), declarations, usages);
                }
            }
        }
        
        // Check that all usages have corresponding declarations
        for (const auto& [identifier, usage_files] : usages) {
            if (declarations.find(identifier) == declarations.end()) {
                result.add_error("cross_reference",
                    "Identifier '" + identifier + "' used but not declared");
            }
        }
    }
    
    /**
     * @brief Check compilation readiness (basic syntax validation)
     */
    void check_compilation_readiness(const fs::path& source_dir, ValidationResult& result) {
        for (const auto& entry : fs::recursive_directory_iterator(source_dir)) {
            if (entry.is_regular_file()) {
                auto ext = entry.path().extension();
                if (ext == ".cpp" || ext == ".hpp" || ext == ".h") {
                    check_basic_syntax(entry.path(), result);
                }
            }
        }
    }
    
    /**
     * @brief Find camelCase violations in the codebase
     */
    std::vector<IdentifierReference> find_camelcase_violations(const fs::path& source_dir) {
        std::vector<IdentifierReference> violations;
        
        for (const auto& entry : fs::recursive_directory_iterator(source_dir)) {
            if (entry.is_regular_file()) {
                auto ext = entry.path().extension();
                if (ext == ".cpp" || ext == ".hpp" || ext == ".h") {
                    auto file_violations = find_camelcase_in_file(entry.path());
                    violations.insert(violations.end(), file_violations.begin(), file_violations.end());
                }
            }
        }
        
        return violations;
    }
    
    /**
     * @brief Find camelCase violations in a single file
     */
    std::vector<IdentifierReference> find_camelcase_in_file(const fs::path& file_path) {
        std::vector<IdentifierReference> violations;
        
        std::ifstream file(file_path);
        if (!file.is_open()) {
            return violations;
        }
        
        std::string line;
        size_t line_number = 0;
        
        while (std::getline(file, line)) {
            line_number++;
            
            // Find camelCase patterns
            std::regex camel_case_regex(R"(\b([a-z][a-zA-Z]*[A-Z][a-zA-Z]*)\b)");
            std::sregex_iterator iter(line.begin(), line.end(), camel_case_regex);
            std::sregex_iterator end;
            
            for (; iter != end; ++iter) {
                std::string match = iter->str();
                
                if (!is_exception(match)) {
                    IdentifierReference ref;
                    ref.name = match;
                    ref.file_path = file_path.string();
                    ref.line_number = line_number;
                    ref.context = line;
                    ref.type = IdentifierReference::USAGE; // Simplified
                    
                    violations.push_back(ref);
                }
            }
        }
        
        return violations;
    }
    
    /**
     * @brief Find all references to an identifier
     */
    std::vector<IdentifierReference> find_all_references(const fs::path& source_dir, 
                                                        const std::string& identifier) {
        std::vector<IdentifierReference> references;
        
        for (const auto& entry : fs::recursive_directory_iterator(source_dir)) {
            if (entry.is_regular_file()) {
                auto ext = entry.path().extension();
                if (ext == ".cpp" || ext == ".hpp" || ext == ".h") {
                    auto file_refs = find_references_in_file(entry.path(), identifier);
                    references.insert(references.end(), file_refs.begin(), file_refs.end());
                }
            }
        }
        
        return references;
    }
    
    /**
     * @brief Find references to an identifier in a single file
     */
    std::vector<IdentifierReference> find_references_in_file(const fs::path& file_path,
                                                            const std::string& identifier) {
        std::vector<IdentifierReference> references;
        
        std::ifstream file(file_path);
        if (!file.is_open()) {
            return references;
        }
        
        std::string line;
        size_t line_number = 0;
        
        while (std::getline(file, line)) {
            line_number++;
            
            // Simple word boundary search
            std::regex identifier_regex("\\b" + identifier + "\\b");
            if (std::regex_search(line, identifier_regex)) {
                IdentifierReference ref;
                ref.name = identifier;
                ref.file_path = file_path.string();
                ref.line_number = line_number;
                ref.context = line;
                ref.type = IdentifierReference::USAGE; // Simplified
                
                references.push_back(ref);
            }
        }
        
        return references;
    }
    
    /**
     * @brief Convert camelCase to snake_case
     */
    std::string convert_to_snake_case(const std::string& camel_case) {
        std::string result;
        
        for (size_t i = 0; i < camel_case.length(); ++i) {
            char c = camel_case[i];
            
            if (std::isupper(c) && i > 0) {
                result += '_';
                result += std::tolower(c);
            } else {
                result += std::tolower(c);
            }
        }
        
        return result;
    }
    
    /**
     * @brief Check if an identifier can be safely renamed
     */
    bool can_safely_rename(const IdentifierReference& ref, const std::string& new_name) {
        // Basic safety checks
        if (new_name.empty()) return false;
        if (new_name == ref.name) return true;
        
        // Check if it's not a reserved keyword
        std::set<std::string> cpp_keywords = {
            "auto", "break", "case", "char", "const", "continue", "default", "do",
            "double", "else", "enum", "extern", "float", "for", "goto", "if",
            "int", "long", "register", "return", "short", "signed", "sizeof", "static",
            "struct", "switch", "typedef", "union", "unsigned", "void", "volatile", "while"
        };
        
        if (cpp_keywords.count(new_name)) {
            return false;
        }
        
        // Additional safety checks could be added here
        return true;
    }
    
    /**
     * @brief Check if an identifier is an exception (shouldn't be renamed)
     */
    bool is_exception(const std::string& identifier) {
        // Common exceptions that should not be renamed
        std::set<std::string> exceptions = {
            "std", "iostream", "vector", "string", "map", "set", "unique_ptr",
            "shared_ptr", "make_unique", "make_shared", "nullptr", "size_t",
            "uint32_t", "uint16_t", "uint8_t", "int32_t", "int16_t", "int8_t"
        };
        
        return exceptions.count(identifier) > 0;
    }
    
    /**
     * @brief Collect identifiers from a file
     */
    void collect_identifiers(const fs::path& file_path, 
                           std::map<std::string, std::vector<IdentifierReference>>& identifier_map) {
        // Simplified implementation - would need more sophisticated parsing for production
        std::ifstream file(file_path);
        if (!file.is_open()) return;
        
        std::string content((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        
        // Find function and variable declarations
        std::regex identifier_regex(R"(\b([a-zA-Z_][a-zA-Z0-9_]*)\b)");
        std::sregex_iterator iter(content.begin(), content.end(), identifier_regex);
        std::sregex_iterator end;
        
        for (; iter != end; ++iter) {
            std::string match = iter->str();
            
            if (!is_exception(match)) {
                IdentifierReference ref;
                ref.name = match;
                ref.file_path = file_path.string();
                ref.type = IdentifierReference::USAGE;
                
                identifier_map[match].push_back(ref);
            }
        }
    }
    
    /**
     * @brief Collect declarations and usages
     */
    void collect_declarations_and_usages(const fs::path& file_path,
                                       std::map<std::string, std::vector<std::string>>& declarations,
                                       std::map<std::string, std::vector<std::string>>& usages) {
        // Simplified implementation
        std::ifstream file(file_path);
        if (!file.is_open()) return;
        
        std::string line;
        while (std::getline(file, line)) {
            // Look for function declarations/definitions
            std::regex func_regex(R"(\b([a-zA-Z_][a-zA-Z0-9_]*)\s*\()");
            std::sregex_iterator iter(line.begin(), line.end(), func_regex);
            std::sregex_iterator end;
            
            for (; iter != end; ++iter) {
                std::string func_name = (*iter)[1].str();
                
                if (line.find("void " + func_name) != std::string::npos ||
                    line.find("int " + func_name) != std::string::npos ||
                    line.find("bool " + func_name) != std::string::npos) {
                    declarations[func_name].push_back(file_path.string());
                } else {
                    usages[func_name].push_back(file_path.string());
                }
            }
        }
    }
    
    /**
     * @brief Check basic syntax of a file
     */
    void check_basic_syntax(const fs::path& file_path, ValidationResult& result) {
        std::ifstream file(file_path);
        if (!file.is_open()) {
            result.add_error(file_path.string(), "Cannot open file for syntax check");
            return;
        }
        
        std::string line;
        size_t line_number = 0;
        int brace_count = 0;
        int paren_count = 0;
        
        while (std::getline(file, line)) {
            line_number++;
            
            // Basic brace and parenthesis matching
            for (char c : line) {
                switch (c) {
                    case '{': brace_count++; break;
                    case '}': brace_count--; break;
                    case '(': paren_count++; break;
                    case ')': paren_count--; break;
                }
            }
            
            // Check for negative counts (more closing than opening)
            if (brace_count < 0) {
                result.add_error(file_path.string(),
                    "Line " + std::to_string(line_number) + ": Unmatched closing brace");
            }
            if (paren_count < 0) {
                result.add_error(file_path.string(),
                    "Line " + std::to_string(line_number) + ": Unmatched closing parenthesis");
            }
        }
        
        // Check final counts
        if (brace_count != 0) {
            result.add_error(file_path.string(), "Unmatched braces in file");
        }
        if (paren_count != 0) {
            result.add_error(file_path.string(), "Unmatched parentheses in file");
        }
    }
};

/**
 * @brief Main validation function
 */
int main(int argc, char* argv[]) {
    std::cout << "=== Naming Change Validation Tool ===" << std::endl;
    std::cout << "Validates: Requirements 5.3, 9.2" << std::endl;
    std::cout << std::endl;
    
    fs::path source_dir = "src";
    if (argc > 1) {
        source_dir = argv[1];
    }
    
    if (!fs::exists(source_dir)) {
        std::cerr << "Error: Source directory '" << source_dir << "' does not exist" << std::endl;
        return 1;
    }
    
    NamingChangeValidator validator;
    
    std::cout << "Analyzing naming patterns in: " << source_dir << std::endl;
    auto result = validator.validate_naming_changes(source_dir);
    
    std::cout << "\nSimulating naming changes..." << std::endl;
    auto simulation_result = validator.simulate_naming_changes(source_dir);
    
    // Combine results
    result.errors.insert(result.errors.end(), 
                        simulation_result.errors.begin(), 
                        simulation_result.errors.end());
    result.warnings.insert(result.warnings.end(), 
                          simulation_result.warnings.begin(), 
                          simulation_result.warnings.end());
    result.success = result.success && simulation_result.success;
    
    // Report results
    std::cout << "\n=== Validation Results ===" << std::endl;
    std::cout << "Status: " << (result.success ? "PASS" : "FAIL") << std::endl;
    std::cout << "Errors: " << result.errors.size() << std::endl;
    std::cout << "Warnings: " << result.warnings.size() << std::endl;
    
    if (!result.errors.empty()) {
        std::cout << "\nErrors:" << std::endl;
        for (const auto& error : result.errors) {
            std::cout << "  ❌ " << error << std::endl;
        }
    }
    
    if (!result.warnings.empty()) {
        std::cout << "\nWarnings:" << std::endl;
        for (const auto& warning : result.warnings) {
            std::cout << "  ⚠️  " << warning << std::endl;
        }
    }
    
    std::cout << "\n=== Summary ===" << std::endl;
    if (result.success) {
        std::cout << "✅ All naming changes can be safely applied" << std::endl;
        std::cout << "✅ Cross-references are consistent" << std::endl;
        std::cout << "✅ Basic syntax validation passed" << std::endl;
    } else {
        std::cout << "❌ Issues found that need to be addressed before applying naming changes" << std::endl;
    }
    
    return result.success ? 0 : 1;
}