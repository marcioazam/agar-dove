/**
 * @file code_analyzer.hpp
 * @brief Code analysis tools for measuring complexity, coupling, and naming consistency
 */

#pragma once

#include <string>
#include <vector>
#include <map>
#include <filesystem>
#include <optional>

namespace agar {

/**
 * @brief Metrics for code quality analysis
 */
struct CodeMetrics {
    size_t line_count = 0;
    size_t function_count = 0;
    size_t class_count = 0;
    size_t cyclomatic_complexity = 0;
    size_t nesting_depth = 0;
    size_t parameter_count = 0;
    
    // Naming consistency metrics
    size_t snake_case_violations = 0;
    size_t pascal_case_violations = 0;
    size_t abbreviation_count = 0;
    
    // Coupling metrics
    size_t include_count = 0;
    size_t dependency_count = 0;
    std::vector<std::string> circular_dependencies;
};

/**
 * @brief File analysis result
 */
struct FileAnalysis {
    std::filesystem::path file_path;
    CodeMetrics metrics;
    std::vector<std::string> issues;
    std::vector<std::string> suggestions;
    bool needs_refactoring = false;
};

/**
 * @brief Code analyzer for quality metrics
 */
class CodeAnalyzer {
public:
    /**
     * @brief Analyze a single file
     */
    FileAnalysis analyze_file(const std::filesystem::path& file_path);
    
    /**
     * @brief Analyze all files in a directory
     */
    std::vector<FileAnalysis> analyze_directory(const std::filesystem::path& directory);
    
    /**
     * @brief Check if file exceeds size limits
     */
    bool exceeds_size_limit(const std::filesystem::path& file_path, 
                           size_t max_lines = 500);
    
    /**
     * @brief Identify functions that exceed complexity limits
     */
    std::vector<std::string> find_complex_functions(const std::filesystem::path& file_path,
                                                    size_t max_complexity = 10);
    
    /**
     * @brief Check naming convention consistency
     */
    std::vector<std::string> check_naming_conventions(const std::filesystem::path& file_path);
    
    /**
     * @brief Analyze coupling between modules
     */
    std::map<std::string, std::vector<std::string>> analyze_dependencies(
        const std::filesystem::path& directory);
    
private:
    /**
     * @brief Count lines in file
     */
    size_t count_lines(const std::filesystem::path& file_path);
    
    /**
     * @brief Calculate cyclomatic complexity
     */
    size_t calculate_complexity(const std::string& content);
    
    /**
     * @brief Find maximum nesting depth
     */
    size_t find_max_nesting(const std::string& content);
    
    /**
     * @brief Check for naming violations
     */
    void check_naming_patterns(const std::string& content, CodeMetrics& metrics);
    
    /**
     * @brief Validate file access before analysis
     */
    std::optional<std::string> validate_file_access(const std::filesystem::path& file_path);
    
    /**
     * @brief Read file content safely
     */
    std::optional<std::string> read_file_content(const std::filesystem::path& file_path);
    
    /**
     * @brief Calculate all file metrics
     */
    void calculate_file_metrics(const std::string& content, 
                               const std::filesystem::path& file_path,
                               CodeMetrics& metrics);
    
    /**
     * @brief Identify all refactoring issues
     */
    void identify_refactoring_issues(const CodeMetrics& metrics, FileAnalysis& analysis);
    
    /**
     * @brief Check for file size issues
     */
    void check_file_size_issues(const CodeMetrics& metrics, FileAnalysis& analysis);
    
    /**
     * @brief Check for complexity issues
     */
    void check_complexity_issues(const CodeMetrics& metrics, FileAnalysis& analysis);
    
    /**
     * @brief Check for nesting issues
     */
    void check_nesting_issues(const CodeMetrics& metrics, FileAnalysis& analysis);
    
    /**
     * @brief Check for naming issues
     */
    void check_naming_issues(const CodeMetrics& metrics, FileAnalysis& analysis);
};

} // namespace agar