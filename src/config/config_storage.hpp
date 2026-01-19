/**
 * @file config_storage.hpp
 * @brief Configuration storage interface and implementation
 * 
 * Handles storage and access to validated configuration data with
 * thread-safe operations and change notification support.
 */

#pragma once

#include "agar_server/result.hpp"
#include "agar_server/data_types.hpp"
#include "config_validator.hpp"
#include <string>
#include <functional>
#include <memory>
#include <mutex>

namespace agar {

/**
 * @brief Configuration storage errors
 */
enum class ConfigStorageError {
    NOT_LOADED,
    INVALID_CONFIG,
    ACCESS_DENIED,
    CONCURRENT_MODIFICATION
};

/**
 * @brief Convert storage error to string
 */
std::string to_string(ConfigStorageError error);

/**
 * @brief Configuration change notification callback
 */
using ConfigChangeCallback = std::function<void(const CompleteServerConfig&)>;

/**
 * @brief Interface for configuration storage operations
 * 
 * Defines the contract for storing and accessing validated configuration
 * with thread-safe operations and change notifications.
 */
class IConfigStorage {
public:
    virtual ~IConfigStorage() = default;
    
    /**
     * @brief Store validated configuration
     * @param config Validated configuration to store
     * @return Result indicating success or error
     */
    virtual Result<void, ConfigStorageError> store_config(const CompleteServerConfig& config) = 0;
    
    /**
     * @brief Get current configuration
     * @return Result containing current config or error if not loaded
     */
    virtual Result<CompleteServerConfig, ConfigStorageError> get_config() const = 0;
    
    /**
     * @brief Get server configuration subset
     * @return Result containing server config or error
     */
    virtual Result<ServerConfig, ConfigStorageError> get_server_config() const = 0;
    
    /**
     * @brief Get game configuration subset
     * @return Result containing game config or error
     */
    virtual Result<GameConfig, ConfigStorageError> get_game_config() const = 0;
    
    /**
     * @brief Check if configuration is loaded
     * @return true if configuration is available
     */
    virtual bool is_loaded() const = 0;
    
    /**
     * @brief Clear stored configuration
     * @return Result indicating success or error
     */
    virtual Result<void, ConfigStorageError> clear() = 0;
    
    /**
     * @brief Register callback for configuration changes
     * @param callback Function to call when configuration changes
     * @return Callback ID for unregistration
     */
    virtual uint32_t register_change_callback(ConfigChangeCallback callback) = 0;
    
    /**
     * @brief Unregister configuration change callback
     * @param callback_id ID returned from register_change_callback
     * @return Result indicating success or error
     */
    virtual Result<void, ConfigStorageError> unregister_change_callback(uint32_t callback_id) = 0;
    
    /**
     * @brief Get configuration summary for logging
     * @return Human-readable configuration summary
     */
    virtual std::string get_summary() const = 0;
};

/**
 * @brief Concrete implementation of configuration storage
 * 
 * Thread-safe storage for validated configuration with change notification
 * support and efficient access to configuration subsets.
 */
class ConfigStorage : public IConfigStorage {
public:
    ConfigStorage() = default;
    ~ConfigStorage() override = default;
    
    // Non-copyable, movable
    ConfigStorage(const ConfigStorage&) = delete;
    ConfigStorage& operator=(const ConfigStorage&) = delete;
    ConfigStorage(ConfigStorage&&) = default;
    ConfigStorage& operator=(ConfigStorage&&) = default;
    
    /**
     * @brief Store validated configuration
     */
    Result<void, ConfigStorageError> store_config(const CompleteServerConfig& config) override;
    
    /**
     * @brief Get current configuration
     */
    Result<CompleteServerConfig, ConfigStorageError> get_config() const override;
    
    /**
     * @brief Get server configuration subset
     */
    Result<ServerConfig, ConfigStorageError> get_server_config() const override;
    
    /**
     * @brief Get game configuration subset
     */
    Result<GameConfig, ConfigStorageError> get_game_config() const override;
    
    /**
     * @brief Check if configuration is loaded
     */
    bool is_loaded() const override;
    
    /**
     * @brief Clear stored configuration
     */
    Result<void, ConfigStorageError> clear() override;
    
    /**
     * @brief Register callback for configuration changes
     */
    uint32_t register_change_callback(ConfigChangeCallback callback) override;
    
