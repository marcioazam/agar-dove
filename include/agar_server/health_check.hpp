/**
 * @file health_check.hpp
 * @brief Health check system for production monitoring
 *
 * Provides comprehensive health status for:
 * - Kubernetes liveness/readiness probes
 * - Load balancer health checks
 * - Monitoring systems (Prometheus, Datadog, etc.)
 * - Operational dashboards
 *
 * Health Check Levels:
 * - HEALTHY: All systems operational
 * - DEGRADED: Some issues but service available
 * - UNHEALTHY: Critical issues, should not receive traffic
 *
 * Compliance:
 * - Cloud Native Health Checks (CNCF standards)
 * - SRE Best Practices (Google SRE Book)
 */

#pragma once

#include <string>
#include <map>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <sstream>
#include <iomanip>

namespace agar {

/**
 * @brief Health status levels
 */
enum class HealthStatus {
    HEALTHY,    // All systems operational
    DEGRADED,   // Some issues but functional
    UNHEALTHY   // Critical failure, cannot serve
};

/**
 * @brief Component health information
 */
struct ComponentHealth {
    std::string name;
    HealthStatus status;
    std::string message;
    std::chrono::steady_clock::time_point last_check;
    std::map<std::string, std::string> metrics;

    ComponentHealth(const std::string& n = "",
                   HealthStatus s = HealthStatus::HEALTHY,
                   const std::string& m = "")
        : name(n), status(s), message(m)
        , last_check(std::chrono::steady_clock::now())
    {}

    void addMetric(const std::string& key, const std::string& value) {
        metrics[key] = value;
    }

    std::string statusString() const {
        switch (status) {
            case HealthStatus::HEALTHY: return "HEALTHY";
            case HealthStatus::DEGRADED: return "DEGRADED";
            case HealthStatus::UNHEALTHY: return "UNHEALTHY";
            default: return "UNKNOWN";
        }
    }
};

/**
 * @brief Overall system health
 */
struct SystemHealth {
    HealthStatus overall_status;
    std::string version;
    std::chrono::steady_clock::time_point uptime_start;
    std::map<std::string, ComponentHealth> components;

    std::chrono::seconds getUptime() const {
        auto now = std::chrono::steady_clock::now();
        return std::chrono::duration_cast<std::chrono::seconds>(
            now - uptime_start
        );
    }

    /**
     * @brief Calculate overall status from components
     */
    void updateOverallStatus() {
        overall_status = HealthStatus::HEALTHY;

        for (const auto& [name, component] : components) {
            if (component.status == HealthStatus::UNHEALTHY) {
                overall_status = HealthStatus::UNHEALTHY;
                return;
            }
            if (component.status == HealthStatus::DEGRADED &&
                overall_status == HealthStatus::HEALTHY) {
                overall_status = HealthStatus::DEGRADED;
            }
        }
    }

    /**
     * @brief Get health as JSON string
     */
    std::string toJSON() const {
        std::ostringstream json;
        json << "{";
        json << "\"status\":\"" << statusString(overall_status) << "\",";
        json << "\"version\":\"" << version << "\",";
        json << "\"uptime_seconds\":" << getUptime().count() << ",";
        json << "\"components\":{";

        bool first = true;
        for (const auto& [name, comp] : components) {
            if (!first) json << ",";
            first = false;

            json << "\"" << name << "\":{";
            json << "\"status\":\"" << comp.statusString() << "\"";
            if (!comp.message.empty()) {
                json << ",\"message\":\"" << escapeJson(comp.message) << "\"";
            }
            if (!comp.metrics.empty()) {
                json << ",\"metrics\":{";
                bool first_metric = true;
                for (const auto& [key, value] : comp.metrics) {
                    if (!first_metric) json << ",";
                    first_metric = false;
                    json << "\"" << key << "\":\"" << escapeJson(value) << "\"";
                }
                json << "}";
            }
            json << "}";
        }

        json << "}";
        json << "}";
        return json.str();
    }

