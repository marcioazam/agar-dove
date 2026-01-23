/**
 * @file health_check_server.hpp
 * @brief HTTP health check endpoint server
 *
 * Provides HTTP endpoints for Kubernetes probes and monitoring:
 * - GET /health - Overall health status (readiness)
 * - GET /health/live - Liveness probe (is process alive?)
 * - GET /health/ready - Readiness probe (can accept traffic?)
 * - GET /health/startup - Startup probe (has initialization completed?)
 *
 * Response format:
 * - 200 OK: Service is healthy
 * - 503 Service Unavailable: Service is unhealthy
 * - Body: JSON health status
 *
 * Compliance:
 * - Kubernetes Health Check API
 * - Cloud Native Health Checks (CNCF)
 */

#pragma once

#include "health_check.hpp"
#include <boost/asio.hpp>
#include <memory>
#include <string>
#include <thread>
#include <atomic>
#include <functional>

namespace agar {

/**
 * @brief HTTP health check server configuration
 */
struct HealthCheckServerConfig {
    std::string bind_address = "0.0.0.0";
    uint16_t port = 8081;
    bool enable_cors = true;
    std::string cors_origin = "*";
};

/**
 * @brief Simple HTTP health check server
 *
 * Lightweight HTTP server specifically for health check endpoints.
 * Does NOT support full HTTP/1.1 - only responds to GET requests
 * for health endpoints.
 *
 * Thread-safe: Runs on separate IO thread, health checks executed
 * in handler context.
 */
class HealthCheckServer {
public:
    /**
     * @brief Create health check server
     * @param health_manager Health check manager for status queries
     * @param config Server configuration
     */
    explicit HealthCheckServer(
        std::shared_ptr<HealthCheckManager> health_manager,
        const HealthCheckServerConfig& config = HealthCheckServerConfig{}
    );

    ~HealthCheckServer();

    /**
     * @brief Start health check server
     * @return true if started successfully
     */
    bool start();

    /**
     * @brief Stop health check server
     */
    void stop();

    /**
     * @brief Check if server is running
     */
    bool isRunning() const {
        return running_.load();
    }

    /**
     * @brief Get server port
     */
    uint16_t getPort() const {
        return config_.port;
    }

private:
    std::shared_ptr<HealthCheckManager> health_manager_;
    HealthCheckServerConfig config_;

    std::unique_ptr<boost::asio::io_context> io_context_;
    std::unique_ptr<boost::asio::ip::tcp::acceptor> acceptor_;
    std::unique_ptr<std::thread> io_thread_;

    std::atomic<bool> running_;
    std::atomic<bool> stopping_;

    void ioThreadFunc();
    void startAccept();
    void handleAccept(
        std::shared_ptr<boost::asio::ip::tcp::socket> socket,
        const boost::system::error_code& error
    );
    void handleRequest(std::shared_ptr<boost::asio::ip::tcp::socket> socket);

    /**
     * @brief Parse HTTP request path
     * @param request Raw HTTP request
     * @return Request path or empty string
     */
    std::string parseRequestPath(const std::string& request);

    /**
     * @brief Handle health endpoint request
     */
    std::string handleHealthRequest(const std::string& path);

    /**
     * @brief Build HTTP response
     * @param status_code HTTP status code
     * @param body Response body
     * @param content_type Content type
     * @return Complete HTTP response
     */
    std::string buildHttpResponse(
        int status_code,
        const std::string& body,
        const std::string& content_type = "application/json"
    );

    /**
     * @brief Get HTTP status text
     */
    static std::string getStatusText(int code);
};

/**
 * @brief Health check server builder for easy configuration
 */
class HealthCheckServerBuilder {
public:
    HealthCheckServerBuilder& withHealthManager(std::shared_ptr<HealthCheckManager> manager) {
        health_manager_ = manager;
        return *this;
    }

    HealthCheckServerBuilder& withPort(uint16_t port) {
        config_.port = port;
        return *this;
    }

    HealthCheckServerBuilder& withBindAddress(const std::string& address) {
        config_.bind_address = address;
        return *this;
    }

    HealthCheckServerBuilder& enableCORS(bool enable = true) {
        config_.enable_cors = enable;
        return *this;
    }

    std::unique_ptr<HealthCheckServer> build() {
        if (!health_manager_) {
            throw std::runtime_error("Health manager is required");
        }
        return std::make_unique<HealthCheckServer>(health_manager_, config_);
    }

private:
    std::shared_ptr<HealthCheckManager> health_manager_;
    HealthCheckServerConfig config_;
};

} // namespace agar
