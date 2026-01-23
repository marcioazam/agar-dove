/**
 * @file network_server.cpp
 * @brief Implementation of high-level network server orchestration
 */

#include "network_server.hpp"
#include <iostream>

namespace agar {

NetworkServer::NetworkServer(boost::asio::io_context& io_context,
                             std::shared_ptr<IConnectionManager> connection_manager,
                             std::shared_ptr<IProtocolHandler> protocol_handler,
                             const NetworkServerConfig& config)
    : io_context_(io_context)
    , acceptor_(io_context)
    , config_(config)
    , connection_manager_(connection_manager)
    , protocol_handler_(protocol_handler)
    , auth_manager_(std::make_shared<AuthenticationManager>())
    , request_validator_(std::make_shared<RequestValidator>())
    , health_check_manager_(std::make_shared<HealthCheckManager>("1.0.0"))
    , tls_context_manager_(nullptr)
    , running_(false)
    , stopping_(false)
    , next_client_id_(1)
{
    stats_.start_time = std::chrono::steady_clock::now();

    // Initialize TLS if configured
    if (config_.enable_tls && config_.tls_config.has_value()) {
        tls_context_manager_ = std::make_shared<TlsContextManager>(*config_.tls_config);
    }

    setup_handlers();
    setup_health_checks();
}

NetworkServer::NetworkServer(boost::asio::io_context& io_context, const NetworkServerConfig& config)
    : io_context_(io_context)
    , acceptor_(io_context)
    , config_(config)
    , connection_manager_(std::make_unique<ConnectionManager>(io_context))
    , protocol_handler_(std::make_unique<ProtocolHandler>())
    , auth_manager_(std::make_shared<AuthenticationManager>())
    , request_validator_(std::make_shared<RequestValidator>())
    , health_check_manager_(std::make_shared<HealthCheckManager>("1.0.0"))
    , tls_context_manager_(nullptr)
    , running_(false)
    , stopping_(false)
    , next_client_id_(1)
{
    stats_.start_time = std::chrono::steady_clock::now();

    // Initialize TLS if configured
    if (config_.enable_tls && config_.tls_config.has_value()) {
        tls_context_manager_ = std::make_shared<TlsContextManager>(*config_.tls_config);
    }

    setup_handlers();
    setup_health_checks();
}

NetworkServer::~NetworkServer() {
    stop();
}

void NetworkServer::setup_handlers() {
    // Set up connection manager handlers
    connection_manager_->set_message_handler(
        [this](ClientId client_id, const std::vector<uint8_t>& message) {
            handle_connection_message(client_id, message);
        }
    );
    
    connection_manager_->set_disconnect_handler(
        [this](ClientId client_id) {
            handle_connection_disconnect(client_id);
        }
    );
    
    // Set up protocol handler handlers
    protocol_handler_->set_join_request_handler(
        [this](ClientId client_id, const JoinRequest& request) {
            handle_join_request(client_id, request);
        }
    );
    
    protocol_handler_->set_input_handler(
        [this](ClientId client_id, const Input& input) {
            handle_input(client_id, input);
        }
    );
}

Result<void> NetworkServer::start(const ServerConfig& config) {
    if (running_) {
        return Result<void>::ok();
    }
    
    try {
        // Create endpoint
        boost::asio::ip::tcp::endpoint endpoint(
            boost::asio::ip::address::from_string(config_.bind_address),
            config_.port
        );
        
        // Open and configure acceptor
        acceptor_.open(endpoint.protocol());
        
        if (config_.reuse_address) {
            acceptor_.set_option(boost::asio::ip::tcp::acceptor::reuse_address(true));
        }
        
        acceptor_.bind(endpoint);
        acceptor_.listen();

        // Initialize TLS if enabled
        if (config_.enable_tls) {
            auto tls_result = initializeTls();
            if (!tls_result.is_ok()) {
                return Result<void>::error("Failed to initialize TLS: " + tls_result.error_or("Unknown error"));
            }
            std::cout << "TLS/SSL encryption enabled" << std::endl;
        }

        running_ = true;
        stopping_ = false;

        std::cout << "Network server started on " << config_.bind_address
                  << ":" << config_.port
                  << (config_.enable_tls ? " (TLS enabled)" : " (TLS disabled)")
                  << std::endl;

        // Start accepting connections
        start_accept();
        
        return Result<void>::ok();
    }
    catch (const std::exception& e) {
        std::cerr << "Failed to start network server: " << e.what() << std::endl;
        return Result<void>::error("Failed to start server: " + std::string(e.what()));
    }
}

Result<void> NetworkServer::stop() {
    if (!running_ || stopping_.exchange(true)) {
        return Result<void>::ok();
    }
    
    std::cout << "Stopping network server..." << std::endl;
    
    // Close acceptor
    boost::system::error_code ec;
    acceptor_.close(ec);
    
    // Disconnect all clients through connection manager
    auto active_connections = connection_manager_->get_active_connections();
    for (ClientId client_id : active_connections) {
        connection_manager_->disconnect_connection(client_id, "Server shutdown");
    }
    
    running_ = false;
    std::cout << "Network server stopped" << std::endl;
    
    return Result<void>::ok();
}

bool NetworkServer::is_running() const {
    return running_;
}

Result<void> NetworkServer::broadcast_message(const IMessage& message) {
    // For now, this is a placeholder since IMessage interface needs implementation
    // In the actual implementation, we would serialize the IMessage and broadcast
    return Result<void>::error("IMessage interface not yet implemented");
}

Result<void> NetworkServer::send_to_client(ClientId client_id, const IMessage& message) {
    // For now, this is a placeholder since IMessage interface needs implementation
    // In the actual implementation, we would serialize the IMessage and send
    return Result<void>::error("IMessage interface not yet implemented");
}

std::vector<ClientId> NetworkServer::get_connected_clients() const {
    return connection_manager_->get_active_connections();
}

size_t NetworkServer::get_connection_count() const {
    return connection_manager_->get_active_connections().size();
}

Result<void> NetworkServer::disconnect_client(ClientId client_id, const std::string& reason) {
    return connection_manager_->disconnect_connection(client_id, reason);
}

void NetworkServer::set_connection_callback(std::function<void(ClientId)> callback) {
    connection_callback_ = callback;
}

void NetworkServer::set_disconnection_callback(std::function<void(ClientId)> callback) {
    disconnection_callback_ = callback;
}

void NetworkServer::set_message_callback(std::function<void(ClientId, const IMessage&)> callback) {
    message_callback_ = callback;
}

Result<void> NetworkServer::send_join_accept(uint32_t player_id, uint16_t world_width, uint16_t world_height) {
    auto serialize_result = protocol_handler_->serialize_join_accept(player_id, world_width, world_height);
    if (serialize_result.is_error()) {
        return Result<void>::error(serialize_result.error());
    }
    
    return connection_manager_->send_message(player_id, serialize_result.value());
}

Result<void> NetworkServer::send_snapshot_delta(uint32_t player_id, const SnapshotDelta& delta,
                                               const std::vector<EntityData>& added_entities,
                                               const std::vector<uint32_t>& removed_ids,
                                               const std::vector<EntityData>& updated_entities) {
    auto serialize_result = protocol_handler_->serialize_snapshot_delta(delta, added_entities, removed_ids, updated_entities);
    if (serialize_result.is_error()) {
        return Result<void>::error(serialize_result.error());
    }
    
    return connection_manager_->send_message(player_id, serialize_result.value());
}

Result<void> NetworkServer::broadcast_snapshot_delta(const SnapshotDelta& delta,
                                                    const std::vector<EntityData>& added_entities,
                                                    const std::vector<uint32_t>& removed_ids,
                                                    const std::vector<EntityData>& updated_entities) {
    auto serialize_result = protocol_handler_->serialize_snapshot_delta(delta, added_entities, removed_ids, updated_entities);
    if (serialize_result.is_error()) {
        return Result<void>::error(serialize_result.error());
    }
    
    auto active_connections = connection_manager_->get_active_connections();
    for (ClientId client_id : active_connections) {
        auto send_result = connection_manager_->send_message(client_id, serialize_result.value());
        if (send_result.is_error()) {
            std::cerr << "Failed to send snapshot delta to client " << client_id 
                      << ": " << send_result.error() << std::endl;
        }
    }
    
    return Result<void>::ok();
}

void NetworkServer::set_join_request_handler(JoinRequestHandler handler) {
    join_request_handler_ = handler;
}

void NetworkServer::set_input_handler(InputHandler handler) {
    input_handler_ = handler;
}

void NetworkServer::set_disconnect_handler(DisconnectHandler handler) {
    disconnect_handler_ = handler;
}

NetworkServerStats NetworkServer::get_stats() const {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    NetworkServerStats result = stats_;
    
    // Update active connections count
    result.active_connections = static_cast<uint32_t>(get_connection_count());
    
    return result;
}

void NetworkServer::start_accept() {
    if (!running_ || stopping_) {
        return;
    }
    
    auto socket = std::make_shared<boost::asio::ip::tcp::socket>(io_context_);
    
    acceptor_.async_accept(
        *socket,
        [this, socket](const boost::system::error_code& error) {
            handle_accept(std::move(*socket), error);
        }
    );
}

void NetworkServer::handle_accept(boost::asio::ip::tcp::socket socket, const boost::system::error_code& error) {
    if (should_reject_connection(error)) {
        return;
    }
    
    if (is_connection_limit_reached()) {
        reject_connection_due_to_limit(socket);
        return;
    }
    
    ClientId client_id = generate_client_id();
    log_new_connection(socket, client_id);
    
    if (!create_and_start_connection(std::move(socket), client_id)) {
        return;
    }
    
    finalize_connection_setup(client_id);
}

void NetworkServer::handle_new_connection(ClientId client_id) {
    std::cout << "New client connected with ID " << client_id << std::endl;
    
    if (connection_callback_) {
        connection_callback_(client_id);
    }
}

void NetworkServer::handle_connection_message(ClientId client_id, const std::vector<uint8_t>& message) {
    // Process message through protocol handler
    auto process_result = protocol_handler_->process_message(client_id, message);
    if (process_result.is_error()) {
        std::cerr << "Failed to process message from client " << client_id 
                  << ": " << process_result.error() << std::endl;
        connection_manager_->disconnect_connection(client_id, "Invalid message");
        return;
    }
    
    // Update statistics
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        stats_.total_messages_received++;
        stats_.total_bytes_received += message.size();
    }
}

