/**
 * @file property_test_file_size_modularization.cpp
 * @brief Property-based test for file size modularization
 * 
 * **Property 1: File Size Modularization**
 * **Validates: Requirements 1.1, 1.2, 1.3, 1.4, 1.5, 1.6**
 * 
 * This property test validates that the refactoring has successfully broken down
 * large monolithic files into smaller, more manageable modules. It ensures that
 * no source file exceeds the target size limits, promoting maintainability and
 * readability.
 */

#include <catch2/catch_test_macros.hpp>
#include <rapidcheck.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <string>
#include <map>
#include <algorithm>

namespace fs = std::filesystem;

/**
 * @brief File size analysis result
 */
struct FileSizeAnalysis {
    fs::path file_path;
    size_t line_count = 0;
    size_t byte_count = 0;
    bool exceeds_line_limit = false;
    bool exceeds_byte_limit = false;
    std::string file_type;
};

/**
 * @brief File size analyzer for modularization validation
 */
class FileSizeAnalyzer {
public:
    /**
     * @brief Analyze file size metrics
     */
    FileSizeAnalysis analyze_file(const fs::path& file_path) {
        FileSizeAnalysis analysis;
        analysis.file_path = file_path;
        analysis.file_type = determine_file_type(file_path);
        
        if (!fs::exists(file_path) || !fs::is_regular_file(file_path)) {
            return analysis;
        }
        
        std::ifstream file(file_path);
        if (!file.is_open()) {
            return analysis;
        }
        
        std::string line;
        while (std::getline(file, line)) {
            analysis.line_count++;
            analysis.byte_count += line.length() + 1; // +1 for newline
        }
        
        // Apply size limits based on file type
        auto limits = get_size_limits(analysis.file_type);
        analysis.exceeds_line_limit = analysis.line_count > limits.max_lines;
        analysis.exceeds_byte_limit = analysis.byte_count > limits.max_bytes;
        
        return analysis;
    }
    
    /**
     * @brief Analyze all source files in a directory
     */
    std::vector<FileSizeAnalysis> analyze_directory(const fs::path& directory) {
        std::vector<FileSizeAnalysis> results;
        
        if (!fs::exists(directory)) {
            return results;
        }
        
        for (const auto& entry : fs::recursive_directory_iterator(directory)) {
            if (entry.is_regular_file()) {
                auto ext = entry.path().extension();
                if (is_source_file(ext)) {
                    results.push_back(analyze_file(entry.path()));
                }
            }
        }
        
        return results;
    }
    
    /**
     * @brief Get modularization statistics
     */
    struct ModularizationStats {
        size_t total_files = 0;
        size_t files_exceeding_limits = 0;
        size_t total_lines = 0;
        size_t average_lines_per_file = 0;
        size_t max_lines_in_file = 0;
        std::string largest_file;
        double compliance_rate = 0.0;
    };
    
    ModularizationStats get_modularization_stats(const std::vector<FileSizeAnalysis>& analyses) {
        ModularizationStats stats;
        
        if (analyses.empty()) {
            return stats;
        }
        
        stats.total_files = analyses.size();
        
        for (const auto& analysis : analyses) {
            stats.total_lines += analysis.line_count;
            
            if (analysis.exceeds_line_limit || analysis.exceeds_byte_limit) {
                stats.files_exceeding_limits++;
            }
            
            if (analysis.line_count > stats.max_lines_in_file) {
                stats.max_lines_in_file = analysis.line_count;
                stats.largest_file = analysis.file_path.filename().string();
            }
        }
        
        stats.average_lines_per_file = stats.total_lines / stats.total_files;
        stats.compliance_rate = static_cast<double>(stats.total_files - stats.files_exceeding_limits) / 
                               stats.total_files;
        
        return stats;
    }

private:
    struct SizeLimits {
        size_t max_lines;
        size_t max_bytes;
    };
    
    /**
     * @brief Determine file type for appropriate size limits
     */
    std::string determine_file_type(const fs::path& file_path) {
        auto ext = file_path.extension();
        
        if (ext == ".hpp" || ext == ".h") {
            return "header";
        } else if (ext == ".cpp" || ext == ".cc") {
            return "source";
        } else if (ext == ".py") {
            return "python";
        }
        
        return "unknown";
    }
    
