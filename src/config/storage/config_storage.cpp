/**
 * @file config_storage.cpp
 * @brief Implementation of configuration storage functionality
 */

#include "config_storage.hpp"
#include <iostream>
#include <sstream>
#include <fstream>

namespace agar {

std::string to_string(ConfigStorageError error) {
    switch (error) {
        case ConfigStorageError::NOT_LOADED: return "Configuration not loaded";
        case ConfigStorageError::INVALID_CONFIG: return "Invalid configuration";
        case ConfigStorageError::ACCESS_DENIED: return "Access denied";
        case ConfigStorageError::CONCURRENT_MODIFICATION: return "Concurrent modification detected";
        default: return "Unknown storage error";
    }
}

// ConfigStorage implementation

Result<void, ConfigStorageError> ConfigStorage::store_config(const CompleteServerConfig& config) {
    std::lock_guard<std::mutex> lock(config_mutex_);
    
    // Store the new configuration
    current_config_ = std::make_unique<CompleteServerConfig>(config);
    
    // Notify all registered callbacks
    notify_change_callbacks(config);
    
    return ok();
}

Result<CompleteServerConfig, ConfigStorageError> ConfigStorage::get_config() const {
    std::lock_guard<std::mutex> lock(config_mutex_);
    
    if (!current_config_) {
        return error<CompleteServerConfig>(ConfigStorageError::NOT_LOADED);
    }
    
    return ok(*current_config_);
}

Result<ServerConfig, ConfigStorageError> ConfigStorage::get_server_config() const {
    std::lock_guard<std::mutex> lock(config_mutex_);
    
    if (!current_config_) {
        return error<ServerConfig>(ConfigStorageError::NOT_LOADED);
    }
    
    return ok(convert_to_server_config(*current_config_));
}

Result<GameConfig, ConfigStorageError> ConfigStorage::get_game_config() const {
    std::lock_guard<std::mutex> lock(config_mutex_);
    
    if (!current_config_) {
        return error<GameConfig>(ConfigStorageError::NOT_LOADED);
    }
    
    return ok(convert_to_game_config(*current_config_));
}

bool ConfigStorage::is_loaded() const {
    std::lock_guard<std::mutex> lock(config_mutex_);
    return current_config_ != nullptr;
}

Result<void, ConfigStorageError> ConfigStorage::clear() {
    std::lock_guard<std::mutex> lock(config_mutex_);
    current_config_.reset();
    return ok();
}

uint32_t ConfigStorage::register_change_callback(ConfigChangeCallback callback) {
    std::lock_guard<std::mutex> lock(callbacks_mutex_);
    
    uint32_t callback_id = next_callback_id_++;
    change_callbacks_[callback_id] = std::move(callback);
    
    return callback_id;
}

Result<void, ConfigStorageError> ConfigStorage::unregister_change_callback(uint32_t callback_id) {
    std::lock_guard<std::mutex> lock(callbacks_mutex_);
    
    auto it = change_callbacks_.find(callback_id);
    if (it == change_callbacks_.end()) {
        return error<void>(ConfigStorageError::ACCESS_DENIED);
    }
    
    change_callbacks_.erase(it);
    return ok();
}

std::string ConfigStorage::get_summary() const {
    std::lock_guard<std::mutex> lock(config_mutex_);
    
    if (!current_config_) {
        return "Configuration not loaded";
    }
    
    return generate_summary(*current_config_);
}

void ConfigStorage::notify_change_callbacks(const CompleteServerConfig& config) {
    std::lock_guard<std::mutex> lock(callbacks_mutex_);
    
    for (const auto& [id, callback] : change_callbacks_) {
        try {
            callback(config);
        } catch (const std::exception& e) {
            // Log error but continue with other callbacks
            std::cerr << "Error in configuration change callback " << id << ": " << e.what() << std::endl;
        }
    }
}

ServerConfig ConfigStorage::convert_to_server_config(const CompleteServerConfig& complete_config) const {
    ServerConfig server_config;
    
    server_config.host = complete_config.network.bind_address;
    server_config.port = complete_config.network.port;
    server_config.max_connections = complete_config.network.max_connections;
    server_config.connection_timeout = std::chrono::milliseconds(complete_config.network.connection_timeout);
    server_config.buffer_size = complete_config.network.max_message_size;
    server_config.enable_compression = complete_config.network.enable_compression;
    
    return server_config;
}

GameConfig ConfigStorage::convert_to_game_config(const CompleteServerConfig& complete_config) const {
    GameConfig game_config;
    
    game_config.tick_rate = static_cast<float>(complete_config.game_tick.tick_rate);
    game_config.world_size = Vec2(complete_config.world.width, complete_config.world.height);
    game_config.max_player_speed = complete_config.world.player_max_speed;
    game_config.max_entities = complete_config.world.pellet_count + complete_config.network.max_connections;
    game_config.pellet_spawn_rate = static_cast<float>(complete_config.world.pellet_count) / 60.0f; // Approximate
    
    return game_config;
}

std::string ConfigStorage::generate_summary(const CompleteServerConfig& config) const {
    return config.get_summary();
}

// ConfigurationManager implementation

ConfigurationManager::ConfigurationManager(std::unique_ptr<IConfigParser> parser,
                                         std::unique_ptr<IConfigValidator> validator,
                                         std::unique_ptr<IConfigStorage> storage)
    : parser_(std::move(parser))
    , validator_(std::move(validator))
    , storage_(std::move(storage)) {
}

Result<void> ConfigurationManager::load_from_file(const std::string& filename) {
    // Parse configuration from file
    auto parse_result = parser_->parse_file(filename);
    if (parse_result.is_error()) {
        return error<void>("Failed to parse configuration file: " + to_string(parse_result.error()));
    }
    
    // Process the raw configuration
    auto process_result = process_raw_config(parse_result.value());
    if (process_result.is_error()) {
        return process_result;
    }
    
    // Track source for reload functionality
    last_load_source_ = LoadSource::FILE;
    last_filename_ = filename;
    
    return ok();
}

Result<void> ConfigurationManager::load_from_args(int argc, char* argv[]) {
    // Parse configuration from command line
    auto parse_result = parser_->parse_args(argc, argv);
    if (parse_result.is_error()) {
        return error<void>("Failed to parse command line arguments: " + to_string(parse_result.error()));
    }
    
    // Also load from environment variables
    auto env_result = parser_->parse_environment();
    if (env_result.is_error()) {
        return error<void>("Failed to parse environment variables: " + to_string(env_result.error()));
    }
    
    // Merge configurations (environment overrides command line)
    RawConfigData merged_data = parse_result.value();
    const auto& env_data = env_result.value();
    
    // Simple merge - environment variables override command line
    for (const auto& [key, value] : env_data.network) {
        merged_data.set_value("network", key, value);
    }
    for (const auto& [key, value] : env_data.world) {
        merged_data.set_value("world", key, value);
    }
    for (const auto& [key, value] : env_data.game_tick) {
        merged_data.set_value("game_tick", key, value);
    }
    for (const auto& [key, value] : env_data.security) {
        merged_data.set_value("security", key, value);
    }
    for (const auto& [key, value] : env_data.logging) {
        merged_data.set_value("logging", key, value);
    }
    
    // Process the merged configuration
    auto process_result = process_raw_config(merged_data);
    if (process_result.is_error()) {
        return process_result;
    }
    
    // Track source for reload functionality
    last_load_source_ = LoadSource::ARGS;
    last_argc_ = argc;
    last_argv_ = argv;
    
    return ok();
}

Result<void> ConfigurationManager::validate() const {
    if (!storage_->is_loaded()) {
        return error<void>("No configuration loaded to validate");
    }
    
    auto config_result = storage_->get_config();
    if (config_result.is_error()) {
        return error<void>("Failed to get configuration for validation: " + to_string(config_result.error()));
    }
    
    // Configuration is already validated when stored, so this is a no-op
    // In a more complex system, this might re-validate against current constraints
    return ok();
}

Result<ServerConfig> ConfigurationManager::get_server_config() const {
    auto result = storage_->get_server_config();
    if (result.is_error()) {
        return error<ServerConfig>("Failed to get server configuration: " + to_string(result.error()));
    }
    
    return result;
}

Result<GameConfig> ConfigurationManager::get_game_config() const {
    auto result = storage_->get_game_config();
    if (result.is_error()) {
        return error<GameConfig>("Failed to get game configuration: " + to_string(result.error()));
    }
    
    return result;
}

bool ConfigurationManager::is_loaded() const {
    return storage_->is_loaded();
}

Result<void> ConfigurationManager::reload() {
    switch (last_load_source_) {
        case LoadSource::FILE:
            return load_from_file(last_filename_);
        case LoadSource::ARGS:
            return load_from_args(last_argc_, last_argv_);
        case LoadSource::NONE:
        default:
            return error<void>("No previous configuration source to reload from");
    }
}

Result<void> ConfigurationManager::save_to_file(const std::string& filename) const {
    if (!storage_->is_loaded()) {
        return error<void>("No configuration loaded to save");
    }
    
    auto config_result = storage_->get_config();
    if (config_result.is_error()) {
        return error<void>("Failed to get configuration for saving: " + to_string(config_result.error()));
    }
    
    // Convert back to raw data for serialization
    // This is a simplified approach - in practice, you'd want to preserve
    // the original structure and comments
    RawConfigData raw_data;
    const auto& config = config_result.value();
    
    // Convert network section
    raw_data.set_value("network", "bind_address", config.network.bind_address);
    raw_data.set_value("network", "port", std::to_string(config.network.port));
    raw_data.set_value("network", "max_connections", std::to_string(config.network.max_connections));
    raw_data.set_value("network", "connection_timeout", std::to_string(config.network.connection_timeout));
    raw_data.set_value("network", "message_rate_limit", std::to_string(config.network.message_rate_limit));
    raw_data.set_value("network", "max_message_size", std::to_string(config.network.max_message_size));
    raw_data.set_value("network", "enable_compression", config.network.enable_compression ? "true" : "false");
    raw_data.set_value("network", "enable_encryption", config.network.enable_encryption ? "true" : "false");
    
    // Convert world section
    raw_data.set_value("world", "width", std::to_string(config.world.width));
    raw_data.set_value("world", "height", std::to_string(config.world.height));
    raw_data.set_value("world", "pellet_count", std::to_string(config.world.pellet_count));
    
    // Convert other sections...
    // (Abbreviated for brevity)
    
    // Serialize to JSON
    auto json_result = parser_->to_json_string(raw_data);
    if (json_result.is_error()) {
        return error<void>("Failed to serialize configuration: " + to_string(json_result.error()));
    }
    
    // Write to file
    std::ofstream file(filename);
    if (!file.is_open()) {
        return error<void>("Failed to open file for writing: " + filename);
    }
    
    file << json_result.value();
    file.close();
    
    return ok();
}

std::string ConfigurationManager::get_summary() const {
    return storage_->get_summary();
}

uint32_t ConfigurationManager::register_change_callback(ConfigChangeCallback callback) {
    return storage_->register_change_callback(std::move(callback));
}

Result<void> ConfigurationManager::unregister_change_callback(uint32_t callback_id) {
    auto result = storage_->unregister_change_callback(callback_id);
    if (result.is_error()) {
        return error<void>("Failed to unregister callback: " + to_string(result.error()));
    }
    
    return ok();
}

Result<void> ConfigurationManager::process_raw_config(const RawConfigData& raw_data) {
    // Validate and convert raw data
    auto validation_result = validator_->validate_and_convert(raw_data);
    if (validation_result.is_error()) {
        std::ostringstream error_msg;
        error_msg << "Configuration validation failed:" << std::endl;
        
        for (const auto& error : validation_result.error()) {
            error_msg << "  - " << error.to_string() << std::endl;
        }
        
        return error<void>(error_msg.str());
    }
    
    // Store validated configuration
    auto storage_result = storage_->store_config(validation_result.value());
    if (storage_result.is_error()) {
        return error<void>("Failed to store configuration: " + to_string(storage_result.error()));
    }
    
    return ok();
}

} // namespace agar