    /**
     * @brief Get simple HTTP response
     */
    int getHTTPStatusCode() const {
        switch (overall_status) {
            case HealthStatus::HEALTHY: return 200;
            case HealthStatus::DEGRADED: return 200;  // Still serving traffic
            case HealthStatus::UNHEALTHY: return 503;
            default: return 500;
        }
    }

private:
    static std::string statusString(HealthStatus status) {
        switch (status) {
            case HealthStatus::HEALTHY: return "HEALTHY";
            case HealthStatus::DEGRADED: return "DEGRADED";
            case HealthStatus::UNHEALTHY: return "UNHEALTHY";
            default: return "UNKNOWN";
        }
    }

    static std::string escapeJson(const std::string& str) {
        std::ostringstream oss;
        for (char c : str) {
            switch (c) {
                case '"':  oss << "\\\""; break;
                case '\\': oss << "\\\\"; break;
                case '\n': oss << "\\n"; break;
                case '\r': oss << "\\r"; break;
                case '\t': oss << "\\t"; break;
                default: oss << c;
            }
        }
        return oss.str();
    }
};

/**
 * @brief Health check manager
 *
 * Aggregates health status from all system components.
 * Thread-safe for concurrent health checks.
 */
class HealthCheckManager {
public:
    using HealthCheckFunc = std::function<ComponentHealth()>;

    explicit HealthCheckManager(const std::string& version = "1.0.0")
        : version_(version)
    {
        health_.version = version;
        health_.uptime_start = std::chrono::steady_clock::now();
        health_.overall_status = HealthStatus::HEALTHY;
    }

    /**
     * @brief Register component health check
     * @param name Component name
     * @param check_func Function to check component health
     */
    void registerComponent(const std::string& name, HealthCheckFunc check_func) {
        std::lock_guard<std::mutex> lock(mutex_);
        health_checks_[name] = check_func;
    }

    /**
     * @brief Perform all health checks and get system status
     */
    SystemHealth checkHealth() {
        std::lock_guard<std::mutex> lock(mutex_);

        health_.components.clear();

        // Run all registered health checks
        for (const auto& [name, check_func] : health_checks_) {
            try {
                ComponentHealth component_health = check_func();
                health_.components[name] = component_health;
            } catch (const std::exception& e) {
                // Health check failed
                health_.components[name] = ComponentHealth(
                    name,
                    HealthStatus::UNHEALTHY,
                    "Health check threw exception: " + std::string(e.what())
                );
            }
        }

        // Update overall status
        health_.updateOverallStatus();

        return health_;
    }

    /**
     * @brief Get cached health status (for high-frequency checks)
     */
    SystemHealth getCachedHealth() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return health_;
    }

    /**
     * @brief Update component health directly
     */
    void updateComponentHealth(const std::string& name, const ComponentHealth& health) {
        std::lock_guard<std::mutex> lock(mutex_);
        health_.components[name] = health;
        health_.updateOverallStatus();
    }

    /**
     * @brief Get liveness status (is process alive?)
     *
     * For Kubernetes liveness probe.
     * Returns HEALTHY if process is running.
     */
    HealthStatus getLiveness() const {
        return HealthStatus::HEALTHY;  // If we can respond, we're alive
    }

    /**
     * @brief Get readiness status (can accept traffic?)
     *
     * For Kubernetes readiness probe.
     * Returns HEALTHY only if all critical components are healthy.
     */
    HealthStatus getReadiness() {
        auto health = checkHealth();
        return health.overall_status;
    }

    /**
     * @brief Get startup status (has initialization completed?)
     *
     * For Kubernetes startup probe.
     */
    HealthStatus getStartup() const {
        std::lock_guard<std::mutex> lock(mutex_);

        // Check if we have all expected components
        if (health_checks_.empty()) {
            return HealthStatus::UNHEALTHY;  // Not initialized
        }

        return HealthStatus::HEALTHY;
    }

private:
    std::string version_;
    mutable std::mutex mutex_;
    SystemHealth health_;
    std::map<std::string, HealthCheckFunc> health_checks_;
};

/**
 * @brief Pre-built health checks for common components
 */
