#pragma once

#include <string>
#include <exception>
#include <memory>
#include <functional>
#include <chrono>
#include <vector>
#include <unordered_map>
#include <atomic>
#include <mutex>

namespace agar {

// Error severity levels
enum class ErrorSeverity {
    Info,       // Informational messages
    Warning,    // Warnings that don't affect functionality
    Error,      // Errors that affect functionality but allow continuation
    Critical,   // Critical errors that may require shutdown
    Fatal       // Fatal errors that require immediate shutdown
};

// Error categories for structured logging
enum class ErrorCategory {
    Network,        // Network-related errors
    Rendering,      // Graphics/rendering errors
    Input,          // Input processing errors
    GameState,      // Game state management errors
    Memory,         // Memory allocation/management errors
    Configuration,  // Configuration/initialization errors
    Performance,    // Performance-related issues
    Security,       // Security-related errors
    System,         // System-level errors
    Unknown         // Uncategorized errors
};

// Structured error information
struct ErrorInfo {
    ErrorSeverity severity;
    ErrorCategory category;
    std::string message;
    std::string details;
    std::string correlationId;
    std::chrono::system_clock::time_point timestamp;
    std::string component;
    int errorCode;
    
    ErrorInfo(ErrorSeverity sev, ErrorCategory cat, const std::string& msg, 
              const std::string& comp = "", int code = 0)
        : severity(sev), category(cat), message(msg), component(comp), 
          errorCode(code), timestamp(std::chrono::system_clock::now()) {
        generateCorrelationId();
    }
    
    std::string toString() const;
    std::string toJson() const;
    
private:
    void generateCorrelationId();
};

// Custom exception classes
class GameException : public std::exception {
public:
    explicit GameException(const ErrorInfo& error) : m_errorInfo(error) {}
    
    const char* what() const noexcept override {
        return m_errorInfo.message.c_str();
    }
    
    const ErrorInfo& getErrorInfo() const { return m_errorInfo; }
    
private:
    ErrorInfo m_errorInfo;
};

class NetworkException : public GameException {
public:
    NetworkException(const std::string& message, int errorCode = 0)
        : GameException(ErrorInfo(ErrorSeverity::Error, ErrorCategory::Network, 
                                 message, "NetworkManager", errorCode)) {}
};

class RenderingException : public GameException {
public:
    RenderingException(const std::string& message, int errorCode = 0)
        : GameException(ErrorInfo(ErrorSeverity::Error, ErrorCategory::Rendering, 
                                 message, "Renderer", errorCode)) {}
};

class ConfigurationException : public GameException {
public:
    ConfigurationException(const std::string& message, int errorCode = 0)
        : GameException(ErrorInfo(ErrorSeverity::Critical, ErrorCategory::Configuration, 
                                 message, "Configuration", errorCode)) {}
};

class MemoryException : public GameException {
public:
    MemoryException(const std::string& message, int errorCode = 0)
        : GameException(ErrorInfo(ErrorSeverity::Critical, ErrorCategory::Memory, 
                                 message, "MemoryManager", errorCode)) {}
};

// Error handler callback types
using ErrorHandler = std::function<void(const ErrorInfo&)>;
using CriticalErrorHandler = std::function<bool(const ErrorInfo&)>; // Returns true if handled

// Centralized error management system
class ErrorManager {
public:
    static ErrorManager& Instance();
    
    // Error reporting
    void ReportError(const ErrorInfo& error);
    void ReportError(ErrorSeverity severity, ErrorCategory category, 
                    const std::string& message, const std::string& component = "", 
                    int errorCode = 0);
    
    // Convenience methods for different severity levels
    void LogInfo(const std::string& message, const std::string& component = "");
    void LogWarning(const std::string& message, const std::string& component = "");
    void LogError(const std::string& message, const std::string& component = "", int errorCode = 0);
    void LogCritical(const std::string& message, const std::string& component = "", int errorCode = 0);
    void LogFatal(const std::string& message, const std::string& component = "", int errorCode = 0);
    
    // Handler registration
    void SetErrorHandler(ErrorHandler handler);
    void SetCriticalErrorHandler(CriticalErrorHandler handler);
    void AddCategoryHandler(ErrorCategory category, ErrorHandler handler);
    
    // Error statistics and management
    size_t GetErrorCount(ErrorSeverity severity = ErrorSeverity::Error) const;
    size_t GetErrorCount(ErrorCategory category) const;
    std::vector<ErrorInfo> GetRecentErrors(size_t maxCount = 100) const;
    void ClearErrors();
    
    // Configuration
    void SetMaxErrorHistory(size_t maxErrors) { m_maxErrorHistory = maxErrors; }
    void SetLogToConsole(bool enable) { m_logToConsole = enable; }
    void SetLogToFile(bool enable, const std::string& filename = "");
    
