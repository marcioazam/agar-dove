/**
 * @file config_parser.cpp
 * @brief Implementation of configuration parsing functionality
 */

#include "config_parser.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <regex>

namespace agar {

// Forward declarations for private methods
class ConfigParser;

std::string to_string(ConfigParseError error) {
    switch (error) {
        case ConfigParseError::FILE_NOT_FOUND: return "File not found";
        case ConfigParseError::FILE_READ_ERROR: return "File read error";
        case ConfigParseError::INVALID_JSON: return "Invalid JSON format";
        case ConfigParseError::INVALID_ARGUMENT: return "Invalid command line argument";
        case ConfigParseError::MISSING_VALUE: return "Missing required value";
        case ConfigParseError::INVALID_FORMAT: return "Invalid format";
        default: return "Unknown error";
    }
}

// RawConfigData implementation

bool RawConfigData::is_empty() const {
    return network.empty() && world.empty() && spatial.empty() && aoi.empty() &&
           game_tick.empty() && security.empty() && logging.empty() && 
           performance.empty() && development.empty();
}

std::optional<std::string> RawConfigData::get_value(const std::string& section, const std::string& key) const {
    const std::map<std::string, std::string>* section_data = nullptr;
    
    if (section == "network") section_data = &network;
    else if (section == "world") section_data = &world;
    else if (section == "spatial") section_data = &spatial;
    else if (section == "aoi") section_data = &aoi;
    else if (section == "game_tick") section_data = &game_tick;
    else if (section == "security") section_data = &security;
    else if (section == "logging") section_data = &logging;
    else if (section == "performance") section_data = &performance;
    else if (section == "development") section_data = &development;
    
    if (section_data) {
        auto it = section_data->find(key);
        if (it != section_data->end()) {
            return it->second;
        }
    }
    
    return std::nullopt;
}

void RawConfigData::set_value(const std::string& section, const std::string& key, const std::string& value) {
    std::map<std::string, std::string>* section_data = nullptr;
    
    if (section == "network") section_data = &network;
    else if (section == "world") section_data = &world;
    else if (section == "spatial") section_data = &spatial;
    else if (section == "aoi") section_data = &aoi;
    else if (section == "game_tick") section_data = &game_tick;
    else if (section == "security") section_data = &security;
    else if (section == "logging") section_data = &logging;
    else if (section == "performance") section_data = &performance;
    else if (section == "development") section_data = &development;
    
    if (section_data) {
        (*section_data)[key] = value;
    }
}

// ConfigParser implementation

Result<RawConfigData, ConfigParseError> ConfigParser::parse_file(const std::string& filename) {
    if (!validate_file_path(filename, false)) {
        return error<RawConfigData>(ConfigParseError::FILE_NOT_FOUND);
    }
    
    std::ifstream file(filename);
    if (!file.is_open()) {
        return error<RawConfigData>(ConfigParseError::FILE_READ_ERROR);
    }
    
    std::string json_content((std::istreambuf_iterator<char>(file)),
                            std::istreambuf_iterator<char>());
    file.close();
    
    return parse_json_string(json_content);
}

Result<RawConfigData, ConfigParseError> ConfigParser::parse_args(int argc, char* argv[]) {
    RawConfigData data;
    
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        std::string value;
        
        // Handle help and template requests
        if (arg == "--help" || arg == "-h") {
            print_help();
            continue;
        }
        if (arg == "--template") {
            print_config_template();
            continue;
        }
        
        // Get value for arguments that need one
        if (i + 1 < argc && argv[i + 1][0] != '-') {
            value = argv[i + 1];
        }
        
        if (parse_single_argument(arg, value, data)) {
            if (!value.empty()) ++i; // Skip value argument
        } else {
            return error<RawConfigData>(ConfigParseError::INVALID_ARGUMENT);
        }
    }
    
    return ok(std::move(data));
}

