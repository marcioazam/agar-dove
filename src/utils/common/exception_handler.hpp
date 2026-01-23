/**
 * @file exception_handler.hpp
 * @brief Global exception handler with correlation IDs for production debugging
 *
 * Features:
 * - Automatic correlation ID generation and propagation
 * - Exception context capture (stack trace emulation)
 * - Structured error logging
 * - Error categorization (transient vs permanent)
 * - Alert routing for critical errors
 */

#pragma once

#include "logger.hpp"
#include <exception>
#include <string>
#include <map>
#include <functional>
#include <memory>

namespace agar {

/**
 * @brief Error severity for alerting/monitoring
 */
enum class ErrorSeverity {
    LOW,        // Log only, no alert
    MEDIUM,     // Log + metric increment
    HIGH,       // Log + metric + email alert
    CRITICAL    // Log + metric + page on-call engineer
};

/**
 * @brief Error category for diagnosis
 */
enum class ErrorCategory {
    NETWORK,
    AUTHENTICATION,
    AUTHORIZATION,
    VALIDATION,
    RESOURCE_EXHAUSTION,
    EXTERNAL_SERVICE,
    CONFIGURATION,
    DATABASE,
    UNKNOWN
};

/**
 * @brief Exception wrapper with correlation context
 */
class CorrelatedException : public std::exception {
public:
    CorrelatedException(const std::string& message,
                       const std::string& correlationId = "",
                       ErrorCategory category = ErrorCategory::UNKNOWN,
                       ErrorSeverity severity = ErrorSeverity::MEDIUM)
        : message_(message)
        , correlationId_(correlationId.empty() ? generateCorrelationId() : correlationId)
        , category_(category)
        , severity_(severity)
    {
    }

    const char* what() const noexcept override {
        return message_.c_str();
    }

    const std::string& getCorrelationId() const noexcept {
        return correlationId_;
    }

    ErrorCategory getCategory() const noexcept {
        return category_;
    }

    ErrorSeverity getSeverity() const noexcept {
        return severity_;
    }

    void addContext(const std::string& key, const std::string& value) {
        context_[key] = value;
    }

    const std::map<std::string, std::string>& getContext() const {
        return context_;
    }

private:
    std::string message_;
    std::string correlationId_;
    ErrorCategory category_;
    ErrorSeverity severity_;
    std::map<std::string, std::string> context_;
};

/**
 * @brief Global exception handler with structured logging
 */
class ExceptionHandler {
public:
    using AlertCallback = std::function<void(const CorrelatedException&)>;

    static ExceptionHandler& instance() {
        static ExceptionHandler instance;
        return instance;
    }

    /**
     * @brief Handle exception with structured logging
     * @param ex Exception to handle
     * @param context Additional context fields
     */
    void handle(const CorrelatedException& ex,
                const std::map<std::string, std::string>& context = {}) {
        std::map<std::string, std::string> fields = context;
        fields["correlation_id"] = ex.getCorrelationId();
        fields["error_category"] = categoryToString(ex.getCategory());
        fields["error_severity"] = severityToString(ex.getSeverity());
        fields["error_message"] = ex.what();

        // Add exception context
        for (const auto& [key, value] : ex.getContext()) {
            fields["ctx_" + key] = value;
        }

        // Log based on severity
        ILogger::Level logLevel = severityToLogLevel(ex.getSeverity());

        auto logger = std::dynamic_pointer_cast<StructuredLogger>(
            Logger::instance().getLogger()
        );

        if (logger) {
            logger->logWithFields(logLevel, ex.what(), fields, ex.getCorrelationId());
        }

        // Trigger alerts for high/critical severity
        if (ex.getSeverity() >= ErrorSeverity::HIGH && alertCallback_) {
            alertCallback_(ex);
        }

        // Increment error metrics
        incrementErrorMetric(ex.getCategory(), ex.getSeverity());
    }

    /**
     * @brief Handle standard exception with correlation ID generation
     */
    void handle(const std::exception& ex,
                const std::string& correlationId = "",
                ErrorCategory category = ErrorCategory::UNKNOWN,
                ErrorSeverity severity = ErrorSeverity::MEDIUM,
                const std::map<std::string, std::string>& context = {}) {
        CorrelatedException correlated(
            ex.what(),
            correlationId,
            category,
            severity
        );

        for (const auto& [key, value] : context) {
            correlated.addContext(key, value);
        }

        handle(correlated, context);
    }

    /**
     * @brief Set callback for critical error alerts
     */
    void setAlertCallback(AlertCallback callback) {
        alertCallback_ = callback;
    }