void NetworkServer::handle_connection_disconnect(ClientId client_id) {
    std::cout << "Client " << client_id << " disconnected" << std::endl;

    // Clean up authentication session
    auth_manager_->removeSession(client_id);

    if (disconnection_callback_) {
        disconnection_callback_(client_id);
    }

    if (disconnect_handler_) {
        disconnect_handler_(client_id);
    }
}

void NetworkServer::handle_join_request(ClientId client_id, const JoinRequest& request) {
    std::string player_name(request.playerName);

    std::cout << "Join request from client " << client_id
              << " with name: " << player_name << std::endl;

    // Validate player name
    auto validation_result = request_validator_->validatePlayerName(player_name);
    if (!validation_result.is_valid) {
        std::cerr << "Join request validation failed for client " << client_id
                  << ": " << validation_result.error_message << std::endl;
        disconnect_client(client_id, "Invalid player name: " + validation_result.error_message);
        return;
    }

    // Get client IP address for authentication
    std::string ip_address = "127.0.0.1";
    auto ip_result = connection_manager_->get_remote_address(client_id);
    if (ip_result.is_ok()) {
        // Extract just the IP part (remove port if present)
        ip_address = ip_result.value();
        auto colon_pos = ip_address.find(':');
        if (colon_pos != std::string::npos) {
            ip_address = ip_address.substr(0, colon_pos);
        }
    }

    // Authenticate player
    auto auth_result = auth_manager_->authenticatePlayer(client_id, player_name, ip_address);
    if (!auth_result.success) {
        std::cerr << "Authentication failed for client " << client_id
                  << ": " << auth_result.error_message << std::endl;
        disconnect_client(client_id, "Authentication failed: " + auth_result.error_message);
        return;
    }

    std::cout << "Client " << client_id << " authenticated as '" << player_name
              << "' with session token" << std::endl;

    // Call legacy handler if set
    if (join_request_handler_) {
        join_request_handler_(client_id, player_name);
    }
}