namespace HealthChecks {

/**
 * @brief Check if thread pool is healthy
 */
inline ComponentHealth checkThreadPool(size_t active_threads, size_t max_threads) {
    ComponentHealth health("thread_pool");

    float usage = static_cast<float>(active_threads) / max_threads;
    health.addMetric("active_threads", std::to_string(active_threads));
    health.addMetric("max_threads", std::to_string(max_threads));
    health.addMetric("usage_percent", std::to_string(static_cast<int>(usage * 100)));

    if (usage > 0.9f) {
        health.status = HealthStatus::DEGRADED;
        health.message = "Thread pool usage high (>90%)";
    } else if (usage >= 1.0f) {
        health.status = HealthStatus::UNHEALTHY;
        health.message = "Thread pool exhausted";
    } else {
        health.status = HealthStatus::HEALTHY;
    }

    return health;
}

/**
 * @brief Check if connections are healthy
 */
inline ComponentHealth checkConnections(size_t active_connections, size_t max_connections) {
    ComponentHealth health("connections");

    float usage = static_cast<float>(active_connections) / max_connections;
    health.addMetric("active_connections", std::to_string(active_connections));
    health.addMetric("max_connections", std::to_string(max_connections));
    health.addMetric("usage_percent", std::to_string(static_cast<int>(usage * 100)));

    if (usage > 0.8f) {
        health.status = HealthStatus::DEGRADED;
        health.message = "Connection pool usage high (>80%)";
    } else if (usage >= 1.0f) {
        health.status = HealthStatus::UNHEALTHY;
        health.message = "Connection limit reached";
    } else {
        health.status = HealthStatus::HEALTHY;
    }

    return health;
}

/**
 * @brief Check memory usage
 */
inline ComponentHealth checkMemory(size_t used_mb, size_t limit_mb) {
    ComponentHealth health("memory");

    float usage = static_cast<float>(used_mb) / limit_mb;
    health.addMetric("used_mb", std::to_string(used_mb));
    health.addMetric("limit_mb", std::to_string(limit_mb));
    health.addMetric("usage_percent", std::to_string(static_cast<int>(usage * 100)));

    if (usage > 0.85f) {
        health.status = HealthStatus::DEGRADED;
        health.message = "Memory usage high (>85%)";
    } else if (usage >= 0.95f) {
        health.status = HealthStatus::UNHEALTHY;
        health.message = "Memory critical (>95%)";
    } else {
        health.status = HealthStatus::HEALTHY;
    }

    return health;
}

/**
 * @brief Check game tick performance
 */
inline ComponentHealth checkGameTick(double avg_tick_time_ms, double target_tick_time_ms) {
    ComponentHealth health("game_tick");

    float performance = target_tick_time_ms / avg_tick_time_ms;
    health.addMetric("avg_tick_ms", std::to_string(avg_tick_time_ms));
    health.addMetric("target_tick_ms", std::to_string(target_tick_time_ms));
    health.addMetric("performance_ratio", std::to_string(performance));

    if (avg_tick_time_ms > target_tick_time_ms * 1.5) {
        health.status = HealthStatus::DEGRADED;
        health.message = "Tick time 50% over target";
    } else if (avg_tick_time_ms > target_tick_time_ms * 2.0) {
        health.status = HealthStatus::UNHEALTHY;
        health.message = "Tick time 2x over target";
    } else {
        health.status = HealthStatus::HEALTHY;
    }

    return health;
}

/**
 * @brief Check network health
 */
inline ComponentHealth checkNetwork(bool accepting_connections, size_t error_rate_percent) {
    ComponentHealth health("network");

    health.addMetric("accepting_connections", accepting_connections ? "true" : "false");
    health.addMetric("error_rate_percent", std::to_string(error_rate_percent));

    if (!accepting_connections) {
        health.status = HealthStatus::UNHEALTHY;
        health.message = "Not accepting connections";
    } else if (error_rate_percent > 10) {
        health.status = HealthStatus::DEGRADED;
        health.message = "High error rate (>10%)";
    } else if (error_rate_percent > 25) {
        health.status = HealthStatus::UNHEALTHY;
        health.message = "Critical error rate (>25%)";
    } else {
        health.status = HealthStatus::HEALTHY;
    }

    return health;
}

} // namespace HealthChecks

} // namespace agar