Result<RawConfigData, ConfigParseError> ConfigParser::parse_environment() {
    RawConfigData data;
    
    // Network environment variables
    auto bind_addr = get_env_var("AGAR_BIND_ADDRESS");
    if (!bind_addr.empty()) data.set_value("network", "bind_address", bind_addr);
    
    auto port = get_env_var("AGAR_PORT");
    if (!port.empty()) data.set_value("network", "port", port);
    
    auto max_conn = get_env_var("AGAR_MAX_CONNECTIONS");
    if (!max_conn.empty()) data.set_value("network", "max_connections", max_conn);
    
    // World environment variables
    auto world_width = get_env_var("AGAR_WORLD_WIDTH");
    if (!world_width.empty()) data.set_value("world", "width", world_width);
    
    auto world_height = get_env_var("AGAR_WORLD_HEIGHT");
    if (!world_height.empty()) data.set_value("world", "height", world_height);
    
    auto pellet_count = get_env_var("AGAR_PELLET_COUNT");
    if (!pellet_count.empty()) data.set_value("world", "pellet_count", pellet_count);
    
    // Game tick environment variables
    auto tick_rate = get_env_var("AGAR_TICK_RATE");
    if (!tick_rate.empty()) data.set_value("game_tick", "tick_rate", tick_rate);
    
    // Security environment variables
    auto enable_anti_cheat = get_env_var("AGAR_ENABLE_ANTICHEAT");
    if (!enable_anti_cheat.empty()) data.set_value("security", "enable_anti_cheat", enable_anti_cheat);
    
    // Logging environment variables
    auto log_level = get_env_var("AGAR_LOG_LEVEL");
    if (!log_level.empty()) data.set_value("logging", "log_level", log_level);
    
    auto log_file = get_env_var("AGAR_LOG_FILE");
    if (!log_file.empty()) data.set_value("logging", "log_file", log_file);
    
    return ok(std::move(data));
}

Result<RawConfigData, ConfigParseError> ConfigParser::parse_json_string(const std::string& json_content) {
    RawConfigData data;
    
    auto result = parse_json_object(json_content, data);
    if (result.is_error()) {
        return error<RawConfigData>(result.error());
    }
    
    return ok(std::move(data));
}

Result<std::string, ConfigParseError> ConfigParser::to_json_string(const RawConfigData& data) {
    std::ostringstream json;
    json << "{" << std::endl;
    
    bool first_section = true;
    
    // Generate each section
    if (!data.network.empty()) {
        if (!first_section) json << "," << std::endl;
        json << generate_json_section("network", data.network);
        first_section = false;
    }
    
    if (!data.world.empty()) {
        if (!first_section) json << "," << std::endl;
        json << generate_json_section("world", data.world);
        first_section = false;
    }
    
    if (!data.spatial.empty()) {
        if (!first_section) json << "," << std::endl;
        json << generate_json_section("spatial", data.spatial);
        first_section = false;
    }
    
    if (!data.aoi.empty()) {
        if (!first_section) json << "," << std::endl;
        json << generate_json_section("aoi", data.aoi);
        first_section = false;
    }
    
    if (!data.game_tick.empty()) {
        if (!first_section) json << "," << std::endl;
        json << generate_json_section("game_tick", data.game_tick);
        first_section = false;
    }
    
    if (!data.security.empty()) {
        if (!first_section) json << "," << std::endl;
        json << generate_json_section("security", data.security);
        first_section = false;
    }
    
    if (!data.logging.empty()) {
        if (!first_section) json << "," << std::endl;
        json << generate_json_section("logging", data.logging);
        first_section = false;
    }
    
    if (!data.performance.empty()) {
        if (!first_section) json << "," << std::endl;
        json << generate_json_section("performance", data.performance);
        first_section = false;
    }
    
    if (!data.development.empty()) {
        if (!first_section) json << "," << std::endl;
        json << generate_json_section("development", data.development);
        first_section = false;
    }
    
    json << std::endl << "}" << std::endl;
    
    return ok(json.str());
}

void ConfigParser::print_help() {
    std::cout << "Agar-lite Server - Command Line Options" << std::endl;
    std::cout << std::endl;
    std::cout << "Usage: agar-lite-server [OPTIONS]" << std::endl;
    std::cout << std::endl;
    std::cout << "Configuration:" << std::endl;
    std::cout << "  -c, --config FILE        Load configuration from JSON file" << std::endl;
    std::cout << "      --template           Print configuration file template" << std::endl;
    std::cout << std::endl;
    std::cout << "Network Options:" << std::endl;
    std::cout << "  -p, --port PORT          Server port (default: 8080)" << std::endl;
    std::cout << "  -b, --bind ADDRESS       Bind address (default: 0.0.0.0)" << std::endl;
    std::cout << "      --max-connections N  Maximum connections (default: 1000)" << std::endl;
    std::cout << "      --rate-limit N       Message rate limit per client (default: 100)" << std::endl;
    std::cout << std::endl;
    std::cout << "World Options:" << std::endl;
    std::cout << "      --world-width N      World width (default: 2000)" << std::endl;
    std::cout << "      --world-height N     World height (default: 2000)" << std::endl;
    std::cout << "      --pellet-count N     Number of pellets (default: 500)" << std::endl;
    std::cout << std::endl;
    std::cout << "Game Options:" << std::endl;
    std::cout << "      --tick-rate N        Game tick rate in Hz (default: 20)" << std::endl;
    std::cout << "      --aoi-radius N       Area of interest radius (default: 300)" << std::endl;
    std::cout << std::endl;
    std::cout << "Security Options:" << std::endl;
    std::cout << "      --enable-anticheat   Enable anti-cheat measures" << std::endl;
    std::cout << "      --disable-anticheat  Disable anti-cheat measures" << std::endl;
    std::cout << "      --max-players-ip N   Max players per IP (default: 5)" << std::endl;
    std::cout << std::endl;
    std::cout << "Logging Options:" << std::endl;
    std::cout << "      --log-level LEVEL    Log level (DEBUG, INFO, WARN, ERROR)" << std::endl;
    std::cout << "      --log-file FILE      Log to file instead of console" << std::endl;
    std::cout << std::endl;
    std::cout << "Development Options:" << std::endl;
    std::cout << "      --debug              Enable debug mode" << std::endl;
    std::cout << "      --metrics            Enable metrics collection" << std::endl;
    std::cout << "      --admin-api          Enable admin API" << std::endl;
    std::cout << std::endl;
    std::cout << "Other Options:" << std::endl;
    std::cout << "  -h, --help               Show this help message" << std::endl;
}