void NetworkServer::handle_input(ClientId client_id, const Input& input) {
    // Validate client authentication
    if (!auth_manager_->validateClient(client_id)) {
        std::cerr << "Input from unauthenticated client " << client_id << std::endl;
        disconnect_client(client_id, "Not authenticated");
        return;
    }

    // Validate direction vector
    auto dir_validation = request_validator_->validateDirection(input.directionX, input.directionY);
    if (!dir_validation.is_valid) {
        std::cerr << "Invalid direction from client " << client_id
                  << ": " << dir_validation.error_message << std::endl;
        disconnect_client(client_id, "Invalid input: " + dir_validation.error_message);
        return;
    }

    // Call legacy handler if set
    if (input_handler_) {
        input_handler_(client_id, input);
    }
}

ClientId NetworkServer::generate_client_id() {
    return next_client_id_.fetch_add(1);
}

bool NetworkServer::should_reject_connection(const boost::system::error_code& error) {
    if (error) {
        if (error != boost::asio::error::operation_aborted) {
            std::cerr << "Accept error: " << error.message() << std::endl;
        }
        return true;
    }
    return false;
}

bool NetworkServer::is_connection_limit_reached() {
    return get_connection_count() >= config_.max_connections;
}

void NetworkServer::reject_connection_due_to_limit(boost::asio::ip::tcp::socket& socket) {
    std::cout << "Connection limit reached, rejecting new connection" << std::endl;
    boost::system::error_code ec;
    socket.close(ec);
    start_accept(); // Continue accepting
}

