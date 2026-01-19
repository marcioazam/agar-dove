/**
 * @file server_config.cpp
 * @brief Implementation of server configuration system
 */

#include "server_config.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cstdlib>
#include <thread>
#include <filesystem>
#include <regex>

namespace agar {

void ServerConfig::loadDefaults() {
    // Network defaults
    network.bindAddress = "0.0.0.0";
    network.port = 8080;
    network.maxConnections = 1000;
    network.connectionTimeout = 30000;
    network.messageRateLimit = 100;
    network.maxMessageSize = 1024;
    network.enableCompression = false;
    network.enableEncryption = false;
    
    // World defaults
    world.width = 2000.0f;
    world.height = 2000.0f;
    world.pelletCount = 500;
    world.pelletRadius = 5.0f;
    world.pelletMass = 1.0f;
    world.playerStartRadius = 10.0f;
    world.playerStartMass = 100.0f;
    world.playerMaxSpeed = 200.0f;
    world.massToRadiusRatio = 0.1f;
    world.speedDecayFactor = 0.8f;
    
    // Spatial defaults
    spatial.cellSize = 100.0f;
    spatial.maxEntitiesPerCell = 50;
    spatial.enableOptimization = true;
    spatial.queryRadius = 200.0f;
    
    // AOI defaults
    aoi.aoiRadius = 300.0f;
    aoi.maxEntitiesInAOI = 200;
    aoi.updateFrequency = 20;
    aoi.enableDeltaUpdates = true;
    aoi.enablePrediction = false;
    
    // Game tick defaults
    gameTick.tickRate = 20;
    gameTick.maxInputsPerTick = 1000;
    gameTick.maxInputAge = 200;
    gameTick.enableInputValidation = true;
    gameTick.enableTickStats = true;
    gameTick.maxMovementSpeed = 500.0f;
    gameTick.inputBufferSize = 10000;
    
    // Security defaults
    security.enableRateLimiting = true;
    security.enableInputValidation = true;
    security.enableAntiCheat = true;
    security.maxPlayersPerIP = 5;
    security.banDuration = 3600;
    security.bannedIPs.clear();
    security.adminIPs.clear();
    
    // Logging defaults
    logging.logLevel = "INFO";
    logging.logFile = "";
    logging.enableConsoleLog = true;
    logging.enableFileLog = false;
    logging.maxLogFileSize = 10485760;
    logging.maxLogFiles = 5;
    logging.logPlayerActions = false;
    logging.logNetworkEvents = false;
    
    // Performance defaults
    performance.workerThreads = std::thread::hardware_concurrency();
    performance.enableMultithreading = true;
    performance.memoryPoolSize = 67108864;
    performance.enableMemoryPool = true;
    performance.gcInterval = 60;
    performance.enableProfiling = false;
    
    // Development defaults
    development.enableDebugMode = false;
    development.enableMetrics = false;
    development.metricsEndpoint = "";
    development.enableAdminAPI = false;
    development.adminPort = 8081;
    development.enableHotReload = false;
}

bool ServerConfig::validate() const {
    std::vector<std::string> errors;
    
    // Validate each section
    auto networkError = ConfigValidation::validateNetwork(network);
    if (!networkError.empty()) errors.push_back("Network: " + networkError);
    
    auto worldError = ConfigValidation::validateWorld(world);
    if (!worldError.empty()) errors.push_back("World: " + worldError);
    
    auto spatialError = ConfigValidation::validateSpatial(spatial);
    if (!spatialError.empty()) errors.push_back("Spatial: " + spatialError);
    
    auto aoiError = ConfigValidation::validateAOI(aoi);
    if (!aoiError.empty()) errors.push_back("AOI: " + aoiError);
    
    auto gameTickError = ConfigValidation::validateGameTick(gameTick);
    if (!gameTickError.empty()) errors.push_back("GameTick: " + gameTickError);
    
    auto securityError = ConfigValidation::validateSecurity(security);
    if (!securityError.empty()) errors.push_back("Security: " + securityError);
    
    auto loggingError = ConfigValidation::validateLogging(logging);
    if (!loggingError.empty()) errors.push_back("Logging: " + loggingError);
    
    auto performanceError = ConfigValidation::validatePerformance(performance);
    if (!performanceError.empty()) errors.push_back("Performance: " + performanceError);
    
    // Print errors if any
    if (!errors.empty()) {
        std::cerr << "Configuration validation errors:" << std::endl;
        for (const auto& error : errors) {
            std::cerr << "  - " << error << std::endl;
        }
        return false;
    }
    
    return true;
}

std::string ServerConfig::getSummary() const {
    std::ostringstream oss;
    oss << "=== Agar-lite Server Configuration ===" << std::endl;
    oss << "Network:" << std::endl;
    oss << "  Bind Address: " << network.bindAddress << std::endl;
    oss << "  Port: " << network.port << std::endl;
    oss << "  Max Connections: " << network.maxConnections << std::endl;
    oss << "  Rate Limit: " << network.messageRateLimit << " msg/s" << std::endl;
    
    oss << "World:" << std::endl;
    oss << "  Dimensions: " << world.width << "x" << world.height << std::endl;
    oss << "  Pellets: " << world.pelletCount << std::endl;
    oss << "  Player Start Mass: " << world.playerStartMass << std::endl;
    
    oss << "Game Tick:" << std::endl;
    oss << "  Tick Rate: " << gameTick.tickRate << " Hz" << std::endl;
    oss << "  Max Inputs/Tick: " << gameTick.maxInputsPerTick << std::endl;
    
    oss << "AOI:" << std::endl;
    oss << "  AOI Radius: " << aoi.aoiRadius << std::endl;
    oss << "  Update Frequency: " << aoi.updateFrequency << " Hz" << std::endl;
    
    oss << "Security:" << std::endl;
    oss << "  Rate Limiting: " << (security.enableRateLimiting ? "Enabled" : "Disabled") << std::endl;
    oss << "  Anti-cheat: " << (security.enableAntiCheat ? "Enabled" : "Disabled") << std::endl;
    oss << "  Max Players/IP: " << security.maxPlayersPerIP << std::endl;
    
    return oss.str();
}

// ConfigLoader implementation

std::optional<ServerConfig> ConfigLoader::parseCommandLine(int argc, char* argv[]) {
    ServerConfig config;
    config.loadDefaults();
    
    std::string configFile;
    bool showHelp = false;
    bool showTemplate = false;
    
    // Parse arguments
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        std::string value;
        
        // Get value for arguments that need one
        if (i + 1 < argc && argv[i + 1][0] != '-') {
            value = argv[i + 1];
        }
        
        if (arg == "--help" || arg == "-h") {
            showHelp = true;
        } else if (arg == "--config" || arg == "-c") {
            if (value.empty()) {
                std::cerr << "Error: --config requires a filename" << std::endl;
                return std::nullopt;
            }
            configFile = value;
            ++i; // Skip value argument
        } else if (arg == "--template") {
            showTemplate = true;
        } else if (parseArgument(arg, value, config)) {
            if (!value.empty()) ++i; // Skip value if it was consumed
        } else {
            std::cerr << "Error: Unknown argument: " << arg << std::endl;
            return std::nullopt;
        }
    }
    
