#include "error-handling.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <random>
#include <thread>
#include <mutex>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace agar {

// ErrorInfo implementation
std::string ErrorInfo::toString() const {
    std::ostringstream oss;
    
    // Format timestamp
    auto time_t = std::chrono::system_clock::to_time_t(timestamp);
    auto tm = *std::localtime(&time_t);
    
    oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    
    // Add severity
    const char* severityStr[] = {"INFO", "WARN", "ERROR", "CRITICAL", "FATAL"};
    oss << " [" << severityStr[static_cast<int>(severity)] << "]";
    
    // Add category
    const char* categoryStr[] = {
        "NETWORK", "RENDERING", "INPUT", "GAMESTATE", "MEMORY", 
        "CONFIG", "PERFORMANCE", "SECURITY", "SYSTEM", "UNKNOWN"
    };
    oss << " [" << categoryStr[static_cast<int>(category)] << "]";
    
    // Add component if available
    if (!component.empty()) {
        oss << " [" << component << "]";
    }
    
    // Add correlation ID
    oss << " (" << correlationId << ")";
    
    // Add message
    oss << " " << message;
    
    // Add details if available
    if (!details.empty()) {
        oss << " - " << details;
    }
    
    // Add error code if non-zero
    if (errorCode != 0) {
        oss << " (Code: " << errorCode << ")";
    }
    
    return oss.str();
}

std::string ErrorInfo::toJson() const {
    std::ostringstream oss;
    
    // Format timestamp as ISO 8601
    auto time_t = std::chrono::system_clock::to_time_t(timestamp);
    auto tm = *std::gmtime(&time_t);
    
    oss << "{"
        << "\"timestamp\":\"" << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ") << "\","
        << "\"severity\":\"" << static_cast<int>(severity) << "\","
        << "\"category\":\"" << static_cast<int>(category) << "\","
        << "\"message\":\"" << message << "\","
        << "\"component\":\"" << component << "\","
        << "\"correlationId\":\"" << correlationId << "\","
        << "\"errorCode\":" << errorCode;
    
    if (!details.empty()) {
        oss << ",\"details\":\"" << details << "\"";
    }
    
    oss << "}";
    
    return oss.str();
}

void ErrorInfo::generateCorrelationId() {
    // Generate a simple correlation ID using thread ID and timestamp
    std::ostringstream oss;
    
    auto threadId = std::this_thread::get_id();
    auto timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        timestamp.time_since_epoch()).count();
    
    // Simple hash of thread ID
    std::hash<std::thread::id> hasher;
    size_t threadHash = hasher(threadId);
    
    oss << std::hex << (threadHash & 0xFFFF) << "-" << (timeMs & 0xFFFFFF);
    correlationId = oss.str();
}

// ErrorManager implementation
ErrorManager& ErrorManager::Instance() {
    static ErrorManager instance;
    return instance;
}

void ErrorManager::ReportError(const ErrorInfo& error) {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    // Update counters
    m_severityCounters[error.severity]++;
    m_categoryCounters[error.category]++;
    
    // Add to history
    m_errorHistory.push_back(error);
    if (m_errorHistory.size() > m_maxErrorHistory) {
        m_errorHistory.erase(m_errorHistory.begin());
    }
    
    // Write to logs
    WriteToLog(error);
    
    // Call handlers
    if (m_errorHandler) {
        try {
            m_errorHandler(error);
        } catch (...) {
            // Don't let handler exceptions propagate
        }
    }
    
    // Call category-specific handler
    auto categoryIt = m_categoryHandlers.find(error.category);
    if (categoryIt != m_categoryHandlers.end() && categoryIt->second) {
        try {
            categoryIt->second(error);
        } catch (...) {
            // Don't let handler exceptions propagate
        }
    }
    
    // Handle critical errors
    if (error.severity >= ErrorSeverity::Critical) {
        bool handled = false;
        if (m_criticalErrorHandler) {
            try {
                handled = m_criticalErrorHandler(error);
            } catch (...) {
                // Don't let handler exceptions propagate
            }
        }
        
        // If not handled and it's fatal, request shutdown
        if (!handled && error.severity == ErrorSeverity::Fatal) {
            RequestGracefulShutdown("Fatal error: " + error.message);
        }
    }
}

void ErrorManager::ReportError(ErrorSeverity severity, ErrorCategory category, 
                              const std::string& message, const std::string& component, 
                              int errorCode) {
    ErrorInfo error(severity, category, message, component, errorCode);
    ReportError(error);
}

void ErrorManager::LogInfo(const std::string& message, const std::string& component) {
    ReportError(ErrorSeverity::Info, ErrorCategory::System, message, component, 0);
}

void ErrorManager::LogWarning(const std::string& message, const std::string& component) {
    ReportError(ErrorSeverity::Warning, ErrorCategory::System, message, component, 0);
}

void ErrorManager::LogError(const std::string& message, const std::string& component, int errorCode) {
    ReportError(ErrorSeverity::Error, ErrorCategory::System, message, component, errorCode);
}