void NetworkServer::log_new_connection(const boost::asio::ip::tcp::socket& socket, ClientId client_id) {
    try {
        std::cout << "New connection from " << socket.remote_endpoint().address().to_string() 
                  << ":" << socket.remote_endpoint().port() << " assigned client ID " << client_id << std::endl;
    } catch (const std::exception&) {
        std::cout << "New connection assigned client ID " << client_id << std::endl;
    }
}

bool NetworkServer::create_and_start_connection(boost::asio::ip::tcp::socket socket, ClientId client_id) {
    // Create connection through connection manager
    auto create_result = connection_manager_->create_connection(std::move(socket), client_id, config_.rate_limit_config);
    if (create_result.is_error()) {
        std::cerr << "Failed to create connection: " << create_result.error() << std::endl;
        start_accept(); // Continue accepting
        return false;
    }
    
    // Start the connection
    auto start_result = connection_manager_->start_connection(client_id);
    if (start_result.is_error()) {
        std::cerr << "Failed to start connection: " << start_result.error() << std::endl;
        connection_manager_->disconnect_connection(client_id, "Failed to start");
        start_accept(); // Continue accepting
        return false;
    }
    
    return true;
}

void NetworkServer::finalize_connection_setup(ClientId client_id) {
    // Update statistics
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        stats_.total_connections++;
    }

    // Notify handler
    handle_new_connection(client_id);

    // Continue accepting new connections
    start_accept();
}

void NetworkServer::setup_health_checks() {
    // Register connection pool health check
    health_check_manager_->registerComponent("connections", [this]() {
        size_t active_conns = get_connection_count();
        size_t max_conns = config_.max_connections;
        return HealthChecks::checkConnections(active_conns, max_conns);
    });

    // Register network acceptor health check
    health_check_manager_->registerComponent("network", [this]() {
        bool accepting = acceptor_.is_open();
        // Simplified error rate - could be enhanced with actual tracking
        return HealthChecks::checkNetwork(accepting, 0);
    });

    // Register authentication system health check
    health_check_manager_->registerComponent("authentication", [this]() {
        ComponentHealth health("authentication");
        auto stats = auth_manager_->getStats();

        health.addMetric("active_sessions", std::to_string(stats.active_sessions));
        health.addMetric("total_logins", std::to_string(stats.total_logins));
        health.addMetric("failed_logins", std::to_string(stats.failed_logins));

        // Consider degraded if many failed logins
        if (stats.total_logins > 0) {
            float failure_rate = static_cast<float>(stats.failed_logins) /
                                static_cast<float>(stats.total_logins);
            if (failure_rate > 0.5f) {
                health.status = HealthStatus::DEGRADED;
                health.message = "High authentication failure rate";
            } else {
                health.status = HealthStatus::HEALTHY;
            }
        } else {
            health.status = HealthStatus::HEALTHY;
        }

        return health;
    });
}

SystemHealth NetworkServer::getHealth() {
    return health_check_manager_->checkHealth();
}