    if (showHelp) {
        printHelp();
        return std::nullopt;
    }
    
    if (showTemplate) {
        printConfigTemplate();
        return std::nullopt;
    }
    
    // Load from config file if specified
    if (!configFile.empty()) {
        auto fileConfig = loadFromFile(configFile);
        if (!fileConfig) {
            std::cerr << "Error: Failed to load config file: " << configFile << std::endl;
            return std::nullopt;
        }
        config = *fileConfig;
    }
    
    // Load from environment variables (overrides file config)
    loadFromEnvironment(config);
    
    // Validate final configuration
    if (!config.validate()) {
        return std::nullopt;
    }
    
    return config;
}

std::optional<ServerConfig> ConfigLoader::loadFromFile(const std::string& filename) {
    if (!validateFilePath(filename, false)) {
        logConfig("Config file not accessible: " + filename, "ERROR");
        return std::nullopt;
    }
    
    std::ifstream file(filename);
    if (!file.is_open()) {
        logConfig("Failed to open config file: " + filename, "ERROR");
        return std::nullopt;
    }
    
    std::string json((std::istreambuf_iterator<char>(file)),
                     std::istreambuf_iterator<char>());
    file.close();
    
    auto config = parseJSON(json);
    if (config) {
        logConfig("Loaded configuration from: " + filename);
    }
    
    return config;
}