    /**
     * @brief Get size limits based on file type
     */
    SizeLimits get_size_limits(const std::string& file_type) {
        // Requirements 1.1-1.6: Target file sizes after modularization
        if (file_type == "header") {
            return {300, 15000};  // Headers should be smaller
        } else if (file_type == "source") {
            return {500, 25000};  // Source files can be slightly larger
        } else if (file_type == "python") {
            return {400, 20000};  // Python files
        }
        
        return {500, 25000};  // Default limits
    }
    
    /**
     * @brief Check if file extension indicates a source file
     */
    bool is_source_file(const fs::path& extension) {
        static const std::vector<std::string> source_extensions = {
            ".cpp", ".hpp", ".h", ".cc", ".py"
        };
        
        return std::find(source_extensions.begin(), source_extensions.end(), 
                        extension.string()) != source_extensions.end();
    }
};

TEST_CASE("Property 1: File Size Modularization", "[property][file-size][code-readability-refactor]") {
    FileSizeAnalyzer analyzer;
    
    SECTION("Source files comply with size limits") {
        INFO("Validating that all source files are properly modularized");
        
        // Analyze all source directories
        std::vector<std::string> source_dirs = {"src", "include", "tests"};
        std::vector<FileSizeAnalysis> all_analyses;
        
        for (const auto& dir : source_dirs) {
            if (fs::exists(dir)) {
                auto dir_analyses = analyzer.analyze_directory(dir);
                all_analyses.insert(all_analyses.end(), dir_analyses.begin(), dir_analyses.end());
            }
        }
        
        REQUIRE_FALSE(all_analyses.empty());
        
        // Get overall statistics
        auto stats = analyzer.get_modularization_stats(all_analyses);
        
        INFO("Total files analyzed: " << stats.total_files);
        INFO("Files exceeding limits: " << stats.files_exceeding_limits);
        INFO("Average lines per file: " << stats.average_lines_per_file);
        INFO("Largest file: " << stats.largest_file << " (" << stats.max_lines_in_file << " lines)");
        INFO("Compliance rate: " << (stats.compliance_rate * 100) << "%");
        
        // Validate modularization success
        REQUIRE(stats.compliance_rate >= 0.95); // 95% compliance rate
        REQUIRE(stats.average_lines_per_file <= 300); // Average should be well below limit
        REQUIRE(stats.max_lines_in_file <= 600); // Even largest file should be reasonable
        
        // Report any files that exceed limits
        for (const auto& analysis : all_analyses) {
            if (analysis.exceeds_line_limit || analysis.exceeds_byte_limit) {
                INFO("File exceeds limits: " << analysis.file_path.string() 
                     << " (" << analysis.line_count << " lines, " 
                     << analysis.byte_count << " bytes)");
            }
        }
        
        // Ensure no critical files exceed limits
        size_t critical_violations = 0;
        for (const auto& analysis : all_analyses) {
            if (analysis.exceeds_line_limit && analysis.line_count > 600) {
                critical_violations++;
            }
        }
        REQUIRE(critical_violations == 0);
    }
    
    SECTION("Core modules are properly sized") {
        INFO("Validating core module file sizes");
        
        if (fs::exists("src/core")) {
            auto core_analyses = analyzer.analyze_directory("src/core");
            
            for (const auto& analysis : core_analyses) {
                INFO("Core file: " << analysis.file_path.string() 
                     << " (" << analysis.line_count << " lines)");
                
                // Core modules should be well-modularized
                REQUIRE(analysis.line_count <= 400);
                REQUIRE_FALSE(analysis.exceeds_line_limit);
            }
        }
    }
    
    SECTION("Network modules are properly sized") {
        INFO("Validating network module file sizes");
        
        if (fs::exists("src/network")) {
            auto network_analyses = analyzer.analyze_directory("src/network");
            
            for (const auto& analysis : network_analyses) {
                INFO("Network file: " << analysis.file_path.string() 
                     << " (" << analysis.line_count << " lines)");
                
                // Network modules should be modularized
                REQUIRE(analysis.line_count <= 450);
                REQUIRE_FALSE(analysis.exceeds_line_limit);
            }
        }
    }
    
    SECTION("Configuration modules are properly sized") {
        INFO("Validating configuration module file sizes");
        
        if (fs::exists("src/config")) {
            auto config_analyses = analyzer.analyze_directory("src/config");
            
            for (const auto& analysis : config_analyses) {
                INFO("Config file: " << analysis.file_path.string() 
                     << " (" << analysis.line_count << " lines)");
                
                // Config modules should be small and focused
                REQUIRE(analysis.line_count <= 300);
                REQUIRE_FALSE(analysis.exceeds_line_limit);
            }
        }
    }
    
    SECTION("Header files maintain interface purity") {
        INFO("Validating header file sizes for interface purity");
        
        if (fs::exists("include")) {
            auto header_analyses = analyzer.analyze_directory("include");
            
            for (const auto& analysis : header_analyses) {
                INFO("Header file: " << analysis.file_path.string() 
                     << " (" << analysis.line_count << " lines)");
                
                // Headers should be small and focused on interfaces
                REQUIRE(analysis.line_count <= 250);
                REQUIRE_FALSE(analysis.exceeds_line_limit);
            }
        }
    }
}