void ConfigParser::print_config_template() {
    std::cout << "# Agar-lite Server Configuration Template" << std::endl;
    std::cout << "# Save this as config.json and modify as needed" << std::endl;
    std::cout << std::endl;
    std::cout << "{" << std::endl;
    std::cout << "  \"network\": {" << std::endl;
    std::cout << "    \"bind_address\": \"0.0.0.0\"," << std::endl;
    std::cout << "    \"port\": 8080," << std::endl;
    std::cout << "    \"max_connections\": 1000," << std::endl;
    std::cout << "    \"message_rate_limit\": 100" << std::endl;
    std::cout << "  }," << std::endl;
    std::cout << "  \"world\": {" << std::endl;
    std::cout << "    \"width\": 2000.0," << std::endl;
    std::cout << "    \"height\": 2000.0," << std::endl;
    std::cout << "    \"pellet_count\": 500" << std::endl;
    std::cout << "  }," << std::endl;
    std::cout << "  \"game_tick\": {" << std::endl;
    std::cout << "    \"tick_rate\": 20" << std::endl;
    std::cout << "  }," << std::endl;
    std::cout << "  \"security\": {" << std::endl;
    std::cout << "    \"enable_anti_cheat\": true" << std::endl;
    std::cout << "  }," << std::endl;
    std::cout << "  \"logging\": {" << std::endl;
    std::cout << "    \"log_level\": \"INFO\"" << std::endl;
    std::cout << "  }" << std::endl;
    std::cout << "}" << std::endl;
}

// Private helper methods

bool ConfigParser::parse_single_argument(const std::string& arg, const std::string& value, RawConfigData& data) {
    if (arg == "-p" || arg == "--port") {
        if (value.empty()) return false;
        data.set_value("network", "port", value);
        return true;
    }
    
    if (arg == "-b" || arg == "--bind") {
        if (value.empty()) return false;
        data.set_value("network", "bind_address", value);
        return true;
    }
    
    if (arg == "--max-connections") {
        if (value.empty()) return false;
        data.set_value("network", "max_connections", value);
        return true;
    }
    
    if (arg == "--rate-limit") {
        if (value.empty()) return false;
        data.set_value("network", "message_rate_limit", value);
        return true;
    }
    
    if (arg == "--world-width") {
        if (value.empty()) return false;
        data.set_value("world", "width", value);
        return true;
    }
    
    if (arg == "--world-height") {
        if (value.empty()) return false;
        data.set_value("world", "height", value);
        return true;
    }
    
    if (arg == "--pellet-count") {
        if (value.empty()) return false;
        data.set_value("world", "pellet_count", value);
        return true;
    }
    
    if (arg == "--tick-rate") {
        if (value.empty()) return false;
        data.set_value("game_tick", "tick_rate", value);
        return true;
    }
    
    if (arg == "--aoi-radius") {
        if (value.empty()) return false;
        data.set_value("aoi", "aoi_radius", value);
        return true;
    }
    
    if (arg == "--enable-anticheat") {
        data.set_value("security", "enable_anti_cheat", "true");
        return true;
    }
    
    if (arg == "--disable-anticheat") {
        data.set_value("security", "enable_anti_cheat", "false");
        return true;
    }
    
    if (arg == "--max-players-ip") {
        if (value.empty()) return false;
        data.set_value("security", "max_players_per_ip", value);
        return true;
    }
    
    if (arg == "--log-level") {
        if (value.empty()) return false;
        data.set_value("logging", "log_level", value);
        return true;
    }
    
    if (arg == "--log-file") {
        if (value.empty()) return false;
        data.set_value("logging", "log_file", value);
        return true;
    }
    
    if (arg == "--debug") {
        data.set_value("development", "enable_debug_mode", "true");
        return true;
    }
    
    if (arg == "--metrics") {
        data.set_value("development", "enable_metrics", "true");
        return true;
    }
    
    if (arg == "--admin-api") {
        data.set_value("development", "enable_admin_api", "true");
        return true;
    }
    
    return false;
}

