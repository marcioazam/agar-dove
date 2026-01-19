/**
 * @file logger.hpp
 * @brief Structured logging implementation
 */

#pragma once

#include "../../include/agar_server/interfaces.hpp"
#include <iostream>
#include <chrono>
#include <iomanip>
#include <sstream>

namespace agar {

/**
 * @brief Simple console logger implementation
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

} // namespace agar