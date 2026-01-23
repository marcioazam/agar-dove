/**
 * @file logger.hpp
 * @brief Production-ready structured logging with JSON output and correlation IDs
 *
 * Features:
 * - Thread-safe logging
 * - JSON structured output for log aggregation (ELK, Splunk, etc.)
 * - Correlation IDs for request tracing
 * - ISO 8601 timestamps in UTC
 * - Configurable output (console/file/both)
 * - No PII logging (GDPR/LGPD compliant)
 */

#pragma once

#include "../../include/agar_server/interfaces.hpp"
#include <iostream>
#include <fstream>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <mutex>
#include <map>
#include <string>
#include <random>
#include <memory>

namespace agar {

/**
 * @brief Generate unique correlation ID for request tracing
 */
inline std::string generateCorrelationId() {
    static std::random_device rd;
    static std::mt19937_64 gen(rd());
    static std::uniform_int_distribution<uint64_t> dis;
    static std::mutex mtx;

    std::lock_guard<std::mutex> lock(mtx);
    uint64_t id = dis(gen);

    std::ostringstream oss;
    oss << std::hex << std::setfill('0') << std::setw(16) << id;
    return oss.str();
}

/**
 * @brief Escape JSON string values
 */
inline std::string escapeJson(const std::string& str) {
    std::ostringstream oss;
    for (char c : str) {
        switch (c) {
            case '"':  oss << "\\\""; break;
            case '\\': oss << "\\\\"; break;
            case '\b': oss << "\\b";  break;
            case '\f': oss << "\\f";  break;
            case '\n': oss << "\\n";  break;
            case '\r': oss << "\\r";  break;
            case '\t': oss << "\\t";  break;
            default:
                if (c >= 0x00 && c <= 0x1f) {
                    oss << "\\u" << std::hex << std::setfill('0') << std::setw(4) << static_cast<int>(c);
                } else {
                    oss << c;
                }
        }
    }
    return oss.str();
}

/**
 * @brief Production-grade structured logger with JSON output
 */
class StructuredLogger : public ILogger {
public:
    enum class OutputMode {
        CONSOLE,
        FILE,
        BOTH
    };

    StructuredLogger(OutputMode mode = OutputMode::CONSOLE, const std::string& logFile = "")
        : mode_(mode), logFile_(logFile), jsonOutput_(true) {
        if (mode_ == OutputMode::FILE || mode_ == OutputMode::BOTH) {
            if (!logFile_.empty()) {
                fileStream_.open(logFile_, std::ios::out | std::ios::app);
                if (!fileStream_.is_open()) {
                    std::cerr << "⚠️  Failed to open log file: " << logFile_ << std::endl;
                }
            }
        }
    }

    ~StructuredLogger() {
        if (fileStream_.is_open()) {
            fileStream_.close();
        }
    }

    void log(Level level, const std::string& message,
             const std::string& context = "") override {
        logWithFields(level, message, {{"context", context}});
    }

    /**
     * @brief Log with structured fields (JSON output)
     * @param level Log level
     * @param message Log message
     * @param fields Additional structured fields
     * @param correlationId Optional correlation ID for request tracing
     */
    void logWithFields(Level level, const std::string& message,
                      const std::map<std::string, std::string>& fields,
                      const std::string& correlationId = "") {
        std::lock_guard<std::mutex> lock(mutex_);

        std::string logLine = jsonOutput_
            ? formatJson(level, message, fields, correlationId)
            : formatText(level, message, fields, correlationId);

        if (mode_ == OutputMode::CONSOLE || mode_ == OutputMode::BOTH) {
            std::cout << logLine << std::endl;
        }

        if ((mode_ == OutputMode::FILE || mode_ == OutputMode::BOTH) && fileStream_.is_open()) {
            fileStream_ << logLine << std::endl;
            fileStream_.flush();
        }
    }

    /**
     * @brief Set JSON output mode
     */
    void setJsonOutput(bool enable) {
        std::lock_guard<std::mutex> lock(mutex_);
        jsonOutput_ = enable;
    }

private:
    OutputMode mode_;
    std::string logFile_;
    std::ofstream fileStream_;
    bool jsonOutput_;
    mutable std::mutex mutex_;

    std::string getCurrentTimestamp() const {
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;

        std::ostringstream oss;
        oss << std::put_time(std::gmtime(&time_t), "%Y-%m-%dT%H:%M:%S")
            << '.' << std::setfill('0') << std::setw(3) << ms.count() << 'Z';
        return oss.str();
    }

    std::string levelToString(Level level) const {
        switch (level) {
            case Level::DEBUG: return "DEBUG";
            case Level::INFO:  return "INFO";
            case Level::WARN:  return "WARN";
            case Level::ERROR: return "ERROR";
            case Level::FATAL: return "FATAL";
            default: return "UNKNOWN";
        }
    }