Result<void, ConfigParseError> ConfigParser::parse_json_object(const std::string& json_content, RawConfigData& data) {
    // Simple JSON parsing implementation
    // In production, use a proper JSON library like nlohmann/json
    
    // For now, implement basic parsing for the most common cases
    // This is a simplified parser for demonstration purposes
    
    std::istringstream stream(json_content);
    std::string line;
    std::string current_section;
    
    while (std::getline(stream, line)) {
        // Remove whitespace
        line.erase(0, line.find_first_not_of(" \t"));
        line.erase(line.find_last_not_of(" \t") + 1);
        
        // Skip empty lines and comments
        if (line.empty() || line[0] == '#') continue;
        
        // Check for section start
        if (line.find("\"network\"") != std::string::npos) {
            current_section = "network";
            continue;
        }
        if (line.find("\"world\"") != std::string::npos) {
            current_section = "world";
            continue;
        }
        if (line.find("\"spatial\"") != std::string::npos) {
            current_section = "spatial";
            continue;
        }
        if (line.find("\"aoi\"") != std::string::npos) {
            current_section = "aoi";
            continue;
        }
        if (line.find("\"game_tick\"") != std::string::npos) {
            current_section = "game_tick";
            continue;
        }
        if (line.find("\"security\"") != std::string::npos) {
            current_section = "security";
            continue;
        }
        if (line.find("\"logging\"") != std::string::npos) {
            current_section = "logging";
            continue;
        }
        if (line.find("\"performance\"") != std::string::npos) {
            current_section = "performance";
            continue;
        }
        if (line.find("\"development\"") != std::string::npos) {
            current_section = "development";
            continue;
        }
        
        // Parse key-value pairs
        if (!current_section.empty() && line.find(':') != std::string::npos) {
            size_t colon_pos = line.find(':');
            std::string key = line.substr(0, colon_pos);
            std::string value = line.substr(colon_pos + 1);
            
            // Clean up key and value
            key.erase(0, key.find_first_not_of(" \t\""));
            key.erase(key.find_last_not_of(" \t\",") + 1);
            
            value.erase(0, value.find_first_not_of(" \t\""));
            value.erase(value.find_last_not_of(" \t\",") + 1);
            
            if (!key.empty() && !value.empty()) {
                data.set_value(current_section, key, value);
            }
        }
    }
    
    return ok();
}

bool ConfigParser::validate_file_path(const std::string& filename, bool for_writing) {
    if (filename.empty()) return false;
    
    try {
        std::filesystem::path path(filename);
        
        if (for_writing) {
            // Check if parent directory exists and is writable
            auto parent_path = path.parent_path();
            if (!parent_path.empty() && !std::filesystem::exists(parent_path)) {
                return false;
            }
        } else {
            // Check if file exists and is readable
            if (!std::filesystem::exists(path)) {
                return false;
            }
        }
        
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

std::string ConfigParser::get_env_var(const std::string& name, const std::string& default_value) {
    const char* value = std::getenv(name.c_str());
    return value ? std::string(value) : default_value;
}

std::vector<std::string> ConfigParser::parse_string_list(const std::string& value) {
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

std::string ConfigParser::escape_json_string(const std::string& str) {
    std::string escaped;
    escaped.reserve(str.length() + 10);
    
    for (char c : str) {
        switch (c) {
            case '"': escaped += "\\\""; break;
            case '\\': escaped += "\\\\"; break;
            case '\n': escaped += "\\n"; break;
            case '\r': escaped += "\\r"; break;
            case '\t': escaped += "\\t"; break;
            default: escaped += c; break;
        }
    }
    
    return escaped;
}

std::string ConfigParser::generate_json_section(const std::string& section_name, 
                                              const std::map<std::string, std::string>& section_data,
                                              int indent) {
    std::ostringstream json;
    std::string indent_str(indent, ' ');
    
    json << indent_str << "\"" << section_name << "\": {" << std::endl;
    
    bool first_item = true;
    for (const auto& [key, value] : section_data) {
        if (!first_item) {
            json << "," << std::endl;
        }
        
        json << indent_str << "  \"" << key << "\": ";
        
        // Try to determine if value should be quoted
        if (value == "true" || value == "false" || 
            (value.find_first_not_of("0123456789.-") == std::string::npos && !value.empty())) {
            json << value;
        } else {
            json << "\"" << escape_json_string(value) << "\"";
        }
        
        first_item = false;
    }
    
    json << std::endl << indent_str << "}";
    
    return json.str();
}

} // namespace agar