    // Graceful degradation
    bool ShouldContinueExecution() const;
    void RequestGracefulShutdown(const std::string& reason);
    bool IsShutdownRequested() const { return m_shutdownRequested.load(); }
    std::string GetShutdownReason() const { return m_shutdownReason; }
    
private:
    ErrorManager() = default;
    
    void WriteToLog(const ErrorInfo& error);
    void WriteToConsole(const ErrorInfo& error);
    void WriteToFile(const ErrorInfo& error);
    
    // Error handlers
    ErrorHandler m_errorHandler;
    CriticalErrorHandler m_criticalErrorHandler;
    std::unordered_map<ErrorCategory, ErrorHandler> m_categoryHandlers;
    
    // Error storage
    std::vector<ErrorInfo> m_errorHistory;
    size_t m_maxErrorHistory = 1000;
    
    // Error counters
    std::unordered_map<ErrorSeverity, std::atomic<size_t>> m_severityCounters;
    std::unordered_map<ErrorCategory, std::atomic<size_t>> m_categoryCounters;
    
    // Logging configuration
    bool m_logToConsole = true;
    bool m_logToFile = false;
    std::string m_logFilename;
    
    // Shutdown management
    std::atomic<bool> m_shutdownRequested{false};
    std::string m_shutdownReason;
    
    // Thread safety
    mutable std::mutex m_mutex;
};

// RAII error context for tracking error sources
class ErrorContext {
public:
    explicit ErrorContext(const std::string& context);
    ~ErrorContext();
    
    static std::string GetCurrentContext();
    
private:
    std::string m_context;
    static thread_local std::vector<std::string> s_contextStack;
};

// Macros for convenient error reporting
#define AGAR_LOG_INFO(message) \
    ErrorManager::Instance().LogInfo(message, __FUNCTION__)

#define AGAR_LOG_WARNING(message) \
    ErrorManager::Instance().LogWarning(message, __FUNCTION__)

#define AGAR_LOG_ERROR(message, code) \
    ErrorManager::Instance().LogError(message, __FUNCTION__, code)

#define AGAR_LOG_CRITICAL(message, code) \
    ErrorManager::Instance().LogCritical(message, __FUNCTION__, code)

#define AGAR_LOG_FATAL(message, code) \
    ErrorManager::Instance().LogFatal(message, __FUNCTION__, code)

#define AGAR_ERROR_CONTEXT(name) \
    ErrorContext _errorContext(name)

// Result type for error handling without exceptions
template<typename T, typename E = std::string>
class Result {
public:
    // Success constructor
    explicit Result(T&& value) : m_hasValue(true), m_value(std::move(value)) {}
    explicit Result(const T& value) : m_hasValue(true), m_value(value) {}
    
    // Error constructor
    explicit Result(E&& error) : m_hasValue(false), m_error(std::move(error)) {}
    explicit Result(const E& error) : m_hasValue(false), m_error(error) {}
    
    // Check if result contains a value
    bool IsOk() const { return m_hasValue; }
    bool IsError() const { return !m_hasValue; }
    
    // Access value (throws if error)
    const T& Value() const {
        if (!m_hasValue) {
            throw std::runtime_error("Attempted to access value of error result");
        }
        return m_value;
    }
    
    T& Value() {
        if (!m_hasValue) {
            throw std::runtime_error("Attempted to access value of error result");
        }
        return m_value;
    }
    
    // Access error (throws if value)
    const E& Error() const {
        if (m_hasValue) {
            throw std::runtime_error("Attempted to access error of success result");
        }
        return m_error;
    }
    
    // Safe access with default
    T ValueOr(const T& defaultValue) const {
        return m_hasValue ? m_value : defaultValue;
    }
    
private:
    bool m_hasValue;
    union {
        T m_value;
        E m_error;
    };
};

// Helper functions for creating results
template<typename T>
Result<T> Ok(T&& value) {
    return Result<T>(std::forward<T>(value));
}

template<typename T, typename E>
Result<T, E> Err(E&& error) {
    return Result<T, E>(std::forward<E>(error));
}

// Resource cleanup helper
class ResourceGuard {
public:
    explicit ResourceGuard(std::function<void()> cleanup) : m_cleanup(cleanup) {}
    
    ~ResourceGuard() {
        if (m_cleanup) {
            try {
                m_cleanup();
            } catch (...) {
                // Log cleanup error but don't throw from destructor
                AGAR_LOG_ERROR("Exception during resource cleanup", 0);
            }
        }
    }
    
    void Release() { m_cleanup = nullptr; }
    
private:
    std::function<void()> m_cleanup;
};

} // namespace agar