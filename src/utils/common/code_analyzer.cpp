/**
 * @file code_analyzer.cpp
 * @brief Implementation of code analysis tools
 */

#include "code_analyzer.hpp"
#include <fstream>
#include <sstream>
#include <regex>
#include <algorithm>
#include <iostream>

namespace agar {

FileAnalysis CodeAnalyzer::analyze_file(const std::filesystem::path& file_path) {
    FileAnalysis analysis;
    analysis.file_path = file_path;
    
    // Early validation
    if (auto validation_error = validate_file_access(file_path)) {
        analysis.issues.push_back(*validation_error);
        return analysis;
    }
    
    // Read and analyze file content
    auto content = read_file_content(file_path);
    if (!content) {
        analysis.issues.push_back("Cannot open file for reading");
        return analysis;
    }
    
    // Calculate metrics
    calculate_file_metrics(*content, file_path, analysis.metrics);
    
    // Identify issues and suggestions
    identify_refactoring_issues(analysis.metrics, analysis);
    
    return analysis;
}

std::vector<FileAnalysis> CodeAnalyzer::analyze_directory(const std::filesystem::path& directory) {
    std::vector<FileAnalysis> results;
    
    if (!std::filesystem::exists(directory)) {
        return results;
    }
    
    for (const auto& entry : std::filesystem::recursive_directory_iterator(directory)) {
        if (entry.is_regular_file()) {
            auto ext = entry.path().extension();
            if (ext == ".cpp" || ext == ".hpp" || ext == ".h" || ext == ".cc") {
                results.push_back(analyze_file(entry.path()));
            }
        }
    }
    
    return results;
}

bool CodeAnalyzer::exceeds_size_limit(const std::filesystem::path& file_path, size_t max_lines) {
    return count_lines(file_path) > max_lines;
}

std::vector<std::string> CodeAnalyzer::find_complex_functions(
    const std::filesystem::path& file_path, size_t max_complexity) {
    
    std::vector<std::string> complex_functions;
    
    std::ifstream file(file_path);
    if (!file.is_open()) {
        return complex_functions;
    }
    
    std::string line;
    std::regex function_regex(R"(\s*(\w+)\s+(\w+)\s*\([^)]*\)\s*\{?)");
    
    while (std::getline(file, line)) {
        std::smatch match;
        if (std::regex_search(line, match, function_regex)) {
            // Simple heuristic: count control flow keywords
            size_t complexity = 1; // Base complexity
            std::string function_name = match[2].str();
            
            // This is a simplified complexity calculation
            // In practice, you'd want a proper AST parser
            if (line.find("if") != std::string::npos) complexity++;
            if (line.find("while") != std::string::npos) complexity++;
            if (line.find("for") != std::string::npos) complexity++;
            if (line.find("switch") != std::string::npos) complexity++;
            
            if (complexity > max_complexity) {
                complex_functions.push_back(function_name + " (complexity: " + 
                                          std::to_string(complexity) + ")");
            }
        }
    }
    
    return complex_functions;
}

std::vector<std::string> CodeAnalyzer::check_naming_conventions(const std::filesystem::path& file_path) {
    std::vector<std::string> violations;
    
    std::ifstream file(file_path);
    if (!file.is_open()) {
        return violations;
    }
    
    std::string content((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
    
    // Check for camelCase in variable/function names (should be snake_case)
    std::regex camel_case_regex(R"(\b[a-z]+[A-Z][a-zA-Z]*\b)");
    std::sregex_iterator iter(content.begin(), content.end(), camel_case_regex);
    std::sregex_iterator end;
    
    for (; iter != end; ++iter) {
        violations.push_back("camelCase found: " + iter->str() + " (should be snake_case)");
    }
    
    return violations;
}

std::map<std::string, std::vector<std::string>> CodeAnalyzer::analyze_dependencies(
    const std::filesystem::path& directory) {
    
    std::map<std::string, std::vector<std::string>> dependencies;
    
    for (const auto& entry : std::filesystem::recursive_directory_iterator(directory)) {
        if (entry.is_regular_file()) {
            auto ext = entry.path().extension();
            if (ext == ".cpp" || ext == ".hpp" || ext == ".h") {
                std::ifstream file(entry.path());
                std::string line;
                std::vector<std::string> file_deps;
                
                while (std::getline(file, line)) {
                    if (line.find("#include") != std::string::npos) {
                        // Extract include path
                        std::regex include_regex(R"(#include\s*[<"]([^>"]+)[>"])");
                        std::smatch match;
                        if (std::regex_search(line, match, include_regex)) {
                            file_deps.push_back(match[1].str());
                        }
                    }
                }
                
                dependencies[entry.path().string()] = file_deps;
            }
        }
    }
    
    return dependencies;
}

size_t CodeAnalyzer::count_lines(const std::filesystem::path& file_path) {
    std::ifstream file(file_path);
    if (!file.is_open()) {
        return 0;
    }
    
    size_t line_count = 0;
    std::string line;
    while (std::getline(file, line)) {
        line_count++;
    }
    
    return line_count;
}

size_t CodeAnalyzer::calculate_complexity(const std::string& content) {
    size_t complexity = 1; // Base complexity
    
    // Count control flow keywords (simplified approach)
    std::vector<std::string> keywords = {"if", "else", "while", "for", "switch", "case", "catch"};
    
    for (const auto& keyword : keywords) {
        size_t pos = 0;
        while ((pos = content.find(keyword, pos)) != std::string::npos) {
            // Simple check to avoid counting keywords in comments/strings
            if (pos == 0 || !std::isalnum(content[pos - 1])) {
                if (pos + keyword.length() >= content.length() || 
                    !std::isalnum(content[pos + keyword.length()])) {
                    complexity++;
                }
            }
            pos += keyword.length();
        }
    }
    
    return complexity;
}

size_t CodeAnalyzer::find_max_nesting(const std::string& content) {
    size_t max_depth = 0;
    size_t current_depth = 0;
    
    for (char c : content) {
        if (c == '{') {
            current_depth++;
            max_depth = std::max(max_depth, current_depth);
        } else if (c == '}') {
            if (current_depth > 0) {
                current_depth--;
            }
        }
    }
    
    return max_depth;
}

void CodeAnalyzer::check_naming_patterns(const std::string& content, CodeMetrics& metrics) {
    // Count camelCase violations (should be snake_case for variables/functions)
    std::regex camel_case_regex(R"(\b[a-z]+[A-Z][a-zA-Z]*\b)");
    auto camel_begin = std::sregex_iterator(content.begin(), content.end(), camel_case_regex);
    auto camel_end = std::sregex_iterator();
    metrics.snake_case_violations = std::distance(camel_begin, camel_end);
    
    // Count PascalCase violations in variable contexts
    std::regex pascal_case_regex(R"(\b[A-Z][a-zA-Z]*\s+[a-z])");
    auto pascal_begin = std::sregex_iterator(content.begin(), content.end(), pascal_case_regex);
    auto pascal_end = std::sregex_iterator();
    metrics.pascal_case_violations = std::distance(pascal_begin, pascal_end);
    
    // Count common abbreviations
    std::vector<std::string> abbreviations = {"ptr", "str", "num", "cnt", "idx", "tmp"};
    for (const auto& abbrev : abbreviations) {
        size_t pos = 0;
        while ((pos = content.find(abbrev, pos)) != std::string::npos) {
            metrics.abbreviation_count++;
            pos += abbrev.length();
        }
    }
}

std::optional<std::string> CodeAnalyzer::validate_file_access(const std::filesystem::path& file_path) {
    if (!std::filesystem::exists(file_path)) {
        return "File does not exist";
    }
    return std::nullopt;
}

std::optional<std::string> CodeAnalyzer::read_file_content(const std::filesystem::path& file_path) {
    std::ifstream file(file_path);
    if (!file.is_open()) {
        return std::nullopt;
    }
    
    std::string content((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
    file.close();
    return content;
}

void CodeAnalyzer::calculate_file_metrics(const std::string& content, 
                                         const std::filesystem::path& file_path,
                                         CodeMetrics& metrics) {
    metrics.line_count = count_lines(file_path);
    metrics.cyclomatic_complexity = calculate_complexity(content);
    metrics.nesting_depth = find_max_nesting(content);
    check_naming_patterns(content, metrics);
}

void CodeAnalyzer::identify_refactoring_issues(const CodeMetrics& metrics, FileAnalysis& analysis) {
    check_file_size_issues(metrics, analysis);
    check_complexity_issues(metrics, analysis);
    check_nesting_issues(metrics, analysis);
    check_naming_issues(metrics, analysis);
}

void CodeAnalyzer::check_file_size_issues(const CodeMetrics& metrics, FileAnalysis& analysis) {
    if (metrics.line_count > 500) {
        analysis.issues.push_back("File exceeds 500 lines (" + 
                                 std::to_string(metrics.line_count) + ")");
        analysis.suggestions.push_back("Split into smaller modules (200-400 lines each)");
        analysis.needs_refactoring = true;
    }
}

void CodeAnalyzer::check_complexity_issues(const CodeMetrics& metrics, FileAnalysis& analysis) {
    if (metrics.cyclomatic_complexity > 10) {
        analysis.issues.push_back("High cyclomatic complexity (" + 
                                 std::to_string(metrics.cyclomatic_complexity) + ")");
        analysis.suggestions.push_back("Extract functions to reduce complexity");
        analysis.needs_refactoring = true;
    }
}

void CodeAnalyzer::check_nesting_issues(const CodeMetrics& metrics, FileAnalysis& analysis) {
    if (metrics.nesting_depth > 3) {
        analysis.issues.push_back("Deep nesting detected (" + 
                                 std::to_string(metrics.nesting_depth) + " levels)");
        analysis.suggestions.push_back("Extract nested logic into separate functions");
        analysis.needs_refactoring = true;
    }
}

void CodeAnalyzer::check_naming_issues(const CodeMetrics& metrics, FileAnalysis& analysis) {
    if (metrics.snake_case_violations > 0) {
        analysis.issues.push_back("Naming convention violations: " + 
                                 std::to_string(metrics.snake_case_violations) + 
                                 " snake_case issues");
        analysis.suggestions.push_back("Standardize to snake_case for variables/functions");
    }
}

} // namespace agar