    /**
     * @brief Unregister configuration change callback
     */
    Result<void, ConfigStorageError> unregister_change_callback(uint32_t callback_id) override;
    
    /**
     * @brief Get configuration summary for logging
     */
    std::string get_summary() const override;

private:
    mutable std::mutex config_mutex_;
    std::unique_ptr<CompleteServerConfig> current_config_;
    
    mutable std::mutex callbacks_mutex_;
    std::map<uint32_t, ConfigChangeCallback> change_callbacks_;
    uint32_t next_callback_id_ = 1;
    
    /**
     * @brief Notify all registered callbacks of configuration change
     * @param config New configuration
     */
    void notify_change_callbacks(const CompleteServerConfig& config);
    
    /**
     * @brief Convert CompleteServerConfig to ServerConfig
     * @param complete_config Source configuration
     * @return Converted ServerConfig
     */
    ServerConfig convert_to_server_config(const CompleteServerConfig& complete_config) const;
    
    /**
     * @brief Convert CompleteServerConfig to GameConfig
     * @param complete_config Source configuration
     * @return Converted GameConfig
     */
    GameConfig convert_to_game_config(const CompleteServerConfig& complete_config) const;
    
    /**
     * @brief Generate configuration summary string
     * @param config Configuration to summarize
     * @return Summary string
     */
    std::string generate_summary(const CompleteServerConfig& config) const;
};

/**
 * @brief Configuration manager that orchestrates parsing, validation, and storage
 * 
 * Implements the IConfigurationManager interface by coordinating the three
 * separate concerns: parsing, validation, and storage.
 */
class ConfigurationManager : public IConfigurationManager {
public:
    /**
     * @brief Construct with dependency injection
     * @param parser Configuration parser implementation
     * @param validator Configuration validator implementation
     * @param storage Configuration storage implementation
     */
    ConfigurationManager(std::unique_ptr<IConfigParser> parser,
                        std::unique_ptr<IConfigValidator> validator,
                        std::unique_ptr<IConfigStorage> storage);
    
    ~ConfigurationManager() override = default;
    
    // Non-copyable, movable
    ConfigurationManager(const ConfigurationManager&) = delete;
    ConfigurationManager& operator=(const ConfigurationManager&) = delete;
    ConfigurationManager(ConfigurationManager&&) = default;
    ConfigurationManager& operator=(ConfigurationManager&&) = default;
    
    /**
     * @brief Load configuration from file
     */
    Result<void> load_from_file(const std::string& filename) override;
    
    /**
     * @brief Load configuration from command line arguments
     */
    Result<void> load_from_args(int argc, char* argv[]) override;
    
    /**
     * @brief Validate current configuration
     */
    Result<void> validate() const override;
    
    /**
     * @brief Get server configuration
     */
    Result<ServerConfig> get_server_config() const override;
    
    /**
     * @brief Get game configuration
     */
    Result<GameConfig> get_game_config() const override;
    
    /**
     * @brief Check if configuration has been loaded
     */
    bool is_loaded() const override;
    
    /**
     * @brief Reload configuration from the last loaded source
     */
    Result<void> reload() override;
    
    /**
     * @brief Save current configuration to file
     */
    Result<void> save_to_file(const std::string& filename) const override;
    
    /**
     * @brief Get configuration summary for logging
     */
    std::string get_summary() const override;
    
    /**
     * @brief Register callback for configuration changes
     * @param callback Function to call when configuration changes
     * @return Callback ID for unregistration
     */
    uint32_t register_change_callback(ConfigChangeCallback callback);
    
    /**
     * @brief Unregister configuration change callback
     * @param callback_id ID returned from register_change_callback
     * @return Result indicating success or error
     */
    Result<void> unregister_change_callback(uint32_t callback_id);

private:
    std::unique_ptr<IConfigParser> parser_;
    std::unique_ptr<IConfigValidator> validator_;
    std::unique_ptr<IConfigStorage> storage_;
    
    // Track last loaded source for reload functionality
    enum class LoadSource { NONE, FILE, ARGS } last_load_source_ = LoadSource::NONE;
    std::string last_filename_;
    int last_argc_ = 0;
    char** last_argv_ = nullptr;
    
    /**
     * @brief Process raw configuration data through validation and storage
     * @param raw_data Raw configuration data from parser
     * @return Result indicating success or error
     */
    Result<void> process_raw_config(const RawConfigData& raw_data);
};

} // namespace agar