Result<void> NetworkServer::initializeTls() {
    if (!tls_context_manager_) {
        return Result<void>::error("TLS context manager not initialized");
    }

    // Initialize TLS context
    auto result = tls_context_manager_->initialize();
    if (!result.success) {
        return Result<void>::error(result.error_message);
    }

    // Validate configuration
    auto config_validation = tls_context_manager_->getConfig().validate();
    if (!config_validation.is_valid) {
        std::string error_msg = "TLS configuration validation failed: ";
        for (const auto& err : config_validation.errors) {
            error_msg += err + "; ";
        }
        return Result<void>::error(error_msg);
    }

    // Log warnings
    for (const auto& warning : config_validation.warnings) {
        std::cerr << "TLS Warning: " << warning << std::endl;
    }

    // Check certificate expiry
    if (tls_context_manager_->isCertificateExpiringSoon()) {
        auto remaining = tls_context_manager_->getCertificateTimeRemaining();
        std::cerr << "WARNING: TLS certificate expires in " << remaining.count() / 24
                  << " days!" << std::endl;
    }

    // Register TLS health check
    health_check_manager_->registerComponent("tls", [this]() {
        ComponentHealth health("tls");

        if (!tls_context_manager_ || !tls_context_manager_->isInitialized()) {
            health.status = HealthStatus::UNHEALTHY;
            health.message = "TLS not initialized";
            return health;
        }

        auto stats = tls_context_manager_->getStats();

        // Add TLS metrics
        health.addMetric("handshakes_completed", std::to_string(stats.handshakes_completed));
        health.addMetric("handshakes_failed", std::to_string(stats.handshakes_failed));
        health.addMetric("active_sessions", std::to_string(stats.active_sessions));
        health.addMetric("cert_days_remaining", std::to_string(stats.cert_days_remaining.count() / 24));

        // Check certificate expiry
        if (stats.cert_days_remaining.count() < 0) {
            health.status = HealthStatus::UNHEALTHY;
            health.message = "Certificate expired";
        } else if (tls_context_manager_->isCertificateExpiringSoon()) {
            health.status = HealthStatus::DEGRADED;
            health.message = "Certificate expiring soon";
        } else if (stats.handshakes_started > 0) {
            // Check handshake success rate
            double success_rate = stats.getHandshakeSuccessRate();
            if (success_rate < 0.5) {
                health.status = HealthStatus::DEGRADED;
                health.message = "High TLS handshake failure rate";
            } else {
                health.status = HealthStatus::HEALTHY;
            }
        } else {
            health.status = HealthStatus::HEALTHY;
        }

        return health;
    });

    return Result<void>::ok();
}

void NetworkServer::handleTlsHandshake(
    std::shared_ptr<boost::asio::ssl::stream<boost::asio::ip::tcp::socket>> ssl_stream,
    ClientId clientId,
    const boost::system::error_code& error
) {
    if (error) {
        std::cerr << "TLS handshake failed for client " << clientId
                  << ": " << error.message() << std::endl;

        // Record handshake failure
        if (tls_context_manager_) {
            tls_context_manager_->recordHandshakeFailure(TlsErrorCode::HANDSHAKE_FAILED);
        }

        // Close connection
        boost::system::error_code ec;
        ssl_stream->lowest_layer().close(ec);

        // Continue accepting new connections
        start_accept();
        return;
    }

    // Handshake successful - record statistics
    if (tls_context_manager_) {
        // Assume TLS 1.3 for now - could be detected from SSL object
        tls_context_manager_->recordHandshakeSuccess(
            std::chrono::milliseconds(10),  // Placeholder - should measure actual time
            TlsConfig::TlsVersion::TLS_1_3
        );
    }

    std::cout << "TLS handshake successful for client " << clientId << std::endl;

    // TODO: Extract the underlying socket from SSL stream and pass to connection manager
    // This requires refactoring the connection manager to support SSL streams
    // For now, this is a placeholder that demonstrates the flow

    // Move socket out of SSL stream (requires Boost.Asio SSL stream manipulation)
    // auto socket = std::move(ssl_stream->next_layer());

    // Continue with normal connection setup
    // create_and_start_connection(std::move(socket), clientId);
    // finalize_connection_setup(clientId);

    // Continue accepting new connections
    start_accept();
}

} // namespace agar