void ConfigLoader::loadFromEnvironment(ServerConfig& config) {
    // Network environment variables
    auto bindAddr = getEnvVar("AGAR_BIND_ADDRESS");
    if (!bindAddr.empty()) config.network.bindAddress = bindAddr;
    
    auto port = parseNumeric<uint16_t>(getEnvVar("AGAR_PORT"), 1, 65535);
    if (port) config.network.port = *port;
    
    auto maxConn = parseNumeric<uint32_t>(getEnvVar("AGAR_MAX_CONNECTIONS"), 1, 100000);
    if (maxConn) config.network.maxConnections = *maxConn;
    
    // World environment variables
    auto worldWidth = parseNumeric<float>(getEnvVar("AGAR_WORLD_WIDTH"), 100.0f, 10000.0f);
    if (worldWidth) config.world.width = *worldWidth;
    
    auto worldHeight = parseNumeric<float>(getEnvVar("AGAR_WORLD_HEIGHT"), 100.0f, 10000.0f);
    if (worldHeight) config.world.height = *worldHeight;
    
    auto pelletCount = parseNumeric<uint32_t>(getEnvVar("AGAR_PELLET_COUNT"), 10, 10000);
    if (pelletCount) config.world.pelletCount = *pelletCount;
    
    // Game tick environment variables
    auto tickRate = parseNumeric<uint32_t>(getEnvVar("AGAR_TICK_RATE"), 1, 1000);
    if (tickRate) config.gameTick.tickRate = *tickRate;
    
    // Security environment variables
    auto enableAntiCheat = parseBoolean(getEnvVar("AGAR_ENABLE_ANTICHEAT"));
    if (enableAntiCheat) config.security.enableAntiCheat = *enableAntiCheat;
    
    // Logging environment variables
    auto logLevel = getEnvVar("AGAR_LOG_LEVEL");
    if (!logLevel.empty()) config.logging.logLevel = logLevel;
    
    auto logFile = getEnvVar("AGAR_LOG_FILE");
    if (!logFile.empty()) config.logging.logFile = logFile;
    
    logConfig("Loaded environment variables");
}

bool ConfigLoader::saveToFile(const ServerConfig& config, const std::string& filename) {
    if (!validateFilePath(filename, true)) {
        logConfig("Cannot write to config file: " + filename, "ERROR");
        return false;
    }
    
    std::string json = configToJSON(config);
    
    std::ofstream file(filename);
    if (!file.is_open()) {
        logConfig("Failed to create config file: " + filename, "ERROR");
        return false;
    }
    
    file << json;
    file.close();
    
    logConfig("Saved configuration to: " + filename);
    return true;
}

void ConfigLoader::printHelp() {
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
    std::cout << std::endl;
    std::cout << "Environment Variables:" << std::endl;
    std::cout << "  AGAR_PORT, AGAR_BIND_ADDRESS, AGAR_WORLD_WIDTH, etc." << std::endl;
    std::cout << "  Environment variables override config file settings." << std::endl;
}

void ConfigLoader::printConfigTemplate() {
    ServerConfig config;
    config.loadDefaults();
    
    std::cout << "# Agar-lite Server Configuration Template" << std::endl;
    std::cout << "# Save this as config.json and modify as needed" << std::endl;
    std::cout << std::endl;
    std::cout << configToJSON(config) << std::endl;
}

// Private helper methods

