/**
 * @file config_validator.cpp
 * @brief Implementation of configuration validation functionality
 */

#include "config_validator.hpp"
#include <iostream>
#include <sstream>
#include <algorithm>
#include <regex>
#include <thread>

namespace agar {

std::string to_string(ConfigValidationError error) {
    switch (error) {
        case ConfigValidationError::INVALID_VALUE: return "Invalid value";
        case ConfigValidationError::OUT_OF_RANGE: return "Value out of range";
        case ConfigValidationError::MISSING_REQUIRED: return "Missing required value";
        case ConfigValidationError::INVALID_FORMAT: return "Invalid format";
        case ConfigValidationError::DEPENDENCY_VIOLATION: return "Dependency violation";
        case ConfigValidationError::INCONSISTENT_VALUES: return "Inconsistent values";
        default: return "Unknown validation error";
    }
}

std::string ValidationErrorDetail::to_string() const {
    std::ostringstream oss;
    oss << "[" << section << "." << key << "] " << message;
    if (!current_value.empty()) {
        oss << " (current: " << current_value << ")";
    }
    if (!expected_format.empty()) {
        oss << " (expected: " << expected_format << ")";
    }
    return oss.str();
}

// CompleteServerConfig implementation

void CompleteServerConfig::load_defaults() {
    load_network_defaults();
    load_world_defaults();
    load_spatial_defaults();
    load_aoi_defaults();
    load_game_tick_defaults();
    load_security_defaults();
    load_logging_defaults();
    load_performance_defaults();
    load_development_defaults();
}

std::string CompleteServerConfig::get_summary() const {
    std::ostringstream oss;
    oss << "=== Agar-lite Server Configuration ===" << std::endl;
    oss << "Network:" << std::endl;
    oss << "  Bind Address: " << network.bind_address << std::endl;
    oss << "  Port: " << network.port << std::endl;
    oss << "  Max Connections: " << network.max_connections << std::endl;
    oss << "  Rate Limit: " << network.message_rate_limit << " msg/s" << std::endl;
    
    oss << "World:" << std::endl;
    oss << "  Dimensions: " << world.width << "x" << world.height << std::endl;
    oss << "  Pellets: " << world.pellet_count << std::endl;
    oss << "  Player Start Mass: " << world.player_start_mass << std::endl;
    
    oss << "Game Tick:" << std::endl;
    oss << "  Tick Rate: " << game_tick.tick_rate << " Hz" << std::endl;
    oss << "  Max Inputs/Tick: " << game_tick.max_inputs_per_tick << std::endl;
    
    oss << "AOI:" << std::endl;
    oss << "  AOI Radius: " << aoi.aoi_radius << std::endl;
    oss << "  Update Frequency: " << aoi.update_frequency << " Hz" << std::endl;
    
    oss << "Security:" << std::endl;
    oss << "  Rate Limiting: " << (security.enable_rate_limiting ? "Enabled" : "Disabled") << std::endl;
    oss << "  Anti-cheat: " << (security.enable_anti_cheat ? "Enabled" : "Disabled") << std::endl;
    oss << "  Max Players/IP: " << security.max_players_per_ip << std::endl;
    
    return oss.str();
}

// ConfigValidator implementation

Result<CompleteServerConfig, std::vector<ValidationErrorDetail>> 
ConfigValidator::validate_and_convert(const RawConfigData& raw_data) {
    CompleteServerConfig config;
    config.load_defaults();
    
    std::vector<ValidationErrorDetail> all_errors;
    
    // Validate all sections
    validate_all_sections(raw_data, config, all_errors);
    
    // Check consistency if no validation errors
    if (all_errors.empty()) {
        validate_configuration_consistency(config, all_errors);
    }
    
    if (!all_errors.empty()) {
        return error<CompleteServerConfig>(std::move(all_errors));
    }
    
    return ok(std::move(config));
}

Result<void, std::vector<ValidationErrorDetail>>
ConfigValidator::validate_section(const std::string& section_name, 
                                const std::map<std::string, std::string>& section_data) {
    std::vector<ValidationErrorDetail> errors;
    
    if (section_name == "network") {
        auto result = validate_network_section(section_data);
        if (result.is_error()) {
            errors = result.error();
        }
    } else if (section_name == "world") {
        auto result = validate_world_section(section_data);
        if (result.is_error()) {
            errors = result.error();
        }
    } else if (section_name == "spatial") {
        auto result = validate_spatial_section(section_data);
        if (result.is_error()) {
            errors = result.error();
        }
    } else if (section_name == "aoi") {
        auto result = validate_aoi_section(section_data);
        if (result.is_error()) {
            errors = result.error();
        }
    } else if (section_name == "game_tick") {
        auto result = validate_game_tick_section(section_data);
        if (result.is_error()) {
            errors = result.error();
        }
    } else if (section_name == "security") {
        auto result = validate_security_section(section_data);
        if (result.is_error()) {
            errors = result.error();
        }
    } else if (section_name == "logging") {
        auto result = validate_logging_section(section_data);
        if (result.is_error()) {
            errors = result.error();
        }
    } else if (section_name == "performance") {
        auto result = validate_performance_section(section_data);
        if (result.is_error()) {
            errors = result.error();
        }
    } else if (section_name == "development") {
        auto result = validate_development_section(section_data);
        if (result.is_error()) {
            errors = result.error();
        }
    }
    
    if (!errors.empty()) {
        return error<void>(std::move(errors));
    }
    
    return ok();
}

Result<void, std::vector<ValidationErrorDetail>>
ConfigValidator::check_consistency(const CompleteServerConfig& config) {
    std::vector<ValidationErrorDetail> errors;
    
    // Check that AOI radius is reasonable compared to world size
    float min_world_dimension = std::min(config.world.width, config.world.height);
    if (config.aoi.aoi_radius > min_world_dimension / 2.0f) {
        errors.emplace_back(
            ConfigValidationError::INCONSISTENT_VALUES,
            "aoi", "aoi_radius",
            "AOI radius is too large for world size",
            std::to_string(config.aoi.aoi_radius),
            "< " + std::to_string(min_world_dimension / 2.0f)
        );
    }
    
    // Check that spatial cell size is reasonable
    if (config.spatial.cell_size > min_world_dimension / 10.0f) {
        errors.emplace_back(
            ConfigValidationError::INCONSISTENT_VALUES,
            "spatial", "cell_size",
            "Spatial cell size is too large for world size",
            std::to_string(config.spatial.cell_size),
            "< " + std::to_string(min_world_dimension / 10.0f)
        );
    }
    
    // Check that tick rate and AOI update frequency are compatible
    if (config.aoi.update_frequency > config.game_tick.tick_rate) {
        errors.emplace_back(
            ConfigValidationError::INCONSISTENT_VALUES,
            "aoi", "update_frequency",
            "AOI update frequency cannot exceed tick rate",
            std::to_string(config.aoi.update_frequency),
            "<= " + std::to_string(config.game_tick.tick_rate)
        );
    }
    
    // Check that admin port is different from main port
    if (config.development.enable_admin_api && 
        config.development.admin_port == config.network.port) {
        errors.emplace_back(
            ConfigValidationError::INCONSISTENT_VALUES,
            "development", "admin_port",
            "Admin port must be different from main server port",
            std::to_string(config.development.admin_port),
            "!= " + std::to_string(config.network.port)
        );
    }
    
    if (!errors.empty()) {
        return error<void>(std::move(errors));
    }
    
    return ok();
}

// Private validation methods

Result<CompleteServerConfig::Network, std::vector<ValidationErrorDetail>>
ConfigValidator::validate_network_section(const std::map<std::string, std::string>& data) {
    CompleteServerConfig::Network network;
    network = CompleteServerConfig{}.network; // Load defaults
    
    std::vector<ValidationErrorDetail> errors;
    
    // Validate bind_address
    if (auto it = data.find("bind_address"); it != data.end()) {
        if (is_valid_ip_address(it->second) || it->second == "0.0.0.0" || it->second == "localhost") {
            network.bind_address = it->second;
        } else {
            errors.emplace_back(
                ConfigValidationError::INVALID_FORMAT,
                "network", "bind_address",
                "Invalid IP address format",
                it->second,
                "Valid IP address or 0.0.0.0"
            );
        }
    }
    
    // Validate port
    if (auto it = data.find("port"); it != data.end()) {
        auto port = parse_numeric<uint16_t>(it->second, 1, 65535);
        if (port) {
            network.port = *port;
        } else {
            errors.emplace_back(
                ConfigValidationError::OUT_OF_RANGE,
                "network", "port",
                "Port must be between 1 and 65535",
                it->second,
                "1-65535"
            );
        }
    }
    
    // Validate max_connections
    if (auto it = data.find("max_connections"); it != data.end()) {
        auto max_conn = parse_numeric<uint32_t>(it->second, 1, 100000);
        if (max_conn) {
            network.max_connections = *max_conn;
        } else {
            errors.emplace_back(
                ConfigValidationError::OUT_OF_RANGE,
                "network", "max_connections",
                "Max connections must be between 1 and 100000",
                it->second,
                "1-100000"
            );
        }
    }
    
    // Validate connection_timeout
    if (auto it = data.find("connection_timeout"); it != data.end()) {
        auto timeout = parse_numeric<uint32_t>(it->second, 1000, 300000);
        if (timeout) {
            network.connection_timeout = *timeout;
        } else {
            errors.emplace_back(
                ConfigValidationError::OUT_OF_RANGE,
                "network", "connection_timeout",
                "Connection timeout must be between 1000 and 300000 ms",
                it->second,
                "1000-300000"
            );
        }
    }
    
    // Validate message_rate_limit
    if (auto it = data.find("message_rate_limit"); it != data.end()) {
        auto rate_limit = parse_numeric<uint32_t>(it->second, 1, 10000);
        if (rate_limit) {
            network.message_rate_limit = *rate_limit;
        } else {
            errors.emplace_back(
                ConfigValidationError::OUT_OF_RANGE,
                "network", "message_rate_limit",
                "Message rate limit must be between 1 and 10000",
                it->second,
                "1-10000"
            );
        }
    }
    
    // Validate max_message_size
    if (auto it = data.find("max_message_size"); it != data.end()) {
        auto msg_size = parse_numeric<uint32_t>(it->second, 64, 65536);
        if (msg_size) {
            network.max_message_size = *msg_size;
        } else {
            errors.emplace_back(
                ConfigValidationError::OUT_OF_RANGE,
                "network", "max_message_size",
                "Max message size must be between 64 and 65536 bytes",
                it->second,
                "64-65536"
            );
        }
    }
    
    // Validate boolean flags
    if (auto it = data.find("enable_compression"); it != data.end()) {
        auto compression = parse_boolean(it->second);
        if (compression) {
            network.enable_compression = *compression;
        } else {
            errors.emplace_back(
                ConfigValidationError::INVALID_FORMAT,
                "network", "enable_compression",
                "Must be true or false",
                it->second,
                "true/false"
            );
        }
    }
    
    if (auto it = data.find("enable_encryption"); it != data.end()) {
        auto encryption = parse_boolean(it->second);
        if (encryption) {
            network.enable_encryption = *encryption;
        } else {
            errors.emplace_back(
                ConfigValidationError::INVALID_FORMAT,
                "network", "enable_encryption",
                "Must be true or false",
                it->second,
                "true/false"
            );
        }
    }
    
    if (!errors.empty()) {
        return error<CompleteServerConfig::Network>(std::move(errors));
    }
    
    return ok(std::move(network));
}

Result<CompleteServerConfig::World, std::vector<ValidationErrorDetail>>
ConfigValidator::validate_world_section(const std::map<std::string, std::string>& data) {
    CompleteServerConfig::World world;
    world = CompleteServerConfig{}.world; // Load defaults
    
    std::vector<ValidationErrorDetail> errors;
    
    // Validate width
    if (auto it = data.find("width"); it != data.end()) {
        auto width = parse_numeric<float>(it->second, 100.0f, 10000.0f);
        if (width) {
            world.width = *width;
        } else {
            errors.emplace_back(
                ConfigValidationError::OUT_OF_RANGE,
                "world", "width",
                "World width must be between 100 and 10000",
                it->second,
                "100.0-10000.0"
            );
        }
    }
    
    // Validate height
    if (auto it = data.find("height"); it != data.end()) {
        auto height = parse_numeric<float>(it->second, 100.0f, 10000.0f);
        if (height) {
            world.height = *height;
        } else {
            errors.emplace_back(
                ConfigValidationError::OUT_OF_RANGE,
                "world", "height",
                "World height must be between 100 and 10000",
                it->second,
                "100.0-10000.0"
            );
        }
    }
    
    // Validate pellet_count
    if (auto it = data.find("pellet_count"); it != data.end()) {
        auto pellet_count = parse_numeric<uint32_t>(it->second, 10, 10000);
        if (pellet_count) {
            world.pellet_count = *pellet_count;
        } else {
            errors.emplace_back(
                ConfigValidationError::OUT_OF_RANGE,
                "world", "pellet_count",
                "Pellet count must be between 10 and 10000",
                it->second,
                "10-10000"
            );
        }
    }
    
    // Validate other world parameters with similar pattern...
    // (Abbreviated for brevity, but would include all world parameters)
    
    if (!errors.empty()) {
        return error<CompleteServerConfig::World>(std::move(errors));
    }
    
    return ok(std::move(world));
}

// Additional validation methods would follow the same pattern...
// (Abbreviated for brevity)

Result<CompleteServerConfig::Spatial, std::vector<ValidationErrorDetail>>
ConfigValidator::validate_spatial_section(const std::map<std::string, std::string>& data) {
    CompleteServerConfig::Spatial spatial;
    spatial = CompleteServerConfig{}.spatial; // Load defaults
    std::vector<ValidationErrorDetail> errors;
    // Implementation similar to network validation...
    return ok(std::move(spatial));
}

Result<CompleteServerConfig::AOI, std::vector<ValidationErrorDetail>>
ConfigValidator::validate_aoi_section(const std::map<std::string, std::string>& data) {
    CompleteServerConfig::AOI aoi;
    aoi = CompleteServerConfig{}.aoi; // Load defaults
    std::vector<ValidationErrorDetail> errors;
    // Implementation similar to network validation...
    return ok(std::move(aoi));
}

Result<CompleteServerConfig::GameTick, std::vector<ValidationErrorDetail>>
ConfigValidator::validate_game_tick_section(const std::map<std::string, std::string>& data) {
    CompleteServerConfig::GameTick game_tick;
    game_tick = CompleteServerConfig{}.game_tick; // Load defaults
    std::vector<ValidationErrorDetail> errors;
    // Implementation similar to network validation...
    return ok(std::move(game_tick));
}

Result<CompleteServerConfig::Security, std::vector<ValidationErrorDetail>>
ConfigValidator::validate_security_section(const std::map<std::string, std::string>& data) {
    CompleteServerConfig::Security security;
    security = CompleteServerConfig{}.security; // Load defaults
    std::vector<ValidationErrorDetail> errors;
    // Implementation similar to network validation...
    return ok(std::move(security));
}

Result<CompleteServerConfig::Logging, std::vector<ValidationErrorDetail>>
ConfigValidator::validate_logging_section(const std::map<std::string, std::string>& data) {
    CompleteServerConfig::Logging logging;
    logging = CompleteServerConfig{}.logging; // Load defaults
    std::vector<ValidationErrorDetail> errors;
    // Implementation similar to network validation...
    return ok(std::move(logging));
}

Result<CompleteServerConfig::Performance, std::vector<ValidationErrorDetail>>
ConfigValidator::validate_performance_section(const std::map<std::string, std::string>& data) {
    CompleteServerConfig::Performance performance;
    performance = CompleteServerConfig{}.performance; // Load defaults
    std::vector<ValidationErrorDetail> errors;
    // Implementation similar to network validation...
    return ok(std::move(performance));
}

Result<CompleteServerConfig::Development, std::vector<ValidationErrorDetail>>
ConfigValidator::validate_development_section(const std::map<std::string, std::string>& data) {
    CompleteServerConfig::Development development;
    development = CompleteServerConfig{}.development; // Load defaults
    std::vector<ValidationErrorDetail> errors;
    // Implementation similar to network validation...
    return ok(std::move(development));
}

// Helper methods

template<typename T>
std::optional<T> ConfigValidator::parse_numeric(const std::string& value, T min_val, T max_val) {
    if (value.empty()) return std::nullopt;
    
    try {
        if constexpr (std::is_integral_v<T>) {
            long long parsed = std::stoll(value);
            if (parsed < static_cast<long long>(min_val) || parsed > static_cast<long long>(max_val)) {
                return std::nullopt;
            }
            return static_cast<T>(parsed);
        } else {
            double parsed = std::stod(value);
            if (parsed < static_cast<double>(min_val) || parsed > static_cast<double>(max_val)) {
                return std::nullopt;
            }
            return static_cast<T>(parsed);
        }
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

// Explicit template instantiations
template std::optional<uint16_t> ConfigValidator::parse_numeric<uint16_t>(const std::string&, uint16_t, uint16_t);
template std::optional<uint32_t> ConfigValidator::parse_numeric<uint32_t>(const std::string&, uint32_t, uint32_t);
template std::optional<float> ConfigValidator::parse_numeric<float>(const std::string&, float, float);

std::optional<bool> ConfigValidator::parse_boolean(const std::string& value) {
    std::string lower = value;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    
    if (lower == "true" || lower == "1" || lower == "yes" || lower == "on") {
        return true;
    } else if (lower == "false" || lower == "0" || lower == "no" || lower == "off") {
        return false;
    }
    
    return std::nullopt;
}

std::vector<std::string> ConfigValidator::parse_string_list(const std::string& value) {
    std::vector<std::string> result;
    std::stringstream ss(value);
    std::string item;
    
    while (std::getline(ss, item, ',')) {
        // Trim whitespace
        item.erase(0, item.find_first_not_of(" \t"));
        item.erase(item.find_last_not_of(" \t") + 1);
        
        if (!item.empty()) {
            result.push_back(item);
        }
    }
    
    return result;
}

bool ConfigValidator::is_valid_ip_address(const std::string& ip) {
    std::regex ip_regex(R"(^(\d{1,3}\.){3}\d{1,3}$)");
    if (!std::regex_match(ip, ip_regex)) {
        return false;
    }
    
    // Check each octet is 0-255
    std::stringstream ss(ip);
    std::string octet;
    while (std::getline(ss, octet, '.')) {
        int val = std::stoi(octet);
        if (val < 0 || val > 255) {
            return false;
        }
    }
    
    return true;
}

bool ConfigValidator::is_valid_log_level(const std::string& level) {
    return level == "DEBUG" || level == "INFO" || level == "WARN" || level == "ERROR" || level == "FATAL";
}

template<typename T>
T ConfigValidator::get_value_or_default(const std::map<std::string, std::string>& data,
                                      const std::string& key, const T& default_value) {
    auto it = data.find(key);
    if (it == data.end()) {
        return default_value;
    }
    
    if constexpr (std::is_same_v<T, std::string>) {
        return it->second;
    } else if constexpr (std::is_same_v<T, bool>) {
        auto parsed = parse_boolean(it->second);
        return parsed ? *parsed : default_value;
    } else if constexpr (std::is_arithmetic_v<T>) {
        auto parsed = parse_numeric<T>(it->second, std::numeric_limits<T>::min(), std::numeric_limits<T>::max());
        return parsed ? *parsed : default_value;
    }
    
    return default_value;
}

void ConfigValidator::validate_all_sections(const RawConfigData& raw_data, 
                                           CompleteServerConfig& config,
                                           std::vector<ValidationErrorDetail>& all_errors) {
    validate_section_and_update(validate_network_section(raw_data.network), config.network, all_errors);
    validate_section_and_update(validate_world_section(raw_data.world), config.world, all_errors);
    validate_section_and_update(validate_spatial_section(raw_data.spatial), config.spatial, all_errors);
    validate_section_and_update(validate_aoi_section(raw_data.aoi), config.aoi, all_errors);
    validate_section_and_update(validate_game_tick_section(raw_data.game_tick), config.game_tick, all_errors);
    validate_section_and_update(validate_security_section(raw_data.security), config.security, all_errors);
    validate_section_and_update(validate_logging_section(raw_data.logging), config.logging, all_errors);
    validate_section_and_update(validate_performance_section(raw_data.performance), config.performance, all_errors);
    validate_section_and_update(validate_development_section(raw_data.development), config.development, all_errors);
}

template<typename T>
void ConfigValidator::validate_section_and_update(const Result<T, std::vector<ValidationErrorDetail>>& result,
                                                  T& config_section,
                                                  std::vector<ValidationErrorDetail>& all_errors) {
    if (result.is_ok()) {
        config_section = result.value();
    } else {
        const auto& errors = result.error();
        all_errors.insert(all_errors.end(), errors.begin(), errors.end());
    }
}

void ConfigValidator::validate_configuration_consistency(const CompleteServerConfig& config,
                                                        std::vector<ValidationErrorDetail>& all_errors) {
    auto consistency_result = check_consistency(config);
    if (consistency_result.is_error()) {
        const auto& errors = consistency_result.error();
        all_errors.insert(all_errors.end(), errors.begin(), errors.end());
    }
}

void CompleteServerConfig::load_network_defaults() {
    network.bind_address = "0.0.0.0";
    network.port = 8080;
    network.max_connections = 1000;
    network.connection_timeout = 30000;
    network.message_rate_limit = 100;
    network.max_message_size = 1024;
    network.enable_compression = false;
    network.enable_encryption = false;
}

void CompleteServerConfig::load_world_defaults() {
    world.width = 2000.0f;
    world.height = 2000.0f;
    world.pellet_count = 500;
    world.pellet_radius = 5.0f;
    world.pellet_mass = 1.0f;
    world.player_start_radius = 10.0f;
    world.player_start_mass = 100.0f;
    world.player_max_speed = 200.0f;
    world.mass_to_radius_ratio = 0.1f;
    world.speed_decay_factor = 0.8f;
}

void CompleteServerConfig::load_spatial_defaults() {
    spatial.cell_size = 100.0f;
    spatial.max_entities_per_cell = 50;
    spatial.enable_optimization = true;
    spatial.query_radius = 200.0f;
}

void CompleteServerConfig::load_aoi_defaults() {
    aoi.aoi_radius = 300.0f;
    aoi.max_entities_in_aoi = 200;
    aoi.update_frequency = 20;
    aoi.enable_delta_updates = true;
    aoi.enable_prediction = false;
}

void CompleteServerConfig::load_game_tick_defaults() {
    game_tick.tick_rate = 20;
    game_tick.max_inputs_per_tick = 1000;
    game_tick.max_input_age = 200;
    game_tick.enable_input_validation = true;
    game_tick.enable_tick_stats = true;
    game_tick.max_movement_speed = 500.0f;
    game_tick.input_buffer_size = 10000;
}

void CompleteServerConfig::load_security_defaults() {
    security.enable_rate_limiting = true;
    security.enable_input_validation = true;
    security.enable_anti_cheat = true;
    security.max_players_per_ip = 5;
    security.ban_duration = 3600;
    security.banned_ips.clear();
    security.admin_ips.clear();
}

void CompleteServerConfig::load_logging_defaults() {
    logging.log_level = "INFO";
    logging.log_file = "";
    logging.enable_console_log = true;
    logging.enable_file_log = false;
    logging.max_log_file_size = 10485760;
    logging.max_log_files = 5;
    logging.log_player_actions = false;
    logging.log_network_events = false;
}

void CompleteServerConfig::load_performance_defaults() {
    performance.worker_threads = std::thread::hardware_concurrency();
    performance.enable_multithreading = true;
    performance.memory_pool_size = 67108864;
    performance.enable_memory_pool = true;
    performance.gc_interval = 60;
    performance.enable_profiling = false;
}

void CompleteServerConfig::load_development_defaults() {
    development.enable_debug_mode = false;
    development.enable_metrics = false;
    development.metrics_endpoint = "";
    development.enable_admin_api = false;
    development.admin_port = 8081;
    development.enable_hot_reload = false;
}

} // namespace agar