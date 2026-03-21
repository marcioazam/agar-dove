#pragma once

#include <memory>
#include <string>
#include <chrono>
#include <map>
#include <atomic>
#include <mutex>

namespace agar::monitoring {

/**
 * Prometheus metrics collector for Agar game server
 * Provides comprehensive monitoring of game server performance and business metrics
 */
class PrometheusMetrics {
public:
    PrometheusMetrics();
    ~PrometheusMetrics();

    // Player metrics
    void recordPlayerJoin();
    void recordPlayerLeave();
    void setActivePlayerCount(int count);
    
    // Game event metrics
    void recordGameEvent(const std::string& event_type);
    void recordPlayerAction(const std::string& action_type);
    
    // Performance metrics
    void recordLatency(std::chrono::microseconds latency);
    void recordThroughput(double requests_per_second);
    void recordMemoryUsage(size_t bytes);
    void recordCPUUsage(double percentage);
    
    // Network metrics
    void recordNetworkBytes(size_t bytes_sent, size_t bytes_received);
    void recordConnectionCount(int active_connections);
    
    // Error metrics
    void recordError(const std::string& error_type);
    void recordException(const std::string& exception_type);
    
    // Business metrics
    void recordGameDuration(std::chrono::seconds duration);
    void recordPlayerScore(int score);
    
    // System health metrics
    void recordHealthCheck(bool healthy);
    void recordUptime(std::chrono::seconds uptime);
    
    // Get metrics in Prometheus format
    std::string getMetrics() const;
    
    // Reset all metrics (for testing)
    void reset();

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

/**
 * OpenTelemetry distributed tracing integration
 */
class DistributedTracing {
public:
    DistributedTracing(const std::string& service_name);
    ~DistributedTracing();
    
    class Span {
    public:
        Span(const std::string& operation_name);
        ~Span();
        
        void setTag(const std::string& key, const std::string& value);
        void setTag(const std::string& key, int64_t value);
        void setTag(const std::string& key, double value);
        void recordException(const std::exception& ex);
        void finish();
        
    private:
        struct Impl;
        std::unique_ptr<Impl> pimpl_;
    };
    
    std::unique_ptr<Span> startSpan(const std::string& operation_name);
    void recordGameEvent(const std::string& event, 
                        const std::map<std::string, std::string>& attributes);

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

/**
 * Structured logging for ELK stack integration
 */
class StructuredLogger {
public:
    enum class Level {
        DEBUG,
        INFO,
        WARN,
        ERROR,
        FATAL
    };
    
    StructuredLogger(const std::string& service_name);
    ~StructuredLogger();
    
    void log(Level level, const std::string& message, 
             const std::map<std::string, std::string>& fields = {});
    
    void logGameEvent(const std::string& event_type, 
                     const std::map<std::string, std::string>& data);
    
    void logError(const std::string& error_message, 
                  const std::exception& ex,
                  const std::map<std::string, std::string>& context = {});
    
    void logPerformance(const std::string& operation,
                       std::chrono::microseconds duration,
                       const std::map<std::string, std::string>& metrics = {});

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

/**
 * Monitoring manager that coordinates all monitoring components
 */
class MonitoringManager {
public:
    MonitoringManager(const std::string& service_name);
    ~MonitoringManager();
    
    PrometheusMetrics& getMetrics();
    DistributedTracing& getTracing();
    StructuredLogger& getLogger();
    
    // Start monitoring services
    void start();
    void stop();
    
    // Health check endpoint
    bool isHealthy() const;
    std::string getHealthStatus() const;

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

} // namespace agar::monitoring