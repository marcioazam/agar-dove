/**
 * @file property_test_architectural_organization.cpp
 * @brief Property-based test for architectural organization
 * 
 * **Property 7: Architectural Organization**
 * **Validates: Requirements 7.1, 7.2, 7.3, 7.4, 7.5**
 * 
 * This property test validates that:
 * - Files are organized in directories that reflect architectural layers
 * - Related modules are grouped in coherent directories  
 * - Dependencies flow in one direction through the hierarchy
 * - File placement matches architectural intent
 * - Utility functions are properly grouped by functional area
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
 * @brief Architectural layer definitions
 */
enum class ArchitecturalLayer {
    CORE,      // Core game logic
    NETWORK,   // Network layer
    CONFIG,    // Configuration management
    SPATIAL,   // Spatial optimization
    UTILS      // Utility functions
};

/**
 * @brief File organization analyzer
 */
class FileOrganizationAnalyzer {
public:
    struct FileInfo {
        fs::path path;
        ArchitecturalLayer expected_layer;
        std::set<std::string> dependencies;
        std::string content_type; // "interface", "implementation", "utility"
    };
    
    /**
     * @brief Analyze file organization in source directory
     */
    std::vector<FileInfo> analyze_organization(const fs::path& src_dir) {
        std::vector<FileInfo> files;
        
        if (!fs::exists(src_dir)) {
            return files;
        }
        
        for (const auto& entry : fs::recursive_directory_iterator(src_dir)) {
            if (entry.is_regular_file()) {
                auto ext = entry.path().extension();
                if (ext == ".cpp" || ext == ".hpp" || ext == ".h") {
                    FileInfo info;
                    info.path = entry.path();
                    info.expected_layer = determine_expected_layer(entry.path());
                    info.dependencies = extract_dependencies(entry.path());
                    info.content_type = determine_content_type(entry.path());
                    files.push_back(info);
                }
            }
        }
        
        return files;
    }
    
    /**
     * @brief Check if file placement matches architectural intent
     */
    bool validate_file_placement(const FileInfo& file) {
        std::string path_str = file.path.string();
        
        switch (file.expected_layer) {
            case ArchitecturalLayer::CORE:
                return path_str.find("src/core/") != std::string::npos ||
                       path_str.find("src\\core\\") != std::string::npos;
            case ArchitecturalLayer::NETWORK:
                return path_str.find("src/network/") != std::string::npos ||
                       path_str.find("src\\network\\") != std::string::npos;
            case ArchitecturalLayer::CONFIG:
                return path_str.find("src/config/") != std::string::npos ||
                       path_str.find("src\\config\\") != std::string::npos;
            case ArchitecturalLayer::SPATIAL:
                return path_str.find("src/spatial/") != std::string::npos ||
                       path_str.find("src\\spatial\\") != std::string::npos;
            case ArchitecturalLayer::UTILS:
                return path_str.find("src/utils/") != std::string::npos ||
                       path_str.find("src\\utils\\") != std::string::npos;
        }
        return false;
    }
    
    /**
     * @brief Check dependency flow direction
     */
    bool validate_dependency_flow(const std::vector<FileInfo>& files) {
        // Build dependency graph
        std::map<ArchitecturalLayer, std::set<ArchitecturalLayer>> layer_dependencies;
        
        for (const auto& file : files) {
            for (const auto& dep : file.dependencies) {
                auto dep_layer = determine_layer_from_include(dep);
                if (dep_layer != file.expected_layer) {
                    layer_dependencies[file.expected_layer].insert(dep_layer);
                }
            }
        }
        
        // Check for circular dependencies
        return !has_circular_dependencies(layer_dependencies);
    }
    
    /**
     * @brief Check if utility functions are properly grouped
     */
    bool validate_utility_grouping(const std::vector<FileInfo>& files) {
        std::map<std::string, std::set<std::string>> utility_groups;
        
        for (const auto& file : files) {
            if (file.expected_layer == ArchitecturalLayer::UTILS) {
                std::string group = extract_utility_group(file.path);
                utility_groups[group].insert(file.path.filename().string());
            }
        }
        
        // Each utility group should have related functionality
        for (const auto& [group, files_in_group] : utility_groups) {
            if (files_in_group.size() > 1) {
                // Check that files in the same group have related names/purposes
                if (!are_utilities_related(files_in_group)) {
                    return false;
                }
            }
        }
        
        return true;
    }

private:
    ArchitecturalLayer determine_expected_layer(const fs::path& file_path) {
        std::string path_str = file_path.string();
        std::string filename = file_path.filename().string();
        
        // Analyze path and content to determine expected layer
        if (path_str.find("world") != std::string::npos ||
            path_str.find("entity") != std::string::npos ||
            path_str.find("game") != std::string::npos) {
            return ArchitecturalLayer::CORE;
        }
        
        if (path_str.find("network") != std::string::npos ||
            path_str.find("protocol") != std::string::npos ||
            path_str.find("connection") != std::string::npos) {
            return ArchitecturalLayer::NETWORK;
        }
        
        if (path_str.find("config") != std::string::npos) {
            return ArchitecturalLayer::CONFIG;
        }
        
        if (path_str.find("spatial") != std::string::npos ||
            path_str.find("grid") != std::string::npos) {
            return ArchitecturalLayer::SPATIAL;
        }
        
        return ArchitecturalLayer::UTILS;
    }
    