bool ConfigLoader::parseArgument(const std::string& arg, const std::string& value, ServerConfig& config) {
    if (arg == "-p" || arg == "--port") {
        auto port = parseNumeric<uint16_t>(value, 1, 65535);
        if (port) config.network.port = *port;
        return port.has_value();
    }
    
    if (arg == "-b" || arg == "--bind") {
        config.network.bindAddress = value;
        return !value.empty();
    }
    
    if (arg == "--max-connections") {
        auto maxConn = parseNumeric<uint32_t>(value, 1, 100000);
        if (maxConn) config.network.maxConnections = *maxConn;
        return maxConn.has_value();
    }
    
    if (arg == "--rate-limit") {
        auto rateLimit = parseNumeric<uint32_t>(value, 1, 10000);
        if (rateLimit) config.network.messageRateLimit = *rateLimit;
        return rateLimit.has_value();
    }
    
    if (arg == "--world-width") {
        auto width = parseNumeric<float>(value, 100.0f, 10000.0f);
        if (width) config.world.width = *width;
        return width.has_value();
    }
    
    if (arg == "--world-height") {
        auto height = parseNumeric<float>(value, 100.0f, 10000.0f);
        if (height) config.world.height = *height;
        return height.has_value();
    }
    
    if (arg == "--pellet-count") {
        auto count = parseNumeric<uint32_t>(value, 10, 10000);
        if (count) config.world.pelletCount = *count;
        return count.has_value();
    }
    
    if (arg == "--tick-rate") {
        auto rate = parseNumeric<uint32_t>(value, 1, 1000);
        if (rate) config.gameTick.tickRate = *rate;
        return rate.has_value();
    }
    
    if (arg == "--aoi-radius") {
        auto radius = parseNumeric<float>(value, 50.0f, 1000.0f);
        if (radius) config.aoi.aoiRadius = *radius;
        return radius.has_value();
    }
    
    if (arg == "--enable-anticheat") {
        config.security.enableAntiCheat = true;
        return true;
    }
    
    if (arg == "--disable-anticheat") {
        config.security.enableAntiCheat = false;
        return true;
    }
    
    if (arg == "--max-players-ip") {
        auto maxPlayers = parseNumeric<uint32_t>(value, 1, 100);
        if (maxPlayers) config.security.maxPlayersPerIP = *maxPlayers;
        return maxPlayers.has_value();
    }
    
    if (arg == "--log-level") {
        if (value == "DEBUG" || value == "INFO" || value == "WARN" || value == "ERROR") {
            config.logging.logLevel = value;
            return true;
        }
        return false;
    }
    
    if (arg == "--log-file") {
        config.logging.logFile = value;
        config.logging.enableFileLog = !value.empty();
        return !value.empty();
    }
    
    if (arg == "--debug") {
        config.development.enableDebugMode = true;
        return true;
    }
    
    if (arg == "--metrics") {
        config.development.enableMetrics = true;
        return true;
    }
    
    if (arg == "--admin-api") {
        config.development.enableAdminAPI = true;
        return true;
    }
    
    return false;
}

std::optional<ServerConfig> ConfigLoader::parseJSON(const std::string& json) {
    // Simple JSON parsing for basic configuration
    // In a real implementation, you would use a proper JSON library like nlohmann/json
    
    ServerConfig config;
    config.loadDefaults();
    
    // For now, return default config with a warning
    logConfig("JSON parsing not fully implemented, using defaults", "WARN");
    
    return config;
}

