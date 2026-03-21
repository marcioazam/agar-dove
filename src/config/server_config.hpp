/**
 * @file server_config.hpp
 * @brief Server configuration system with command-line parsing and file loading
 * 
 * This file contains the ServerConfig structure and utilities for loading
 * configuration from command-line arguments and configuration files.
 */

#pragma once

#include <string>
#include <cstdint>
#include <optional>
#include <vector>
#include <map>

namespace agar {

/**
 * @brief Complete server configuration structure
 * 
 * Contains all configurable parameters for the agar-lite server including
 * network settings, world parameters, performance tuning, and security options.
 */
struct ServerConfig {
    // Network configuration
    struct Network {
        std::string bindAddress = "0.0.0.0";        // Server bind address
        uint16_t port = 8080;                       // Server port
        uint32_t maxConnections = 1000;             // Maximum concurrent connections
        uint32_t connectionTimeout = 30000;         // Connection timeout in milliseconds
        uint32_t messageRateLimit = 100;            // Messages per second per client
        uint32_t maxMessageSize = 1024;             // Maximum message size in bytes
        bool enableCompression = false;             // Enable message compression
        bool enableEncryption = false;              // Enable TLS encryption (future)
    } network;
    
    // World configuration
    struct World {
        float width = 2000.0f;                      // World width
        float height = 2000.0f;                     // World height
        uint32_t pelletCount = 500;                 // Number of pellets in world
        float pelletRadius = 5.0f;                  // Pellet radius
        float pelletMass = 1.0f;                    // Pellet mass
        float playerStartRadius = 10.0f;            // Player starting radius
        float playerStartMass = 100.0f;             // Player starting mass
        float playerMaxSpeed = 200.0f;              // Maximum player speed
        float massToRadiusRatio = 0.1f;             // Mass to radius conversion
        float speedDecayFactor = 0.8f;              // Speed decay with mass
    } world;
    
    // Spatial partitioning configuration
    struct Spatial {
        float cellSize = 100.0f;                    // Spatial grid cell size
        uint32_t maxEntitiesPerCell = 50;           // Maximum entities per cell
        bool enableOptimization = true;             // Enable spatial optimizations
        float queryRadius = 200.0f;                // Default query radius
    } spatial;
    
    // Area of Interest configuration
    struct AOI {
        float aoiRadius = 300.0f;                   // AOI radius for players
        uint32_t maxEntitiesInAOI = 200;            // Maximum entities in AOI
        uint32_t updateFrequency = 20;              // AOI update frequency (Hz)
        bool enableDeltaUpdates = true;             // Enable delta updates
        bool enablePrediction = false;              // Enable client prediction
    } aoi;
    
    // Game tick configuration
    struct GameTick {
        uint32_t tickRate = 20;                     // Game tick rate (Hz)
        uint32_t maxInputsPerTick = 1000;           // Max inputs processed per tick
        uint32_t maxInputAge = 200;                 // Max input age in milliseconds
        bool enableInputValidation = true;          // Enable input validation
        bool enableTickStats = true;                // Enable tick statistics
        float maxMovementSpeed = 500.0f;            // Maximum movement speed
        uint32_t inputBufferSize = 10000;           // Input buffer size
    } gameTick;
    
    // Security configuration
    struct Security {
        bool enableRateLimiting = true;             // Enable rate limiting
        bool enableInputValidation = true;         // Enable input validation
        bool enableAntiCheat = true;                // Enable anti-cheat measures
        uint32_t maxPlayersPerIP = 5;               // Max players per IP address
        uint32_t banDuration = 3600;                // Ban duration in seconds
        std::vector<std::string> bannedIPs;         // List of banned IP addresses
        std::vector<std::string> adminIPs;          // List of admin IP addresses
    } security;
    
    // Logging configuration
    struct Logging {
        std::string logLevel = "INFO";              // Log level (DEBUG, INFO, WARN, ERROR)
        std::string logFile = "";                   // Log file path (empty = stdout)
        bool enableConsoleLog = true;               // Enable console logging
        bool enableFileLog = false;                 // Enable file logging
        uint32_t maxLogFileSize = 10485760;         // Max log file size (10MB)
        uint32_t maxLogFiles = 5;                   // Max number of log files
        bool logPlayerActions = false;              // Log player actions
        bool logNetworkEvents = false;              // Log network events
    } logging;
    
    // Performance configuration
    struct Performance {
        uint32_t workerThreads = 0;                // Worker threads (0 = auto-detect)
        bool enableMultithreading = true;          // Enable multithreading
        uint32_t memoryPoolSize = 67108864;        // Memory pool size (64MB)
        bool enableMemoryPool = true;              // Enable memory pooling
        uint32_t gcInterval = 60;                  // Garbage collection interval (seconds)
        bool enableProfiling = false;              // Enable performance profiling
    } performance;
    
    // Development configuration
    struct Development {
        bool enableDebugMode = false;              // Enable debug mode
        bool enableMetrics = false;                // Enable metrics collection
        std::string metricsEndpoint = "";          // Metrics HTTP endpoint
        bool enableAdminAPI = false;               // Enable admin API
        uint16_t adminPort = 8081;                 // Admin API port
        bool enableHotReload = false;              // Enable hot configuration reload
    } development;

    // Database configuration (for persistence and state management)
    struct Database {
        bool enabled = false;                      // Enable database persistence
        std::string host = "localhost";            // Database host
        uint16_t port = 5432;                      // Database port (default PostgreSQL)
        std::string database = "agar_game";        // Database name
        std::string username = "";                 // Database username
        std::string password = "";                 // Password (prefer Vault/secrets manager)
        std::string sslMode = "require";           // SSL mode: disable, require, verify-full
        uint32_t maxConnections = 10;              // Connection pool max connections
        uint32_t connectionTimeout = 30;           // Connection timeout in seconds
        uint32_t idleTimeout = 300;                // Idle connection timeout in seconds
        bool enablePooling = true;                 // Enable connection pooling
    } database;
    
