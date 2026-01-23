/**
 * @file config_parser.hpp
 * @brief Configuration file parsing interface and implementation
 * 
 * Handles parsing configuration from various sources (files, command line, environment)
 * with proper error handling using the Result pattern.
 */

#pragma once

#include "agar_server/result.hpp"
#include "agar_server/data_types.hpp"
#include <string>
#include <map>
#include <vector>
#include <optional>

namespace agar {

/**
 * @brief Configuration parsing errors
 */
enum class ConfigParseError {
    FILE_NOT_FOUND,
    FILE_READ_ERROR,
    INVALID_JSON,
    INVALID_ARGUMENT,
    MISSING_VALUE,
    INVALID_FORMAT
};

/**
 * @brief Convert parse error to string
 */
std::string to_string(ConfigParseError error);

/**
 * @brief Raw configuration data structure
 * 
 * Holds parsed configuration values before validation and type conversion.
 * Uses string values to preserve original format for error reporting.
 */
struct RawConfigData {
    // Network section
    std::map<std::string, std::string> network;
    
    // World section  
    std::map<std::string, std::string> world;
    
    // Spatial section
    std::map<std::string, std::string> spatial;
    
    // AOI section
    std::map<std::string, std::string> aoi;
    
    // Game tick section
    std::map<std::string, std::string> game_tick;
    
    // Security section
    std::map<std::string, std::string> security;
    
    // Logging section
    std::map<std::string, std::string> logging;
    
    // Performance section
    std::map<std::string, std::string> performance;
    
    // Development section
    std::map<std::string, std::string> development;
    
    /**
     * @brief Check if configuration data is empty
     */
    bool is_empty() const;
    
    /**
     * @brief Get value from specific section
     */
    std::optional<std::string> get_value(const std::string& section, const std::string& key) const;
    
    /**
     * @brief Set value in specific section
     */
    void set_value(const std::string& section, const std::string& key, const std::string& value);
};

/**
 * @brief Interface for configuration parsing operations
 * 
 * Defines the contract for parsing configuration from different sources.
 * Implementations handle specific formats (JSON, TOML, etc.) and sources.
 */
class IConfigParser {
public:
    virtual ~IConfigParser() = default;
    
    /**
     * @brief Parse configuration from JSON file
     * @param filename Path to configuration file
     * @return Result containing parsed data or error
     */
    virtual Result<RawConfigData, ConfigParseError> parse_file(const std::string& filename) = 0;
    
    /**
     * @brief Parse configuration from command line arguments
     * @param argc Argument count
     * @param argv Argument values
     * @return Result containing parsed data or error
     */
    virtual Result<RawConfigData, ConfigParseError> parse_args(int argc, char* argv[]) = 0;
    
    /**
     * @brief Parse configuration from environment variables
     * @return Result containing parsed data or error
     */
    virtual Result<RawConfigData, ConfigParseError> parse_environment() = 0;
    
    /**
     * @brief Parse configuration from JSON string
     * @param json_content JSON string content
     * @return Result containing parsed data or error
     */
    virtual Result<RawConfigData, ConfigParseError> parse_json_string(const std::string& json_content) = 0;
    
    /**
     * @brief Generate JSON string from configuration data
     * @param data Configuration data to serialize
     * @return Result containing JSON string or error
     */
    virtual Result<std::string, ConfigParseError> to_json_string(const RawConfigData& data) = 0;
};

/**
 * @brief Concrete implementation of configuration parser
 * 
 * Handles JSON file parsing, command line argument parsing, and environment
 * variable parsing with proper error handling and validation.
 */
class ConfigParser : public IConfigParser {
public:
    ConfigParser() = default;
    ~ConfigParser() override = default;
    
    // Non-copyable, movable
    ConfigParser(const ConfigParser&) = delete;
    ConfigParser& operator=(const ConfigParser&) = delete;
    ConfigParser(ConfigParser&&) = default;
    ConfigParser& operator=(ConfigParser&&) = default;
    
    /**
     * @brief Parse configuration from JSON file
     */
    Result<RawConfigData, ConfigParseError> parse_file(const std::string& filename) override;
    
    /**
     * @brief Parse configuration from command line arguments
     */
    Result<RawConfigData, ConfigParseError> parse_args(int argc, char* argv[]) override;
    
    /**
     * @brief Parse configuration from environment variables
     */
    Result<RawConfigData, ConfigParseError> parse_environment() override;
    
    /**
     * @brief Parse configuration from JSON string
     */
    Result<RawConfigData, ConfigParseError> parse_json_string(const std::string& json_content) override;
    
    /**
     * @brief Generate JSON string from configuration data
     */
    Result<std::string, ConfigParseError> to_json_string(const RawConfigData& data) override;
    
    /**
     * @brief Print help message for command line arguments
     */
    static void print_help();
    
    /**
     * @brief Print configuration template
     */
    static void print_config_template();

private:
    /**
     * @brief Parse a single command line argument
     */
    bool parse_single_argument(const std::string& arg, const std::string& value, RawConfigData& data);
    
    /**
     * @brief Parse JSON object content into raw config data
     */
    Result<void, ConfigParseError> parse_json_object(const std::string& json_content, RawConfigData& data);
    
    /**
     * @brief Validate file path for reading or writing
     */
    bool validate_file_path(const std::string& filename, bool for_writing);
    
    /**
     * @brief Get environment variable value with optional default
     */
    std::string get_env_var(const std::string& name, const std::string& default_value = "");
    
    /**
     * @brief Parse comma-separated string list
     */
    std::vector<std::string> parse_string_list(const std::string& value);
    
    /**
     * @brief Escape string for JSON output
     */
    std::string escape_json_string(const std::string& str);
    
    /**
     * @brief Generate JSON section from key-value map
     */
    std::string generate_json_section(const std::string& section_name, 
                                    const std::map<std::string, std::string>& section_data,
                                    int indent = 2);
};

} // namespace agar