/**
 * @brief Property-based test generator for file size validation
 */
TEST_CASE("Property 1: File Size Modularization - Property-Based", "[property][file-size][rapidcheck]") {
    
    rc::check("All source files respect modularization limits", []() {
        FileSizeAnalyzer analyzer;
        
        // Generate test scenarios for different directories
        auto test_directories = *rc::gen::container<std::vector<std::string>>(
            rc::gen::oneOf(
                rc::gen::just(std::string("src")),
                rc::gen::just(std::string("include")),
                rc::gen::just(std::string("tests"))
            )
        );
        
        for (const auto& dir : test_directories) {
            if (fs::exists(dir)) {
                auto analyses = analyzer.analyze_directory(dir);
                
                // Property: No file should exceed critical size limits
                for (const auto& analysis : analyses) {
                    RC_ASSERT(analysis.line_count <= 600); // Critical limit
                    RC_ASSERT(analysis.byte_count <= 30000); // Critical byte limit
                    
                    // Property: Average file size should indicate good modularization
                    if (!analyses.empty()) {
                        auto stats = analyzer.get_modularization_stats(analyses);
                        RC_ASSERT(stats.average_lines_per_file <= 350);
                        RC_ASSERT(stats.compliance_rate >= 0.90); // 90% minimum compliance
                    }
                }
            }
        }
    });
}

/**
 * @brief Regression test to ensure modularization is maintained
 */
TEST_CASE("Property 1: File Size Modularization - Regression Prevention", "[property][file-size][regression]") {
    FileSizeAnalyzer analyzer;
    
    SECTION("Prevent regression to monolithic files") {
        INFO("Ensuring no files have regressed to monolithic sizes");
        
        // Known problematic files from before refactoring
        std::vector<std::string> historically_large_files = {
            "server_config.cpp",  // Was 700+ lines
            "network.cpp",        // Was 729+ lines  
            "protocol.hpp",       // Was 1142+ lines
            "game_tick.cpp",      // Was 529+ lines
            "world.cpp"           // Was 528+ lines
        };
        
        // These files should either not exist (moved/split) or be much smaller
        for (const auto& filename : historically_large_files) {
            for (const auto& search_dir : {"src", "include", "shared"}) {
                if (fs::exists(search_dir)) {
                    for (const auto& entry : fs::recursive_directory_iterator(search_dir)) {
                        if (entry.is_regular_file() && 
                            entry.path().filename() == filename) {
                            
                            auto analysis = analyzer.analyze_file(entry.path());
                            INFO("Found historically large file: " << entry.path().string() 
                                 << " (" << analysis.line_count << " lines)");
                            
                            // Should be significantly smaller than original
                            REQUIRE(analysis.line_count <= 400);
                        }
                    }
                }
            }
        }
    }
    
    SECTION("Validate modularization benefits") {
        INFO("Ensuring modularization provides expected benefits");
        
        auto all_analyses = analyzer.analyze_directory("src");
        if (!all_analyses.empty()) {
            auto stats = analyzer.get_modularization_stats(all_analyses);
            
            // Benefits of good modularization
            REQUIRE(stats.average_lines_per_file <= 300); // Readable size
            REQUIRE(stats.compliance_rate >= 0.95);       // High compliance
            REQUIRE(stats.max_lines_in_file <= 500);      // No huge files
            
            INFO("Modularization benefits achieved:");
            INFO("  - Average file size: " << stats.average_lines_per_file << " lines");
            INFO("  - Compliance rate: " << (stats.compliance_rate * 100) << "%");
            INFO("  - Largest file: " << stats.max_lines_in_file << " lines");
        }
    }
}