std::string ConfigLoader::configToJSON(const ServerConfig& config) {
    // Simple JSON generation for basic configuration
    // In a real implementation, you would use a proper JSON library
    
    std::ostringstream json;
    json << "{" << std::endl;
    json << "  \"network\": {" << std::endl;
    json << "    \"bindAddress\": \"" << config.network.bindAddress << "\"," << std::endl;
    json << "    \"port\": " << config.network.port << "," << std::endl;
    json << "    \"maxConnections\": " << config.network.maxConnections << "," << std::endl;
    json << "    \"messageRateLimit\": " << config.network.messageRateLimit << std::endl;
    json << "  }," << std::endl;
    json << "  \"world\": {" << std::endl;
    json << "    \"width\": " << config.world.width << "," << std::endl;
    json << "    \"height\": " << config.world.height << "," << std::endl;
    json << "    \"pelletCount\": " << config.world.pelletCount << "," << std::endl;
    json << "    \"playerStartMass\": " << config.world.playerStartMass << std::endl;
    json << "  }," << std::endl;
    json << "  \"gameTick\": {" << std::endl;
    json << "    \"tickRate\": " << config.gameTick.tickRate << "," << std::endl;
    json << "    \"maxInputsPerTick\": " << config.gameTick.maxInputsPerTick << std::endl;
    json << "  }," << std::endl;
    json << "  \"aoi\": {" << std::endl;
    json << "    \"aoiRadius\": " << config.aoi.aoiRadius << "," << std::endl;
    json << "    \"updateFrequency\": " << config.aoi.updateFrequency << std::endl;
    json << "  }," << std::endl;
    json << "  \"security\": {" << std::endl;
    json << "    \"enableAntiCheat\": " << (config.security.enableAntiCheat ? "true" : "false") << "," << std::endl;
    json << "    \"maxPlayersPerIP\": " << config.security.maxPlayersPerIP << std::endl;
    json << "  }," << std::endl;
    json << "  \"logging\": {" << std::endl;
    json << "    \"logLevel\": \"" << config.logging.logLevel << "\"," << std::endl;
    json << "    \"logFile\": \"" << config.logging.logFile << "\"" << std::endl;
    json << "  }" << std::endl;
    json << "}" << std::endl;
    
    return json.str();
}

