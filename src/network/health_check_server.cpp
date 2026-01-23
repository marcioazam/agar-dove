/**
 * @file health_check_server.cpp
 * @brief Implementation of HTTP health check server
 */

#include "agar_server/health_check_server.hpp"
#include <iostream>
#include <sstream>

namespace agar {

HealthCheckServer::HealthCheckServer(
    std::shared_ptr<HealthCheckManager> health_manager,
    const HealthCheckServerConfig& config
)
    : health_manager_(health_manager)
    , config_(config)
    , running_(false)
    , stopping_(false)
{}

HealthCheckServer::~HealthCheckServer() {
    stop();
}

bool HealthCheckServer::start() {
    if (running_.load()) {
        return true;
    }

    try {
        // Create IO context
        io_context_ = std::make_unique<boost::asio::io_context>();

        // Create endpoint
        boost::asio::ip::tcp::endpoint endpoint(
            boost::asio::ip::make_address(config_.bind_address),
            config_.port
        );

        // Create acceptor
        acceptor_ = std::make_unique<boost::asio::ip::tcp::acceptor>(*io_context_);
        acceptor_->open(endpoint.protocol());
        acceptor_->set_option(boost::asio::ip::tcp::acceptor::reuse_address(true));
        acceptor_->bind(endpoint);
        acceptor_->listen();

        std::cout << "Health check server listening on "
                  << config_.bind_address << ":" << config_.port << std::endl;

        running_ = true;
        stopping_ = false;

        // Start accepting connections
        startAccept();

        // Start IO thread
        io_thread_ = std::make_unique<std::thread>([this]() { ioThreadFunc(); });

        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "Failed to start health check server: " << e.what() << std::endl;
        return false;
    }
}

void HealthCheckServer::stop() {
    if (!running_.load() || stopping_.exchange(true)) {
        return;
    }

    std::cout << "Stopping health check server..." << std::endl;

    // Close acceptor
    if (acceptor_) {
        boost::system::error_code ec;
        acceptor_->close(ec);
    }

    // Stop IO context
    if (io_context_) {
        io_context_->stop();
    }

    // Wait for IO thread
    if (io_thread_ && io_thread_->joinable()) {
        io_thread_->join();
    }

    running_ = false;
    std::cout << "Health check server stopped" << std::endl;
}

void HealthCheckServer::ioThreadFunc() {
    try {
        io_context_->run();
    }
    catch (const std::exception& e) {
        std::cerr << "Health check server IO thread error: " << e.what() << std::endl;
    }
}

void HealthCheckServer::startAccept() {
    if (!running_.load() || stopping_.load()) {
        return;
    }

    auto socket = std::make_shared<boost::asio::ip::tcp::socket>(*io_context_);

    acceptor_->async_accept(
        *socket,
        [this, socket](const boost::system::error_code& error) {
            handleAccept(socket, error);
        }
    );
}

void HealthCheckServer::handleAccept(
    std::shared_ptr<boost::asio::ip::tcp::socket> socket,
    const boost::system::error_code& error
) {
    if (error) {
        if (error != boost::asio::error::operation_aborted) {
            std::cerr << "Health check accept error: " << error.message() << std::endl;
        }
        return;
    }

    // Handle request synchronously (simple HTTP health checks don't need async)
    handleRequest(socket);

    // Continue accepting
    startAccept();
}

void HealthCheckServer::handleRequest(std::shared_ptr<boost::asio::ip::tcp::socket> socket) {
    try {
        // Read request (simplified - only first line matters for health checks)
        boost::asio::streambuf request_buf;
        boost::system::error_code error;

        // Read until double CRLF (end of headers)
        boost::asio::read_until(*socket, request_buf, "\r\n\r\n", error);

        if (error && error != boost::asio::error::eof) {
            return;
        }

        // Convert to string
        std::string request{
            boost::asio::buffers_begin(request_buf.data()),
            boost::asio::buffers_end(request_buf.data())
        };

        // Parse request path
        std::string path = parseRequestPath(request);

        // Handle health request
        std::string response_body = handleHealthRequest(path);

        // Determine status code based on path
        int status_code = 200;
        if (path == "/health" || path == "/health/ready") {
            auto health = health_manager_->checkHealth();
            status_code = health.getHTTPStatusCode();
        }

        // Build and send response
        std::string response = buildHttpResponse(status_code, response_body);

        boost::asio::write(*socket, boost::asio::buffer(response), error);

        // Close socket
        socket->shutdown(boost::asio::ip::tcp::socket::shutdown_both, error);
        socket->close(error);
    }
    catch (const std::exception& e) {
        std::cerr << "Health check request error: " << e.what() << std::endl;
    }
}

std::string HealthCheckServer::parseRequestPath(const std::string& request) {
    // Parse first line: GET /path HTTP/1.1
    size_t method_end = request.find(' ');
    if (method_end == std::string::npos) {
        return "/";
    }

    size_t path_start = method_end + 1;
    size_t path_end = request.find(' ', path_start);
    if (path_end == std::string::npos) {
        return "/";
    }

    std::string path = request.substr(path_start, path_end - path_start);

    // Remove query string if present
    size_t query_pos = path.find('?');
    if (query_pos != std::string::npos) {
        path = path.substr(0, query_pos);
    }

    return path;
}

std::string HealthCheckServer::handleHealthRequest(const std::string& path) {
    if (path == "/health" || path == "/health/ready") {
        // Readiness probe
        auto health = health_manager_->checkHealth();
        return health.toJSON();
    }
    else if (path == "/health/live") {
        // Liveness probe (always returns healthy if we can respond)
        auto status = health_manager_->getLiveness();
        std::ostringstream json;
        json << "{\"status\":\"HEALTHY\",\"probe\":\"liveness\"}";
        return json.str();
    }
    else if (path == "/health/startup") {
        // Startup probe
        auto status = health_manager_->getStartup();
        std::ostringstream json;
        json << "{\"status\":\"" << (status == HealthStatus::HEALTHY ? "HEALTHY" : "UNHEALTHY")
             << "\",\"probe\":\"startup\"}";
        return json.str();
    }
    else if (path == "/") {
        // Root - redirect to /health
        return "{\"message\":\"Health check endpoints available at /health, /health/live, /health/ready, /health/startup\"}";
    }
    else {
        // Unknown path
        return "{\"error\":\"Not found\",\"path\":\"" + path + "\"}";
    }
}

std::string HealthCheckServer::buildHttpResponse(
    int status_code,
    const std::string& body,
    const std::string& content_type
) {
    std::ostringstream response;

    // Status line
    response << "HTTP/1.1 " << status_code << " " << getStatusText(status_code) << "\r\n";

    // Headers
    response << "Content-Type: " << content_type << "\r\n";
    response << "Content-Length: " << body.size() << "\r\n";
    response << "Connection: close\r\n";

    // CORS headers
    if (config_.enable_cors) {
        response << "Access-Control-Allow-Origin: " << config_.cors_origin << "\r\n";
        response << "Access-Control-Allow-Methods: GET, OPTIONS\r\n";
        response << "Access-Control-Allow-Headers: Content-Type\r\n";
    }

    response << "\r\n";

    // Body
    response << body;

    return response.str();
}

std::string HealthCheckServer::getStatusText(int code) {
    switch (code) {
        case 200: return "OK";
        case 404: return "Not Found";
        case 500: return "Internal Server Error";
        case 503: return "Service Unavailable";
        default: return "Unknown";
    }
}

} // namespace agar