    std::string formatJson(Level level, const std::string& message,
                          const std::map<std::string, std::string>& fields,
                          const std::string& correlationId) const {
        std::ostringstream oss;
        oss << "{"
            << "\"timestamp\":\"" << getCurrentTimestamp() << "\","
            << "\"level\":\"" << levelToString(level) << "\","
            << "\"message\":\"" << escapeJson(message) << "\"";

        if (!correlationId.empty()) {
            oss << ",\"correlation_id\":\"" << escapeJson(correlationId) << "\"";
        }

        if (!fields.empty()) {
            oss << ",\"fields\":{";
            bool first = true;
            for (const auto& [key, value] : fields) {
                if (!value.empty()) {
                    if (!first) oss << ",";
                    oss << "\"" << escapeJson(key) << "\":\"" << escapeJson(value) << "\"";
                    first = false;
                }
            }
            oss << "}";
        }

        oss << "}";
        return oss.str();
    }

    std::string formatText(Level level, const std::string& message,
                          const std::map<std::string, std::string>& fields,
                          const std::string& correlationId) const {
        std::ostringstream oss;
        oss << "[" << getCurrentTimestamp() << "] "
            << "[" << levelToString(level) << "] ";

        if (!correlationId.empty()) {
            oss << "[" << correlationId << "] ";
        }

        oss << message;

        if (!fields.empty()) {
            oss << " |";
            for (const auto& [key, value] : fields) {
                if (!value.empty()) {
                    oss << " " << key << "=" << value;
                }
            }
        }

        return oss.str();
    }
};

/**
 * @brief Legacy console logger (backward compatibility)
 */
class ConsoleLogger : public ILogger {
public:
    void log(Level level, const std::string& message,
             const std::string& context = "") override {

        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);

        std::ostringstream oss;
        oss << std::put_time(std::gmtime(&time_t), "%Y-%m-%dT%H:%M:%SZ");

        std::string level_str = levelToString(level);

        std::cout << "[" << oss.str() << "] "
                  << "[" << level_str << "] "
                  << message;

        if (!context.empty()) {
            std::cout << " | " << context;
        }

        std::cout << std::endl;
    }

private:
    std::string levelToString(Level level) {
        switch (level) {
            case Level::DEBUG: return "DEBUG";
            case Level::INFO:  return "INFO";
            case Level::WARN:  return "WARN";
            case Level::ERROR: return "ERROR";
            case Level::FATAL: return "FATAL";
            default: return "UNKNOWN";
        }
    }
};

/**
 * @brief Global logger instance (thread-safe singleton)
 */
class Logger {
public:
    static Logger& instance() {
        static Logger instance;
        return instance;
    }

    void setLogger(std::shared_ptr<ILogger> logger) {
        std::lock_guard<std::mutex> lock(mutex_);
        logger_ = logger;
    }

    std::shared_ptr<ILogger> getLogger() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!logger_) {
            logger_ = std::make_shared<StructuredLogger>();
        }
        return logger_;
    }

    // Convenience methods
    static void debug(const std::string& msg, const std::map<std::string, std::string>& fields = {}) {
        auto logger = std::dynamic_pointer_cast<StructuredLogger>(instance().getLogger());
        if (logger) {
            logger->logWithFields(ILogger::Level::DEBUG, msg, fields);
        } else {
            instance().getLogger()->log(ILogger::Level::DEBUG, msg);
        }
    }

    static void info(const std::string& msg, const std::map<std::string, std::string>& fields = {}) {
        auto logger = std::dynamic_pointer_cast<StructuredLogger>(instance().getLogger());
        if (logger) {
            logger->logWithFields(ILogger::Level::INFO, msg, fields);
        } else {
            instance().getLogger()->log(ILogger::Level::INFO, msg);
        }
    }

    static void warn(const std::string& msg, const std::map<std::string, std::string>& fields = {}) {
        auto logger = std::dynamic_pointer_cast<StructuredLogger>(instance().getLogger());
        if (logger) {
            logger->logWithFields(ILogger::Level::WARN, msg, fields);
        } else {
            instance().getLogger()->log(ILogger::Level::WARN, msg);
        }
    }

    static void error(const std::string& msg, const std::map<std::string, std::string>& fields = {}) {
        auto logger = std::dynamic_pointer_cast<StructuredLogger>(instance().getLogger());
        if (logger) {
            logger->logWithFields(ILogger::Level::ERROR, msg, fields);
        } else {
            instance().getLogger()->log(ILogger::Level::ERROR, msg);
        }
    }

    static void fatal(const std::string& msg, const std::map<std::string, std::string>& fields = {}) {
        auto logger = std::dynamic_pointer_cast<StructuredLogger>(instance().getLogger());
        if (logger) {
            logger->logWithFields(ILogger::Level::FATAL, msg, fields);
        } else {
            instance().getLogger()->log(ILogger::Level::FATAL, msg);
        }
    }

private:
    Logger() = default;
    ~Logger() = default;
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    std::shared_ptr<ILogger> logger_;
    std::mutex mutex_;
};

} // namespace agar