void ErrorManager::LogCritical(const std::string& message, const std::string& component, int errorCode) {
    ReportError(ErrorSeverity::Critical, ErrorCategory::System, message, component, errorCode);
}

void ErrorManager::LogFatal(const std::string& message, const std::string& component, int errorCode) {
    ReportError(ErrorSeverity::Fatal, ErrorCategory::System, message, component, errorCode);
}

void ErrorManager::SetErrorHandler(ErrorHandler handler) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_errorHandler = handler;
}

void ErrorManager::SetCriticalErrorHandler(CriticalErrorHandler handler) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_criticalErrorHandler = handler;
}

void ErrorManager::AddCategoryHandler(ErrorCategory category, ErrorHandler handler) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_categoryHandlers[category] = handler;
}

size_t ErrorManager::GetErrorCount(ErrorSeverity severity) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_severityCounters.find(severity);
    return (it != m_severityCounters.end()) ? it->second.load() : 0;
}

size_t ErrorManager::GetErrorCount(ErrorCategory category) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_categoryCounters.find(category);
    return (it != m_categoryCounters.end()) ? it->second.load() : 0;
}

std::vector<ErrorInfo> ErrorManager::GetRecentErrors(size_t maxCount) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    if (m_errorHistory.size() <= maxCount) {
        return m_errorHistory;
    }
    
    return std::vector<ErrorInfo>(
        m_errorHistory.end() - maxCount, 
        m_errorHistory.end()
    );
}

void ErrorManager::ClearErrors() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_errorHistory.clear();
    
    for (auto& [severity, counter] : m_severityCounters) {
        counter.store(0);
    }
    
    for (auto& [category, counter] : m_categoryCounters) {
        counter.store(0);
    }
}

void ErrorManager::SetLogToFile(bool enable, const std::string& filename) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_logToFile = enable;
    
    if (enable && !filename.empty()) {
        m_logFilename = filename;
    } else if (enable && m_logFilename.empty()) {
        // Generate default filename with timestamp
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);
        auto tm = *std::localtime(&time_t);
        
        std::ostringstream oss;
        oss << "agar-client-" << std::put_time(&tm, "%Y%m%d-%H%M%S") << ".log";
        m_logFilename = oss.str();
    }
}

bool ErrorManager::ShouldContinueExecution() const {
    // Don't continue if shutdown was requested
    if (m_shutdownRequested.load()) {
        return false;
    }
    
    // Don't continue if too many critical errors
    size_t criticalErrors = GetErrorCount(ErrorSeverity::Critical);
    size_t fatalErrors = GetErrorCount(ErrorSeverity::Fatal);
    
    return (criticalErrors < 10 && fatalErrors == 0);
}

void ErrorManager::RequestGracefulShutdown(const std::string& reason) {
    m_shutdownRequested.store(true);
    m_shutdownReason = reason;
    
    // Log the shutdown request
    LogCritical("Graceful shutdown requested: " + reason, "ErrorManager");
}

void ErrorManager::WriteToLog(const ErrorInfo& error) {
    if (m_logToConsole) {
        WriteToConsole(error);
    }
    
    if (m_logToFile) {
        WriteToFile(error);
    }
}

void ErrorManager::WriteToConsole(const ErrorInfo& error) {
    // Use different colors for different severity levels
    const char* colorCode = "";
    const char* resetCode = "\033[0m";
    
    #ifndef _WIN32
    switch (error.severity) {
        case ErrorSeverity::Info:
            colorCode = "\033[32m"; // Green
            break;
        case ErrorSeverity::Warning:
            colorCode = "\033[33m"; // Yellow
            break;
        case ErrorSeverity::Error:
            colorCode = "\033[31m"; // Red
            break;
        case ErrorSeverity::Critical:
            colorCode = "\033[35m"; // Magenta
            break;
        case ErrorSeverity::Fatal:
            colorCode = "\033[41m"; // Red background
            break;
    }
    #endif
    
    std::cerr << colorCode << error.toString() << resetCode << std::endl;
}

void ErrorManager::WriteToFile(const ErrorInfo& error) {
    if (m_logFilename.empty()) {
        return;
    }
    
    std::ofstream logFile(m_logFilename, std::ios::app);
    if (logFile.is_open()) {
        logFile << error.toString() << std::endl;
    }
}

// ErrorContext implementation
thread_local std::vector<std::string> ErrorContext::s_contextStack;

ErrorContext::ErrorContext(const std::string& context) : m_context(context) {
    s_contextStack.push_back(context);
}

ErrorContext::~ErrorContext() {
    if (!s_contextStack.empty() && s_contextStack.back() == m_context) {
        s_contextStack.pop_back();
    }
}

std::string ErrorContext::GetCurrentContext() {
    if (s_contextStack.empty()) {
        return "";
    }
    
    std::ostringstream oss;
    for (size_t i = 0; i < s_contextStack.size(); ++i) {
        if (i > 0) oss << " -> ";
        oss << s_contextStack[i];
    }
    
    return oss.str();
}

} // namespace agar