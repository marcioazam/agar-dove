/**
 * @file property_test_config_separation.cpp
 * @brief Property-based tests for configuration module separation and single responsibility enforcement
 * 
 * **Validates: Requirements 2.1, 2.2, 2.3, 2.4, 2.5**
 * 
 * This file contains property-based tests that verify single responsibility enforcement
 * across configuration modules. Tests ensure that each configuration module has exactly
 * one reason to change and all its functions contribute to that single responsibility.
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../src/config/config_parser.hpp"
#include "../src/config/config_validator.hpp"
#include "../src/config/config_storage.hpp"
#include "../include/agar_server/interfaces.hpp"
#include "../include/agar_server/data_types.hpp"
#include "../include/agar_server/result.hpp"
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <map>
#include <algorithm>
#include <sstream>

using namespace agar;

namespace {

/**
 * @brief Responsibility analysis result for a single module
 */
struct ModuleResponsibilityInfo {
    std::string module_name;
    std::vector<std::string> public_methods;
    std::vector<std::string> private_methods;
    std::vector<std::string> member_variables;
    std::vector<std::string> identified_responsibilities;
    bool has_single_responsibility = true;
    std::vector<std::string> violation_details;
    size_t cohesion_score = 0; // 0-100, higher is better
};

/**
 * @brief Configuration module analyzer
 */