    std::set<std::string> extract_dependencies(const fs::path& file_path) {
        std::set<std::string> dependencies;
        
        std::ifstream file(file_path);
        if (!file.is_open()) {
            return dependencies;
        }
        
        std::string line;
        std::regex include_regex(R"(#include\s*[<"]([^>"]+)[>"])");
        
        while (std::getline(file, line)) {
            std::smatch match;
            if (std::regex_search(line, match, include_regex)) {
                dependencies.insert(match[1].str());
            }
        }
        
        return dependencies;
    }
    
    std::string determine_content_type(const fs::path& file_path) {
        std::string filename = file_path.filename().string();
        
        if (filename.find("interface") != std::string::npos ||
            file_path.extension() == ".hpp") {
            return "interface";
        }
        
        if (filename.find("util") != std::string::npos ||
            filename.find("helper") != std::string::npos) {
            return "utility";
        }
        
        return "implementation";
    }
    
    ArchitecturalLayer determine_layer_from_include(const std::string& include_path) {
        if (include_path.find("core/") != std::string::npos ||
            include_path.find("world") != std::string::npos ||
            include_path.find("entity") != std::string::npos) {
            return ArchitecturalLayer::CORE;
        }
        
        if (include_path.find("network/") != std::string::npos ||
            include_path.find("protocol") != std::string::npos) {
            return ArchitecturalLayer::NETWORK;
        }
        
        if (include_path.find("config/") != std::string::npos) {
            return ArchitecturalLayer::CONFIG;
        }
        
        if (include_path.find("spatial/") != std::string::npos) {
            return ArchitecturalLayer::SPATIAL;
        }
        
        return ArchitecturalLayer::UTILS;
    }
    
    bool has_circular_dependencies(const std::map<ArchitecturalLayer, std::set<ArchitecturalLayer>>& deps) {
        // Simple cycle detection using DFS
        std::set<ArchitecturalLayer> visited;
        std::set<ArchitecturalLayer> rec_stack;
        
        for (const auto& [layer, _] : deps) {
            if (visited.find(layer) == visited.end()) {
                if (has_cycle_util(layer, deps, visited, rec_stack)) {
                    return true;
                }
            }
        }
        
        return false;
    }
    
    bool has_cycle_util(ArchitecturalLayer layer,
                       const std::map<ArchitecturalLayer, std::set<ArchitecturalLayer>>& deps,
                       std::set<ArchitecturalLayer>& visited,
                       std::set<ArchitecturalLayer>& rec_stack) {
        visited.insert(layer);
        rec_stack.insert(layer);
        
        auto it = deps.find(layer);
        if (it != deps.end()) {
            for (const auto& dep : it->second) {
                if (visited.find(dep) == visited.end()) {
                    if (has_cycle_util(dep, deps, visited, rec_stack)) {
                        return true;
                    }
                } else if (rec_stack.find(dep) != rec_stack.end()) {
                    return true;
                }
            }
        }
        
        rec_stack.erase(layer);
        return false;
    }
    
    std::string extract_utility_group(const fs::path& file_path) {
        std::string path_str = file_path.string();
        
        if (path_str.find("math") != std::string::npos) {
            return "math";
        }
        if (path_str.find("common") != std::string::npos) {
            return "common";
        }
        if (path_str.find("string") != std::string::npos) {
            return "string";
        }
        
        return "general";
    }
    
    bool are_utilities_related(const std::set<std::string>& files) {
        // Simple heuristic: files with similar prefixes or common keywords are related
        if (files.size() <= 1) return true;
        
        std::vector<std::string> file_list(files.begin(), files.end());
        
        // Check for common prefixes or keywords
        for (size_t i = 0; i < file_list.size(); ++i) {
            for (size_t j = i + 1; j < file_list.size(); ++j) {
                if (have_common_purpose(file_list[i], file_list[j])) {
                    return true;
                }
            }
        }
        
        return files.size() <= 3; // Allow small groups
    }
    
    bool have_common_purpose(const std::string& file1, const std::string& file2) {
        // Check for common keywords or prefixes
        std::vector<std::string> keywords = {"math", "string", "file", "network", "config", "util"};
        
        for (const auto& keyword : keywords) {
            if (file1.find(keyword) != std::string::npos &&
                file2.find(keyword) != std::string::npos) {
                return true;
            }
        }
        
        return false;
    }
};

/**
 * @brief Property test for architectural organization
 */
TEST_CASE("Property 7: Architectural Organization", "[property][architectural-organization]") {
    // Feature: code-readability-refactor, Property 7: Architectural Organization
    
    FileOrganizationAnalyzer analyzer;
    
    SECTION("File placement matches architectural layers") {
        auto files = analyzer.analyze_organization("src");
        
        for (const auto& file : files) {
            REQUIRE(analyzer.validate_file_placement(file));
        }
    }
    
    SECTION("Dependencies flow in one direction") {
        auto files = analyzer.analyze_organization("src");
        REQUIRE(analyzer.validate_dependency_flow(files));
    }
    
    SECTION("Utility functions are properly grouped") {
        auto files = analyzer.analyze_organization("src");
        REQUIRE(analyzer.validate_utility_grouping(files));
    }
    
    SECTION("Property-based validation of architectural organization") {
        rc::check("Architectural organization is maintained across all source files", []() {
            FileOrganizationAnalyzer analyzer;
            auto files = analyzer.analyze_organization("src");
            
            // Property: All files should be in appropriate architectural layers
            for (const auto& file : files) {
                RC_ASSERT(analyzer.validate_file_placement(file));
            }
            
            // Property: No circular dependencies between layers
            RC_ASSERT(analyzer.validate_dependency_flow(files));
            
            // Property: Utilities are properly grouped
            RC_ASSERT(analyzer.validate_utility_grouping(files));
        });
    }
}
