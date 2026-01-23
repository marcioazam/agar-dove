/**
 * @file config_validator.hpp
 * @brief Configuration validation interface and implementation
 * 
 * Handles validation of configuration values with proper error reporting
 * and type conversion from raw string data to typed configuration structures.
 */

#pragma once

#include "agar_server/result.hpp"
#include "agar_server/data_types.hpp"
#include "config_parser.hpp"
#include <string>
#include <vector>
#include <optional>

namespace agar {

/**
 * @brief Configuration validation errors
 */
enum class ConfigValidationError {
    INVALID_VALUE,
    OUT_OF_RANGE,
    MISSING_REQUIRED,
    INVALID_FORMAT,
    DEPENDENCY_VIOLATION,
    INCONSISTENT_VALUES
};

/**
 * @brief Convert validation error to string
 */
std::string to_string(ConfigValidationError error);

/**
 * @brief Validation error details
 */
struct ValidationErrorDetail {
    ConfigValidationError type;
    std::string section;
    std::string key;
    std::string message;
    std::string current_value;
    std::string expected_format;
    
    ValidationErrorDetail(ConfigValidationError type, const std::string& section,
                         const std::string& key, const std::string& message,
                         const std::string& current_value = "",
                         const std::string& expected_format = "")
        : type(type), section(section), key(key), message(message),
          current_value(current_value), expected_format(expected_format) {}
    
    /**
     * @brief Get formatted error message
     */
    std::string to_string() const;
};

/**
 * @brief Complete server configuration with all sections
 * 
 * Extended version of the original ServerConfig with proper organization
 * and validation support.
 */
struct CompleteServerConfig {
    // Network configuration
    struct Network {
        std::string bind_address = "0.0.0.0";
        uint16_t port = 8080;
        uint32_t max_connections = 1000;
        uint32_t connection_timeout = 30000;
        uint32_t message_rate_limit = 100;
        uint32_t max_message_size = 1024;
        bool enable_compression = false;
        bool enable_encryption = false;
    } network;
    
    // World configuration
    struct World {
        float width = 2000.0f;
        float height = 2000.0f;
        uint32_t pellet_count = 500;
        float pellet_radius = 5.0f;
        float pellet_mass = 1.0f;
        float player_start_radius = 10.0f;
        float player_start_mass = 100.0f;
        float player_max_speed = 200.0f;
        float mass_to_radius_ratio = 0.1f;
        float speed_decay_factor = 0.8f;
    } world;
    
    // Spatial partitioning configuration
    struct Spatial {
        float cell_size = 100.0f;
        uint32_t max_entities_per_cell = 50;
        bool enable_optimization = true;
        float query_radius = 200.0f;
    } spatial;
    
    // Area of Interest configuration
    struct AOI {
        float aoi_radius = 300.0f;
        uint32_t max_entities_in_aoi = 200;
        uint32_t update_frequency = 20;
        bool enable_delta_updates = true;
        bool enable_prediction = false;
    } aoi;
    
    // Game tick configuration
    struct GameTick {
        uint32_t tick_rate = 20;
        uint32_t max_inputs_per_tick = 1000;
        uint32_t max_input_age = 200;
        bool enable_input_validation = true;
        bool enable_tick_stats = true;
        float max_movement_speed = 500.0f;
        uint32_t input_buffer_size = 10000;
    } game_tick;
    
    // Security configuration
    struct Security {
        bool enable_rate_limiting = true;
        bool enable_input_validation = true;
        bool enable_anti_cheat = true;
        uint32_t max_players_per_ip = 5;
        uint32_t ban_duration = 3600;
        std::vector<std::string> banned_ips;
        std::vector<std::string> admin_ips;
    } security;
    
    // Logging configuration
    struct Logging {
        std::string log_level = "INFO";
        std::string log_file = "";
        bool enable_console_log = true;
        bool enable_file_log = false;
        uint32_t max_log_file_size = 10485760;
        uint32_t max_log_files = 5;
        bool log_player_actions = false;
        bool log_network_events = false;
    } logging;
    
    // Performance configuration
    struct Performance {
        uint32_t worker_threads = 0;
        bool enable_multithreading = true;
        uint32_t memory_pool_size = 67108864;
        bool enable_memory_pool = true;
        uint32_t gc_interval = 60;
        bool enable_profiling = false;
    } performance;
    
    // Development configuration
    struct Development {
        bool enable_debug_mode = false;
        bool enable_metrics = false;
        std::string metrics_endpoint = "";
        bool enable_admin_api = false;
        uint16_t admin_port = 8081;
        bool enable_hot_reload = false;
    } development;
    
    /**
     * @brief Load default configuration values
     */
    void loadDefaults();
    
    /**
     * @brief Get configuration summary as string
     */
    std::string getSummary() const;

private:
    /**
     * @brief Load network section defaults
     */
    void loadNetworkDefaults();
    
    /**
     * @brief Load world section defaults
     */
    void loadWorldDefaults();
    
    /**
     * @brief Load spatial section defaults
     */
    void loadSpatialDefaults();
    
    /**
     * @brief Load AOI section defaults
     */
    void loadAoiDefaults();
    
    /**
     * @brief Load game tick section defaults
     */
    void loadGameTickDefaults();
    
    /**
     * @brief Load security section defaults
     */
    void loadSecurityDefaults();
    
    /**
     * @brief Load logging section defaults
     */
    void loadLoggingDefaults();
    
    /**
     * @brief Load performance section defaults
     */
    void loadPerformanceDefaults();
    
    /**
     * @brief Load development section defaults
     */
    void loadDevelopmentDefaults();
};

/**
 * @brief Interface for configuration validation operations
 * 
 * Defines the contract for validating configuration data and converting
 * from raw string values to typed configuration structures.
 */
class IConfigValidator {
public:
    virtual ~IConfigValidator() = default;
    