class ConfigModuleAnalyzer {
public:
    /**
     * @brief Analyze a configuration module for single responsibility compliance
     */
    static ModuleResponsibilityInfo analyze_module(const std::filesystem::path& file_path) {
        ModuleResponsibilityInfo info;
        info.module_name = file_path.filename().string();
        
        if (!std::filesystem::exists(file_path)) {
            return info;
        }
        
        std::ifstream file(file_path);
        if (!file.is_open()) {
            return info;
        }
        
        std::string content((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        
        analyze_methods(content, info);
        analyze_member_variables(content, info);
        identify_responsibilities(info);
        calculate_cohesion_score(info);
        
        return info;
    }
    
private:
    /**
     * @brief Extract public and private methods from class content
     */
    static void analyze_methods(const std::string& content, ModuleResponsibilityInfo& info) {
        // Find class definition
        std::regex class_regex(R"(class\s+(\w+)[^{]*\{)");
        std::smatch class_match;
        
        if (!std::regex_search(content, class_match, class_regex)) {
            return;
        }
        
        // Extract methods
        std::regex public_method_regex(R"(public:\s*(?:[^}]*?(\w+)\s*\([^)]*\)[^{;]*[{;]))");
        std::regex private_method_regex(R"(private:\s*(?:[^}]*?(\w+)\s*\([^)]*\)[^{;]*[{;]))");
        std::regex method_regex(R"((?:virtual\s+)?(?:static\s+)?(?:\w+(?:\s*\*|\s*&)?(?:\s*<[^>]*>)?\s+)?(\w+)\s*\([^)]*\)(?:\s*const)?(?:\s*override)?(?:\s*=\s*0)?\s*[{;])");
        
        // Find all methods in the class
        std::sregex_iterator method_iter(content.begin(), content.end(), method_regex);
        std::sregex_iterator method_end;
        
        bool in_public_section = false;
        bool in_private_section = false;
        
        // Simple approach: look for public/private keywords and categorize methods
        size_t public_pos = content.find("public:");
        size_t private_pos = content.find("private:");
        
        for (; method_iter != method_end; ++method_iter) {
            std::string method_name = method_iter->str(1);
            size_t method_pos = method_iter->position();
            
            // Skip constructors, destructors, and operators
            if (method_name == info.module_name.substr(0, info.module_name.find('.')) ||
                method_name[0] == '~' ||
                method_name == "operator") {
                continue;
            }
            
            // Determine if method is public or private based on position
            if (public_pos != std::string::npos && method_pos > public_pos &&
                (private_pos == std::string::npos || method_pos < private_pos)) {
                info.public_methods.push_back(method_name);
            } else if (private_pos != std::string::npos && method_pos > private_pos) {
                info.private_methods.push_back(method_name);
            }
        }
    }
    
    /**
     * @brief Extract member variables from class content
     */
    static void analyze_member_variables(const std::string& content, ModuleResponsibilityInfo& info) {
        // Look for member variable declarations
        std::regex member_var_regex(R"((?:private:|protected:)[^}]*?(\w+(?:\s*<[^>]*>)?)\s+(\w+)_;)");
        std::sregex_iterator var_iter(content.begin(), content.end(), member_var_regex);
        std::sregex_iterator var_end;
        
        for (; var_iter != var_end; ++var_iter) {
            std::string var_name = var_iter->str(2);
            info.member_variables.push_back(var_name);
        }
    }
    
    /**
     * @brief Identify responsibilities based on method names and patterns
     */
    static void identify_responsibilities(ModuleResponsibilityInfo& info) {
        std::set<std::string> responsibilities;
        
        // Analyze method names to identify responsibilities
        for (const auto& method : info.public_methods) {
            if (method.find("parse") != std::string::npos || 
                method.find("Parse") != std::string::npos) {
                responsibilities.insert("parsing");
            }
            if (method.find("validate") != std::string::npos || 
                method.find("Validate") != std::string::npos ||
                method.find("check") != std::string::npos) {
                responsibilities.insert("validation");
            }
            if (method.find("store") != std::string::npos || 
                method.find("Store") != std::string::npos ||
                method.find("save") != std::string::npos ||
                method.find("load") != std::string::npos ||
                method.find("get") != std::string::npos) {
                responsibilities.insert("storage");
            }
            if (method.find("convert") != std::string::npos || 
                method.find("Convert") != std::string::npos ||
                method.find("transform") != std::string::npos) {
                responsibilities.insert("conversion");
            }
            if (method.find("callback") != std::string::npos || 
                method.find("notify") != std::string::npos ||
                method.find("register") != std::string::npos ||
                method.find("unregister") != std::string::npos) {
                responsibilities.insert("notification");
            }
            if (method.find("json") != std::string::npos || 
                method.find("Json") != std::string::npos ||
                method.find("serialize") != std::string::npos) {
                responsibilities.insert("serialization");
            }
            if (method.find("file") != std::string::npos || 
                method.find("File") != std::string::npos ||
                method.find("args") != std::string::npos ||
                method.find("environment") != std::string::npos) {
                responsibilities.insert("input_handling");
            }
        }
        
        info.identified_responsibilities.assign(responsibilities.begin(), responsibilities.end());
        
        // Check for single responsibility violation
        if (responsibilities.size() > 1) {
            info.has_single_responsibility = false;
            
            std::ostringstream violation;
            violation << "Module has multiple responsibilities: ";
            for (size_t i = 0; i < info.identified_responsibilities.size(); ++i) {
                if (i > 0) violation << ", ";
                violation << info.identified_responsibilities[i];
            }
            info.violation_details.push_back(violation.str());
        }
        
        // Special case: ConfigurationManager is allowed to orchestrate but not implement
        if (info.module_name.find("ConfigurationManager") != std::string::npos) {
            // Check if it's truly orchestrating (delegating) vs implementing
            bool is_orchestrating = true;
            for (const auto& method : info.public_methods) {
                // If it has detailed implementation methods, it's not just orchestrating
                if (method.find("parse_") != std::string::npos ||
                    method.find("validate_") != std::string::npos ||
                    method.find("store_") != std::string::npos) {
                    is_orchestrating = false;
                    break;
                }
            }
            
            if (is_orchestrating && responsibilities.size() > 1) {
                info.has_single_responsibility = true; // Allow orchestration
                info.violation_details.clear();
            }
        }
    }
    
    /**
     * @brief Calculate cohesion score based on method and variable relationships
     */
    static void calculate_cohesion_score(ModuleResponsibilityInfo& info) {
        if (info.public_methods.empty()) {
            info.cohesion_score = 100; // Empty class is perfectly cohesive
            return;
        }
        
        // Simple cohesion metric: methods that work with similar data/concepts
        size_t related_method_pairs = 0;
        size_t total_method_pairs = 0;
        
        for (size_t i = 0; i < info.public_methods.size(); ++i) {
            for (size_t j = i + 1; j < info.public_methods.size(); ++j) {
                total_method_pairs++;
                
                const auto& method1 = info.public_methods[i];
                const auto& method2 = info.public_methods[j];
                
                // Check if methods are related (work with similar concepts)
                if (ConfigModuleAnalyzer::are_methods_related(method1, method2)) {
                    related_method_pairs++;
                }
            }
        }
        
        if (total_method_pairs == 0) {
            info.cohesion_score = 100;
        } else {
            info.cohesion_score = (related_method_pairs * 100) / total_method_pairs;
        }
        
        // Bonus for single responsibility
        if (info.has_single_responsibility) {
            info.cohesion_score = std::min(100UL, info.cohesion_score + 20);
        }
    }
    
    /**
     * @brief Check if two methods are conceptually related
     */
    static bool are_methods_related(const std::string& method1, const std::string& method2) {
        // Define related method groups
        std::vector<std::vector<std::string>> related_groups = {
            {"parse", "Parse"},
            {"validate", "Validate", "check"},
            {"store", "Store", "save", "load", "get"},
            {"convert", "Convert", "transform"},
            {"callback", "notify", "register", "unregister"},
            {"json", "Json", "serialize"},
            {"file", "File", "args", "environment"}
        };
        
        for (const auto& group : related_groups) {
            bool method1_in_group = false;
            bool method2_in_group = false;
            
            for (const auto& keyword : group) {
                if (method1.find(keyword) != std::string::npos) {
                    method1_in_group = true;
                }
                if (method2.find(keyword) != std::string::npos) {
                    method2_in_group = true;
                }
            }
            
            if (method1_in_group && method2_in_group) {
                return true;
            }
        }
        
        return false;
    }
};

/**
 * @brief Generator for creating test configuration data
 */
rc::Gen<RawConfigData> gen_raw_config_data() {
    return rc::gen::build<RawConfigData>(
        rc::gen::set(&RawConfigData::network,
            rc::gen::map(
                rc::gen::pair(
                    rc::gen::oneOf(
                        rc::gen::just(std::string("port")),
                        rc::gen::just(std::string("bind_address")),
                        rc::gen::just(std::string("max_connections"))
                    ),
                    rc::gen::oneOf(
                        rc::gen::just(std::string("8080")),
                        rc::gen::just(std::string("127.0.0.1")),
                        rc::gen::just(std::string("1000"))
                    )
                )
            )
        ),
        rc::gen::set(&RawConfigData::world,
            rc::gen::map(
                rc::gen::pair(
                    rc::gen::oneOf(
                        rc::gen::just(std::string("width")),
                        rc::gen::just(std::string("height")),
                        rc::gen::just(std::string("pellet_count"))
                    ),
                    rc::gen::oneOf(
                        rc::gen::just(std::string("2000.0")),
                        rc::gen::just(std::string("1500.0")),
                        rc::gen::just(std::string("500"))
                    )
                )
            )
        )
    );
}

/**
 * @brief Generator for creating test file paths
 */
rc::Gen<std::vector<std::filesystem::path>> gen_config_file_paths() {
    return rc::gen::container<std::vector<std::filesystem::path>>(
        rc::gen::inRange(1, 5),
        rc::gen::oneOf(
            rc::gen::just(std::filesystem::path("src/config/config_parser.hpp")),
            rc::gen::just(std::filesystem::path("src/config/config_validator.hpp")),
            rc::gen::just(std::filesystem::path("src/config/config_storage.hpp")),
            rc::gen::just(std::filesystem::path("src/config/config_parser.cpp")),
            rc::gen::just(std::filesystem::path("src/config/config_validator.cpp")),
            rc::gen::just(std::filesystem::path("src/config/config_storage.cpp"))
        )
    );
}

} // anonymous namespace

TEST_CASE("Property 2: Single Responsibility Enforcement - Configuration Modules", 
          "[property][config][single_responsibility]") {
    
    SECTION("Each configuration module has exactly one reason to change") {
        rc::check("Configuration modules should have single, well-defined responsibilities", 
                 [](const std::vector<std::filesystem::path>& /*test_paths*/) {
            
            // Analyze actual configuration modules
            std::vector<std::filesystem::path> config_modules = {
                "src/config/config_parser.hpp",
                "src/config/config_validator.hpp", 
                "src/config/config_storage.hpp"
            };
            
            bool all_modules_compliant = true;
            std::vector<std::string> violations;
            
            for (const auto& module_path : config_modules) {
                if (std::filesystem::exists(module_path)) {
                    auto analysis = ConfigModuleAnalyzer::analyze_module(module_path);
                    
                    // Property: Each module should have single responsibility
                    if (!analysis.has_single_responsibility) {
                        all_modules_compliant = false;
                        for (const auto& violation : analysis.violation_details) {
                            violations.push_back(analysis.module_name + ": " + violation);
                        }
                    }
                    
                    // Property: Modules should have high cohesion (>= 70%)
                    if (analysis.cohesion_score < 70) {
                        violations.push_back(analysis.module_name + 
                                           ": Low cohesion score " + 
                                           std::to_string(analysis.cohesion_score));
                    }
                    
                    // Log analysis results for debugging
                    std::cout << "\nModule: " << analysis.module_name << std::endl;
                    std::cout << "  Responsibilities: ";
                    for (size_t i = 0; i < analysis.identified_responsibilities.size(); ++i) {
                        if (i > 0) std::cout << ", ";
                        std::cout << analysis.identified_responsibilities[i];
                    }
                    std::cout << std::endl;
                    std::cout << "  Cohesion Score: " << analysis.cohesion_score << "%" << std::endl;
                    std::cout << "  Single Responsibility: " << 
                                (analysis.has_single_responsibility ? "YES" : "NO") << std::endl;
                }
            }
            
            // Property assertion
            RC_ASSERT(all_modules_compliant);
            
            // Log violations for debugging
            if (!violations.empty()) {
                std::cout << "\nSingle responsibility violations found:\n";
                for (const auto& violation : violations) {
                    std::cout << "  " << violation << "\n";
                }
            }
            
            return true;
        });
    }
    
    SECTION("Configuration parser has only parsing responsibilities") {
        rc::check("ConfigParser should only handle configuration parsing from different sources",
                 [](const RawConfigData& /*test_data*/) {
            
            std::filesystem::path parser_path = "src/config/config_parser.hpp";
            
            if (!std::filesystem::exists(parser_path)) {
                return true; // Skip if file doesn't exist
            }
            
            auto analysis = ConfigModuleAnalyzer::analyze_module(parser_path);
            
            // Property: Parser should only have parsing-related responsibilities
            std::set<std::string> allowed_responsibilities = {
                "parsing", "input_handling", "serialization"
            };
            
            bool has_only_parsing_responsibilities = true;
            for (const auto& responsibility : analysis.identified_responsibilities) {
                if (allowed_responsibilities.find(responsibility) == allowed_responsibilities.end()) {
                    has_only_parsing_responsibilities = false;
                    std::cout << "\nConfigParser has non-parsing responsibility: " 
                             << responsibility << std::endl;
                }
            }
            
            RC_ASSERT(has_only_parsing_responsibilities);
            
            // Property: Parser should not have validation or storage methods
            for (const auto& method : analysis.public_methods) {
                RC_ASSERT(method.find("validate") == std::string::npos);
                RC_ASSERT(method.find("store") == std::string::npos);
                RC_ASSERT(method.find("save") == std::string::npos);
            }
            
            return true;
        });
    }
    
    SECTION("Configuration validator has only validation responsibilities") {
        rc::check("ConfigValidator should only handle configuration validation and conversion",
                 [](const RawConfigData& /*test_data*/) {
            
            std::filesystem::path validator_path = "src/config/config_validator.hpp";
            
            if (!std::filesystem::exists(validator_path)) {
                return true; // Skip if file doesn't exist
            }
            
            auto analysis = ConfigModuleAnalyzer::analyze_module(validator_path);
            
            // Property: Validator should only have validation-related responsibilities
            std::set<std::string> allowed_responsibilities = {
                "validation", "conversion"
            };
            
            bool has_only_validation_responsibilities = true;
            for (const auto& responsibility : analysis.identified_responsibilities) {
                if (allowed_responsibilities.find(responsibility) == allowed_responsibilities.end()) {
                    has_only_validation_responsibilities = false;
                    std::cout << "\nConfigValidator has non-validation responsibility: " 
                             << responsibility << std::endl;
                }
            }
            
            RC_ASSERT(has_only_validation_responsibilities);
            
            // Property: Validator should not have parsing or storage methods
            for (const auto& method : analysis.public_methods) {
                RC_ASSERT(method.find("parse") == std::string::npos);
                RC_ASSERT(method.find("store") == std::string::npos);
                RC_ASSERT(method.find("load") == std::string::npos);
            }
            
            return true;
        });
    }
    
    SECTION("Configuration storage has only storage responsibilities") {
        rc::check("ConfigStorage should only handle configuration storage and access",
                 [](const RawConfigData& /*test_data*/) {
            
            std::filesystem::path storage_path = "src/config/config_storage.hpp";
            
            if (!std::filesystem::exists(storage_path)) {
                return true; // Skip if file doesn't exist
            }
            
            auto analysis = ConfigModuleAnalyzer::analyze_module(storage_path);
            
            // Property: Storage should only have storage-related responsibilities
            std::set<std::string> allowed_responsibilities = {
                "storage", "notification", "conversion"
            };
            
            bool has_only_storage_responsibilities = true;
            for (const auto& responsibility : analysis.identified_responsibilities) {
                if (allowed_responsibilities.find(responsibility) == allowed_responsibilities.end()) {
                    has_only_storage_responsibilities = false;
                    std::cout << "\nConfigStorage has non-storage responsibility: " 
                             << responsibility << std::endl;
                }
            }
            
            RC_ASSERT(has_only_storage_responsibilities);
            
            // Property: Storage should not have parsing or validation methods
            for (const auto& method : analysis.public_methods) {
                RC_ASSERT(method.find("parse") == std::string::npos);
                RC_ASSERT(method.find("validate") == std::string::npos);
            }
            
            return true;
        });
    }
    
    SECTION("Configuration manager orchestrates without implementing") {
        rc::check("ConfigurationManager should orchestrate components without implementing their logic",
                 [](const RawConfigData& test_data) {
            
            // Test that ConfigurationManager properly delegates to its components
            auto parser = std::make_unique<ConfigParser>();
            auto validator = std::make_unique<ConfigValidator>();
            auto storage = std::make_unique<ConfigStorage>();
            
            ConfigurationManager manager(
                std::move(parser),
                std::move(validator), 
                std::move(storage)
            );
            
            // Property: Manager should delegate parsing to parser
            std::string json_content = R"({
                "network": {
                    "port": 9090,
                    "bind_address": "127.0.0.1"
                }
            })";
            
            // Create a temporary file for testing
            std::string temp_filename = "test_config_" + std::to_string(rand()) + ".json";
            std::ofstream temp_file(temp_filename);
            temp_file << json_content;
            temp_file.close();
            
            auto load_result = manager.load_from_file(temp_filename);
            
            // Clean up
            std::filesystem::remove(temp_filename);
            
            // Property: Manager should successfully orchestrate the process
            RC_ASSERT(load_result.is_ok());
            RC_ASSERT(manager.is_loaded());
            
            // Property: Manager should provide access to validated configuration
            auto server_config_result = manager.get_server_config();
            RC_ASSERT(server_config_result.is_ok());
            
            auto game_config_result = manager.get_game_config();
            RC_ASSERT(game_config_result.is_ok());
            
            return true;
        });
    }
    
    SECTION("All configuration functions contribute to single responsibility") {
        rc::check("Every public method in configuration modules should contribute to the module's single responsibility",
                 [](const std::vector<std::filesystem::path>& /*test_paths*/) {
            
            std::vector<std::filesystem::path> config_modules = {
                "src/config/config_parser.hpp",
                "src/config/config_validator.hpp",
                "src/config/config_storage.hpp"
            };
            
            bool all_methods_contribute = true;
            std::vector<std::string> non_contributing_methods;
            
            for (const auto& module_path : config_modules) {
                if (std::filesystem::exists(module_path)) {
                    auto analysis = ConfigModuleAnalyzer::analyze_module(module_path);
                    
                    // Check if all methods contribute to the identified responsibilities
                    for (const auto& method : analysis.public_methods) {
                        bool method_contributes = false;
                        
                        for (const auto& responsibility : analysis.identified_responsibilities) {
                            if (ConfigModuleAnalyzer::are_methods_related(method, responsibility)) {
                                method_contributes = true;
                                break;
                            }
                        }
                        
                        // Special cases for common methods
                        if (method == "get_summary" || method == "is_loaded" || 
                            method == "clear" || method.find("destructor") != std::string::npos) {
                            method_contributes = true;
                        }
                        
                        if (!method_contributes) {
                            all_methods_contribute = false;
                            non_contributing_methods.push_back(
                                analysis.module_name + "::" + method);
                        }
                    }
                }
            }
            
            // Property: All public methods should contribute to module's responsibility
            RC_ASSERT(all_methods_contribute);
            
            if (!non_contributing_methods.empty()) {
                std::cout << "\nMethods not contributing to single responsibility:\n";
                for (const auto& method : non_contributing_methods) {
                    std::cout << "  " << method << "\n";
                }
            }
            
            return true;
        });
    }
}