    /**
     * @brief Load default configuration values
     */
    void loadDefaults();
    
    /**
     * @brief Validate configuration parameters
     * @return true if configuration is valid
     */
    bool validate() const;
    
    /**
     * @brief Get configuration summary as string
     * @return Configuration summary
     */
    std::string getSummary() const;
};

/**
 * @brief Configuration loader and parser
 * 
 * Handles loading configuration from command-line arguments, configuration files,
 * and environment variables with proper precedence and validation.
 */
class ConfigLoader {
public:
    /**
     * @brief Parse command-line arguments and load configuration
     * @param argc Argument count
     * @param argv Argument values
     * @return Loaded configuration or nullopt on error
     */
    static std::optional<ServerConfig> parseCommandLine(int argc, char* argv[]);
    
    /**
     * @brief Load configuration from JSON file
     * @param filename Configuration file path
     * @return Loaded configuration or nullopt on error
     */
    static std::optional<ServerConfig> loadFromFile(const std::string& filename);
    
    /**
     * @brief Load configuration from environment variables
     * @param config Configuration to update with environment values
     */
    static void loadFromEnvironment(ServerConfig& config);
    
    /**
     * @brief Save configuration to JSON file
     * @param config Configuration to save
     * @param filename Output file path
     * @return true if saved successfully
     */
    static bool saveToFile(const ServerConfig& config, const std::string& filename);
    
    /**
     * @brief Print help message for command-line arguments
     */
    static void printHelp();
    
    /**
     * @brief Print configuration template
     */
    static void printConfigTemplate();

private:
    /**
     * @brief Parse a single command-line argument
     * @param arg Argument string
     * @param value Value string (if applicable)
     * @param config Configuration to update
     * @return true if argument was recognized and processed
     */
    static bool parseArgument(const std::string& arg, const std::string& value, ServerConfig& config);
    
    /**
     * @brief Parse JSON configuration object
     * @param json JSON string
     * @return Parsed configuration or nullopt on error
     */
    static std::optional<ServerConfig> parseJSON(const std::string& json);
    
    /**
     * @brief Convert configuration to JSON string
     * @param config Configuration to convert
     * @return JSON string representation
     */
    static std::string configToJSON(const ServerConfig& config);
    
    /**
     * @brief Validate file path and permissions
     * @param filename File path to validate
     * @param forWriting Whether file will be written to
     * @return true if file is accessible
     */
    static bool validateFilePath(const std::string& filename, bool forWriting = false);
    
    /**
     * @brief Parse numeric value with validation
     * @param value String value to parse
     * @param min Minimum allowed value
     * @param max Maximum allowed value
     * @return Parsed value or nullopt on error
     */
    template<typename T>
    static std::optional<T> parseNumeric(const std::string& value, T min, T max);
    
    /**
     * @brief Parse boolean value from string
     * @param value String value ("true", "false", "1", "0", etc.)
     * @return Parsed boolean value or nullopt on error
     */
    static std::optional<bool> parseBoolean(const std::string& value);
    
    /**
     * @brief Parse comma-separated list of strings
     * @param value Comma-separated string
     * @return Vector of parsed strings
     */
    static std::vector<std::string> parseStringList(const std::string& value);
    
    /**
     * @brief Get environment variable value
     * @param name Environment variable name
     * @param defaultValue Default value if not found
     * @return Environment variable value or default
     */
    static std::string getEnvVar(const std::string& name, const std::string& defaultValue = "");
    
    /**
     * @brief Log configuration loading messages
     * @param message Log message
     * @param level Log level (INFO, WARN, ERROR)
     */
    static void logConfig(const std::string& message, const std::string& level = "INFO");
};

/**
 * @brief Configuration validation utilities
 */
namespace ConfigValidation {
    /**
     * @brief Validate network configuration
     * @param config Network configuration to validate
     * @return Validation error message or empty string if valid
     */
    std::string validateNetwork(const ServerConfig::Network& config);
    
    /**
     * @brief Validate world configuration
     * @param config World configuration to validate
     * @return Validation error message or empty string if valid
     */
    std::string validateWorld(const ServerConfig::World& config);
    
    /**
     * @brief Validate spatial configuration
     * @param config Spatial configuration to validate
     * @return Validation error message or empty string if valid
     */
    std::string validateSpatial(const ServerConfig::Spatial& config);
    
    /**
     * @brief Validate AOI configuration
     * @param config AOI configuration to validate
     * @return Validation error message or empty string if valid
     */
    std::string validateAOI(const ServerConfig::AOI& config);
    
    /**
     * @brief Validate game tick configuration
     * @param config Game tick configuration to validate
     * @return Validation error message or empty string if valid
     */
    std::string validateGameTick(const ServerConfig::GameTick& config);
    
    /**
     * @brief Validate security configuration
     * @param config Security configuration to validate
     * @return Validation error message or empty string if valid
     */
    std::string validateSecurity(const ServerConfig::Security& config);
    
    /**
     * @brief Validate logging configuration
     * @param config Logging configuration to validate
     * @return Validation error message or empty string if valid
     */
    std::string validateLogging(const ServerConfig::Logging& config);
    
    /**
     * @brief Validate performance configuration
     * @param config Performance configuration to validate
     * @return Validation error message or empty string if valid
     */
    std::string validatePerformance(const ServerConfig::Performance& config);

    /**
     * @brief Validate database configuration
     * @param config Database configuration to validate
     * @return Validation error message or empty string if valid
     */
    std::string validateDatabase(const ServerConfig::Database& config);
}

} // namespace agar