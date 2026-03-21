/**
 * @file config_validation.cpp
 * @brief ConfigValidation implementation — per-section config validation.
 *
 * Extracted from server_config.cpp for modularity. Each validate* function
 * checks one ServerConfig section and returns an error string (empty = ok).
 *
 * OWASP compliance notes:
 * - A05: Security Misconfiguration — validates IP ranges, SSL modes, limits
 * - A03: Injection — allowlist approach for SSL modes and log levels
 */

#include "server_config.hpp"
#include <regex>
#include <iostream>
#include <vector>

namespace agar {
namespace ConfigValidation {

/**
 * @brief Validate IPv4 address format and range.
 * @param ip IP address string to validate.
 * @return true if valid IPv4, false otherwise.
 */
static bool isValidIPv4(const std::string& ip) {
    std::regex ipRegex(R"(^(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})$)");
    std::smatch matches;

    if (!std::regex_match(ip, matches, ipRegex)) {
        return false;
    }

    for (size_t i = 1; i <= 4; ++i) {
        try {
            int octet = std::stoi(matches[i].str());
            if (octet < 0 || octet > 255) {
                return false;
            }
        } catch (const std::exception&) {
            return false;
        }
    }

    return true;
}

std::string validateNetwork(const ServerConfig::Network& config) {
    if (config.port == 0) return "Port cannot be 0";
    if (config.maxConnections == 0) return "Max connections cannot be 0";
    if (config.connectionTimeout == 0) return "Connection timeout cannot be 0";
    if (config.messageRateLimit == 0) return "Message rate limit cannot be 0";
    if (config.maxMessageSize == 0) return "Max message size cannot be 0";

    if (!isValidIPv4(config.bindAddress)) {
        return "Invalid bind address: octets must be in range 0-255";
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

    for (const auto& ip : config.bannedIPs) {
        if (!isValidIPv4(ip)) {
            return "Invalid IP address in banned list (octets must be 0-255): " + ip;
        }
    }

    for (const auto& ip : config.adminIPs) {
        if (!isValidIPv4(ip)) {
            return "Invalid IP address in admin list (octets must be 0-255): " + ip;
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

std::string validateDatabase(const ServerConfig::Database& config) {
    if (!config.enabled) {
        return "";
    }

    if (config.host.empty()) return "Database host cannot be empty";
    if (config.port == 0) return "Database port cannot be 0";
    if (config.database.empty()) return "Database name cannot be empty";
    if (config.maxConnections == 0) return "Max connections cannot be 0";
    if (config.maxConnections > 1000) return "Max connections too high (max 1000)";
    if (config.connectionTimeout == 0) return "Connection timeout cannot be 0";

    const std::vector<std::string> validSslModes = {
        "disable", "allow", "prefer", "require", "verify-ca", "verify-full"
    };
    bool validSslMode = false;
    for (const auto& mode : validSslModes) {
        if (config.sslMode == mode) {
            validSslMode = true;
            break;
        }
    }
    if (!validSslMode) {
        return "Invalid SSL mode: " + config.sslMode +
               ". Valid modes: disable, allow, prefer, require, verify-ca, verify-full";
    }

    if (config.sslMode == "disable") {
        std::cerr << "[WARNING] Database SSL is disabled. Use 'require' or 'verify-full' for production." << std::endl;
    }

    return "";
}

} // namespace ConfigValidation
} // namespace agar