    /**
     * @brief Get error statistics
     */
    struct ErrorStats {
        uint64_t total_errors = 0;
        uint64_t network_errors = 0;
        uint64_t auth_errors = 0;
        uint64_t validation_errors = 0;
        uint64_t resource_errors = 0;
        uint64_t critical_errors = 0;
    };

    ErrorStats getStats() const {
        std::lock_guard<std::mutex> lock(statsMutex_);
        return stats_;
    }

    /**
     * @brief Reset error statistics
     */
    void resetStats() {
        std::lock_guard<std::mutex> lock(statsMutex_);
        stats_ = ErrorStats{};
    }

private:
    ExceptionHandler() = default;
    ~ExceptionHandler() = default;
    ExceptionHandler(const ExceptionHandler&) = delete;
    ExceptionHandler& operator=(const ExceptionHandler&) = delete;

    AlertCallback alertCallback_;
    mutable std::mutex statsMutex_;
    ErrorStats stats_;

    std::string categoryToString(ErrorCategory category) const {
        switch (category) {
            case ErrorCategory::NETWORK: return "NETWORK";
            case ErrorCategory::AUTHENTICATION: return "AUTHENTICATION";
            case ErrorCategory::AUTHORIZATION: return "AUTHORIZATION";
            case ErrorCategory::VALIDATION: return "VALIDATION";
            case ErrorCategory::RESOURCE_EXHAUSTION: return "RESOURCE_EXHAUSTION";
            case ErrorCategory::EXTERNAL_SERVICE: return "EXTERNAL_SERVICE";
            case ErrorCategory::CONFIGURATION: return "CONFIGURATION";
            case ErrorCategory::DATABASE: return "DATABASE";
            case ErrorCategory::UNKNOWN: return "UNKNOWN";
            default: return "UNDEFINED";
        }
    }

    std::string severityToString(ErrorSeverity severity) const {
        switch (severity) {
            case ErrorSeverity::LOW: return "LOW";
            case ErrorSeverity::MEDIUM: return "MEDIUM";
            case ErrorSeverity::HIGH: return "HIGH";
            case ErrorSeverity::CRITICAL: return "CRITICAL";
            default: return "UNDEFINED";
        }
    }

    ILogger::Level severityToLogLevel(ErrorSeverity severity) const {
        switch (severity) {
            case ErrorSeverity::LOW: return ILogger::Level::WARN;
            case ErrorSeverity::MEDIUM: return ILogger::Level::ERROR;
            case ErrorSeverity::HIGH: return ILogger::Level::ERROR;
            case ErrorSeverity::CRITICAL: return ILogger::Level::FATAL;
            default: return ILogger::Level::ERROR;
        }
    }

    void incrementErrorMetric(ErrorCategory category, ErrorSeverity severity) {
        std::lock_guard<std::mutex> lock(statsMutex_);
        stats_.total_errors++;

        if (severity >= ErrorSeverity::CRITICAL) {
            stats_.critical_errors++;
        }

        switch (category) {
            case ErrorCategory::NETWORK:
                stats_.network_errors++;
                break;
            case ErrorCategory::AUTHENTICATION:
            case ErrorCategory::AUTHORIZATION:
                stats_.auth_errors++;
                break;
            case ErrorCategory::VALIDATION:
                stats_.validation_errors++;
                break;
            case ErrorCategory::RESOURCE_EXHAUSTION:
                stats_.resource_errors++;
                break;
            default:
                break;
        }
    }
};

/**
 * @brief RAII wrapper for exception handling with correlation context
 */
class ExceptionContext {
public:
    ExceptionContext(const std::string& correlationId = "",
                    ErrorCategory category = ErrorCategory::UNKNOWN)
        : correlationId_(correlationId.empty() ? generateCorrelationId() : correlationId)
        , category_(category)
    {
    }

    /**
     * @brief Execute function with exception handling
     */
    template<typename Func>
    bool execute(Func&& func, const std::string& operation = "") {
        try {
            func();
            return true;
        } catch (const CorrelatedException& ex) {
            ExceptionHandler::instance().handle(ex, context_);
            return false;
        } catch (const std::exception& ex) {
            ExceptionHandler::instance().handle(
                ex,
                correlationId_,
                category_,
                ErrorSeverity::MEDIUM,
                context_
            );
            return false;
        } catch (...) {
            ExceptionHandler::instance().handle(
                std::runtime_error("Unknown exception"),
                correlationId_,
                ErrorCategory::UNKNOWN,
                ErrorSeverity::HIGH,
                context_
            );
            return false;
        }
    }

    void addContext(const std::string& key, const std::string& value) {
        context_[key] = value;
    }

    const std::string& getCorrelationId() const {
        return correlationId_;
    }

private:
    std::string correlationId_;
    ErrorCategory category_;
    std::map<std::string, std::string> context_;
};

} // namespace agar