bool ConfigLoader::validateFilePath(const std::string& filename, bool forWriting) {
    if (filename.empty()) return false;
    
    try {
        std::filesystem::path path(filename);
        
        if (forWriting) {
            // Check if parent directory exists and is writable
            auto parentPath = path.parent_path();
            if (!parentPath.empty() && !std::filesystem::exists(parentPath)) {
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

template<typename T>
std::optional<T> ConfigLoader::parseNumeric(const std::string& value, T min, T max) {
    if (value.empty()) return std::nullopt;
    
    try {
        if constexpr (std::is_integral_v<T>) {
            long long parsed = std::stoll(value);
            if (parsed < static_cast<long long>(min) || parsed > static_cast<long long>(max)) {
                return std::nullopt;
            }
            return static_cast<T>(parsed);
        } else {
            double parsed = std::stod(value);
            if (parsed < static_cast<double>(min) || parsed > static_cast<double>(max)) {
                return std::nullopt;
            }
            return static_cast<T>(parsed);
        }
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

std::optional<bool> ConfigLoader::parseBoolean(const std::string& value) {
    std::string lower = value;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    
    if (lower == "true" || lower == "1" || lower == "yes" || lower == "on") {
        return true;
    } else if (lower == "false" || lower == "0" || lower == "no" || lower == "off") {
        return false;
    }
    
    return std::nullopt;
}

std::vector<std::string> ConfigLoader::parseStringList(const std::string& value) {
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

std::string ConfigLoader::getEnvVar(const std::string& name, const std::string& defaultValue) {
    const char* value = std::getenv(name.c_str());
    return value ? std::string(value) : defaultValue;
}

void ConfigLoader::logConfig(const std::string& message, const std::string& level) {
    std::cout << "[CONFIG:" << level << "] " << message << std::endl;
}

// ConfigValidation implementation

namespace ConfigValidation {

std::string validateNetwork(const ServerConfig::Network& config) {
    if (config.port == 0) return "Port cannot be 0";
    if (config.maxConnections == 0) return "Max connections cannot be 0";
    if (config.connectionTimeout == 0) return "Connection timeout cannot be 0";
    if (config.messageRateLimit == 0) return "Message rate limit cannot be 0";
    if (config.maxMessageSize == 0) return "Max message size cannot be 0";
    
    // Validate IP address format (basic check)
    if (config.bindAddress != "0.0.0.0" && config.bindAddress != "127.0.0.1") {
        std::regex ipRegex(R"(^(\d{1,3}\.){3}\d{1,3}$)");
        if (!std::regex_match(config.bindAddress, ipRegex)) {
            return "Invalid bind address format";
        }
    }
    
    return "";
}

std::string validateWorld(const ServerConfig::World& config) {
    if (config.width <= 0.0f) return "World width must be positive";
    if (config.height <= 0.0f) return "World height must be positive";
    if (config.pelletCount == 0) return "Pellet count cannot be 0";
    if (config.pelletRadius <= 0.0f) return "Pellet radius must be positive";
    if (config.pelletMass <= 0.0f) return "Pellet mass must be positive";
    if (config.playerStartRadius <= 0.0f) return "Player start radius must be positive";
    if (config.playerStartMass <= 0.0f) return "Player start mass must be positive";
    if (config.playerMaxSpeed <= 0.0f) return "Player max speed must be positive";
    if (config.massToRadiusRatio <= 0.0f) return "Mass to radius ratio must be positive";
    if (config.speedDecayFactor <= 0.0f || config.speedDecayFactor > 1.0f) {
        return "Speed decay factor must be between 0 and 1";
    }
    
    return "";
}

std::string validateSpatial(const ServerConfig::Spatial& config) {
    if (config.cellSize <= 0.0f) return "Cell size must be positive";
    if (config.maxEntitiesPerCell == 0) return "Max entities per cell cannot be 0";
    if (config.queryRadius <= 0.0f) return "Query radius must be positive";
    
    return "";
}

std::string validateAOI(const ServerConfig::AOI& config) {
    if (config.aoiRadius <= 0.0f) return "AOI radius must be positive";
    if (config.maxEntitiesInAOI == 0) return "Max entities in AOI cannot be 0";
    if (config.updateFrequency == 0) return "Update frequency cannot be 0";
    if (config.updateFrequency > 1000) return "Update frequency too high (max 1000 Hz)";
    
    return "";
}

std::string validateGameTick(const ServerConfig::GameTick& config) {
    if (config.tickRate == 0) return "Tick rate cannot be 0";
    if (config.tickRate > 1000) return "Tick rate too high (max 1000 Hz)";
    if (config.maxInputsPerTick == 0) return "Max inputs per tick cannot be 0";
    if (config.maxInputAge == 0) return "Max input age cannot be 0";
    if (config.maxMovementSpeed <= 0.0f) return "Max movement speed must be positive";
    if (config.inputBufferSize == 0) return "Input buffer size cannot be 0";
    
    return "";
}

std::string validateSecurity(const ServerConfig::Security& config) {
    if (config.maxPlayersPerIP == 0) return "Max players per IP cannot be 0";
    if (config.banDuration == 0) return "Ban duration cannot be 0";
    
    // Validate IP addresses in banned/admin lists
    std::regex ipRegex(R"(^(\d{1,3}\.){3}\d{1,3}$)");
    
    for (const auto& ip : config.bannedIPs) {
        if (!std::regex_match(ip, ipRegex)) {
            return "Invalid IP address in banned list: " + ip;
        }
    }
    
    for (const auto& ip : config.adminIPs) {
        if (!std::regex_match(ip, ipRegex)) {
            return "Invalid IP address in admin list: " + ip;
        }
    }
    
    return "";
}

std::string validateLogging(const ServerConfig::Logging& config) {
    if (config.logLevel != "DEBUG" && config.logLevel != "INFO" && 
        config.logLevel != "WARN" && config.logLevel != "ERROR") {
        return "Invalid log level: " + config.logLevel;
    }
    
    if (config.maxLogFileSize == 0) return "Max log file size cannot be 0";
    if (config.maxLogFiles == 0) return "Max log files cannot be 0";
    
    return "";
}

std::string validatePerformance(const ServerConfig::Performance& config) {
    if (config.workerThreads > 1000) return "Too many worker threads (max 1000)";
    if (config.memoryPoolSize == 0) return "Memory pool size cannot be 0";
    if (config.gcInterval == 0) return "GC interval cannot be 0";
    
    return "";
}

} // namespace ConfigValidation

} // namespace agar