    /**
     * @brief Validate and convert raw configuration data
     * @param raw_data Raw configuration data from parser
     * @return Result containing validated config or validation errors
     */
    virtual Result<CompleteServerConfig, std::vector<ValidationErrorDetail>> 
        validate_and_convert(const RawConfigData& raw_data) = 0;
    
    /**
     * @brief Validate specific configuration section
     * @param section_name Name of the section to validate
     * @param section_data Raw section data
     * @return Result indicating success or validation errors
     */
    virtual Result<void, std::vector<ValidationErrorDetail>>
        validate_section(const std::string& section_name, 
                        const std::map<std::string, std::string>& section_data) = 0;
    
    /**
     * @brief Check configuration consistency across sections
     * @param config Complete configuration to check
     * @return Result indicating success or consistency errors
     */
    virtual Result<void, std::vector<ValidationErrorDetail>>
        check_consistency(const CompleteServerConfig& config) = 0;
};

/**
 * @brief Concrete implementation of configuration validator
 * 
 * Validates configuration values, performs type conversion, and checks
 * consistency across different configuration sections.
 */
class ConfigValidator : public IConfigValidator {
public:
    ConfigValidator() = default;
    ~ConfigValidator() override = default;
    
    // Non-copyable, movable
    ConfigValidator(const ConfigValidator&) = delete;
    ConfigValidator& operator=(const ConfigValidator&) = delete;
    ConfigValidator(ConfigValidator&&) = default;
    ConfigValidator& operator=(ConfigValidator&&) = default;
    
    /**
     * @brief Validate and convert raw configuration data
     */
    Result<CompleteServerConfig, std::vector<ValidationErrorDetail>> 
        validate_and_convert(const RawConfigData& raw_data) override;
    
    /**
     * @brief Validate specific configuration section
     */
    Result<void, std::vector<ValidationErrorDetail>>
        validate_section(const std::string& section_name, 
                        const std::map<std::string, std::string>& section_data) override;
    
    /**
     * @brief Check configuration consistency across sections
     */
    Result<void, std::vector<ValidationErrorDetail>>
        check_consistency(const CompleteServerConfig& config) override;

private:
    /**
     * @brief Validate network section
     */
    Result<CompleteServerConfig::Network, std::vector<ValidationErrorDetail>>
        validateNetworkSection(const std::map<std::string, std::string>& data);
    
    /**
     * @brief Validate world section
     */
    Result<CompleteServerConfig::World, std::vector<ValidationErrorDetail>>
        validateWorldSection(const std::map<std::string, std::string>& data);
    
    /**
     * @brief Validate spatial section
     */
    Result<CompleteServerConfig::Spatial, std::vector<ValidationErrorDetail>>
        validateSpatialSection(const std::map<std::string, std::string>& data);
    
    /**
     * @brief Validate AOI section
     */
    Result<CompleteServerConfig::AOI, std::vector<ValidationErrorDetail>>
        validateAoiSection(const std::map<std::string, std::string>& data);
    
    /**
     * @brief Validate game tick section
     */
    Result<CompleteServerConfig::GameTick, std::vector<ValidationErrorDetail>>
        validateGameTickSection(const std::map<std::string, std::string>& data);
    
    /**
     * @brief Validate security section
     */
    Result<CompleteServerConfig::Security, std::vector<ValidationErrorDetail>>
        validateSecuritySection(const std::map<std::string, std::string>& data);
    
    /**
     * @brief Validate logging section
     */
    Result<CompleteServerConfig::Logging, std::vector<ValidationErrorDetail>>
        validateLoggingSection(const std::map<std::string, std::string>& data);
    
    /**
     * @brief Validate performance section
     */
    Result<CompleteServerConfig::Performance, std::vector<ValidationErrorDetail>>
        validatePerformanceSection(const std::map<std::string, std::string>& data);
    
    /**
     * @brief Validate development section
     */
    Result<CompleteServerConfig::Development, std::vector<ValidationErrorDetail>>
        validateDevelopmentSection(const std::map<std::string, std::string>& data);
    
    /**
     * @brief Parse numeric value with range validation
     */
    template<typename T>
    std::optional<T> parseNumeric(const std::string& value, T minVal, T maxVal);
    
    /**
     * @brief Parse boolean value from string
     */
    std::optional<bool> parseBoolean(const std::string& value);
    
    /**
     * @brief Parse comma-separated string list
     */
    std::vector<std::string> parseStringList(const std::string& value);
    
    /**
     * @brief Validate IP address format
     */
    bool isValidIpAddress(const std::string& ip);
    
    /**
     * @brief Validate log level string
     */
    bool isValidLogLevel(const std::string& level);
    
    /**
     * @brief Get value from map with default fallback
     */
    template<typename T>
    T get_value_or_default(const std::map<std::string, std::string>& data,
                          const std::string& key, const T& default_value);
    
    /**
     * @brief Validate all configuration sections
     */
    void validate_all_sections(const RawConfigData& raw_data, 
                              CompleteServerConfig& config,
                              std::vector<ValidationErrorDetail>& all_errors);
    
    /**
     * @brief Generic section validation and update helper
     */
    template<typename T>
    void validate_section_and_update(const Result<T, std::vector<ValidationErrorDetail>>& result,
                                     T& config_section,
                                     std::vector<ValidationErrorDetail>& all_errors);
    
    /**
     * @brief Validate configuration consistency
     */
    void validate_configuration_consistency(const CompleteServerConfig& config,
                                           std::vector<ValidationErrorDetail>& all_errors);
};

} // namespace agar