/**
 * @file network_server.hpp
 * @brief High-level network server orchestration
 * 
 * Orchestrates network operations by coordinating connection management,
 * protocol handling, and providing a unified interface for game logic.
 */

#pragma once

#include "agar_server/interfaces.hpp"
#include "agar_server/result.hpp"
#include "agar_server/data_types.hpp"
#include "agar_server/authentication.hpp"
#include "agar_server/request_validator.hpp"
#include "agar_server/health_check.hpp"
#include "agar_server/tls_config.hpp"
#include "agar_server/tls_context_manager.hpp"
#include "network/connection/connection_manager.hpp"
#include "network/protocol/protocol_handler.hpp"
#include "network/protocol/protocol.hpp"
#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>
#include <memory>
#include <atomic>
#include <mutex>

namespace agar {

/**
 * @brief Network server configuration
 */
struct NetworkServerConfig {
    uint16_t port = 7777;
    uint32_t max_connections = 100;
    std::string bind_address = "0.0.0.0";
    RateLimitConfig rate_limit_config;
    bool reuse_address = true;

    // TLS/SSL configuration (optional)
    std::optional<TlsConfig> tls_config;
    bool enable_tls = false;
};

/**
 * @brief Network server statistics
 */
struct NetworkServerStats {
    uint32_t active_connections = 0;
    uint32_t total_connections = 0;
    uint64_t total_messages_received = 0;
    uint64_t total_messages_sent = 0;
    uint64_t total_bytes_received = 0;
    uint64_t total_bytes_sent = 0;
    std::chrono::steady_clock::time_point start_time;

    // TLS statistics (only populated if TLS is enabled)
    std::optional<TlsStats> tls_stats;
};

/**
 * @brief Concrete implementation of network server
 * 
 * Orchestrates network operations by managing TCP server, connection management,
 * and protocol handling. Provides a unified interface for game logic interaction.
 */
class NetworkServer : public INetworkServer {
public:
    using JoinRequestHandler = std::function<void(uint32_t player_id, const std::string& player_name)>;
    using InputHandler = std::function<void(uint32_t player_id, const Input& input)>;
    using DisconnectHandler = std::function<void(uint32_t player_id)>;
    
    /**
     * @brief Create network server with dependency injection
     * @param io_context Boost.Asio IO context
     * @param connection_manager Injected connection manager
     * @param protocol_handler Injected protocol handler
     * @param config Server configuration
     */
    NetworkServer(boost::asio::io_context& io_context,
                  std::shared_ptr<IConnectionManager> connection_manager,
                  std::shared_ptr<IProtocolHandler> protocol_handler,
                  const NetworkServerConfig& config = {});
    
    /**
     * @brief Create network server (legacy constructor)
     * @param io_context Boost.Asio IO context
     * @param config Server configuration
     */
    NetworkServer(boost::asio::io_context& io_context, const NetworkServerConfig& config = {});
    
    ~NetworkServer();
    
    // INetworkServer interface
    Result<void> start(const ServerConfig& config) override;
    Result<void> stop() override;
    bool is_running() const override;
    Result<void> broadcast_message(const IMessage& message) override;
    Result<void> send_to_client(ClientId client_id, const IMessage& message) override;
    std::vector<ClientId> get_connected_clients() const override;
    size_t get_connection_count() const override;
    Result<void> disconnect_client(ClientId client_id, const std::string& reason = "") override;
    void set_connection_callback(std::function<void(ClientId)> callback) override;
    void set_disconnection_callback(std::function<void(ClientId)> callback) override;
    void set_message_callback(std::function<void(ClientId, const IMessage&)> callback) override;
    
    /**
     * @brief Send join accept message to client
     * @param player_id Target player ID
     * @param world_width World width
     * @param world_height World height
     * @return Result indicating success or error details
     */
    Result<void> sendJoinAccept(uint32_t playerId, uint16_t worldWidth, uint16_t worldHeight);
    
    /**
     * @brief Send snapshot delta to client
     * @param player_id Target player ID
     * @param delta Snapshot delta data
     * @param added_entities Added entities
     * @param removed_ids Removed entity IDs
     * @param updated_entities Updated entities
     * @return Result indicating success or error details
     */
    Result<void> send_snapshot_delta(uint32_t player_id, const SnapshotDelta& delta,
                                    const std::vector<EntityData>& added_entities,
                                    const std::vector<uint32_t>& removed_ids,
                                    const std::vector<EntityData>& updated_entities);
    
    /**
     * @brief Broadcast snapshot delta to all clients
     * @param delta Snapshot delta data
     * @param added_entities Added entities
     * @param removed_ids Removed entity IDs
     * @param updated_entities Updated entities
     * @return Result indicating success or error details
     */
    Result<void> broadcast_snapshot_delta(const SnapshotDelta& delta,
                                         const std::vector<EntityData>& added_entities,
                                         const std::vector<uint32_t>& removed_ids,
                                         const std::vector<EntityData>& updated_entities);
    
    /**
     * @brief Set handlers for game-specific events
     */
    void setJoinRequestHandler(JoinRequestHandler handler);
    void setInputHandler(InputHandler handler);
    void setDisconnectHandler(DisconnectHandler handler);
    
    /**
     * @brief Get network statistics
     */
    NetworkServerStats getStats() const;

    /**
     * @brief Get authentication manager
     */
    std::shared_ptr<AuthenticationManager> getAuthManager() const {
        return auth_manager_;
    }

    /**
     * @brief Get request validator
     */
    std::shared_ptr<RequestValidator> getRequestValidator() const {
        return request_validator_;
    }

    /**
     * @brief Get health check manager
     */
    std::shared_ptr<HealthCheckManager> getHealthCheckManager() const {
        return health_check_manager_;
    }

    /**
     * @brief Get overall system health
     */
    SystemHealth getHealth();

    /**
     * @brief Check if TLS is enabled
     */
    bool isTlsEnabled() const {
        return config_.enable_tls && tls_context_manager_ != nullptr;
    }

    /**
     * @brief Get TLS context manager (if TLS enabled)
     */
    std::shared_ptr<TlsContextManager> getTlsContextManager() const {
        return tls_context_manager_;
    }

    /**
     * @brief Get TLS statistics (if TLS enabled)
     */
    std::optional<TlsStats> getTlsStats() const {
        if (tls_context_manager_) {
            return tls_context_manager_->getStats();
        }
        return std::nullopt;
    }

private:
    boost::asio::io_context& io_context_;
    boost::asio::ip::tcp::acceptor acceptor_;
    NetworkServerConfig config_;
    
    std::shared_ptr<IConnectionManager> connection_manager_;
    std::shared_ptr<IProtocolHandler> protocol_handler_;

    // Production infrastructure
    std::shared_ptr<AuthenticationManager> auth_manager_;
    std::shared_ptr<RequestValidator> request_validator_;
    std::shared_ptr<HealthCheckManager> health_check_manager_;
    std::shared_ptr<TlsContextManager> tls_context_manager_;

    std::atomic<bool> running_;
    std::atomic<bool> stopping_;
    std::atomic<uint32_t> next_client_id_;
    
    // Event handlers
    std::function<void(ClientId)> connection_callback_;
    std::function<void(ClientId)> disconnection_callback_;
    std::function<void(ClientId, const IMessage&)> message_callback_;
    JoinRequestHandler join_request_handler_;
    InputHandler input_handler_;
    DisconnectHandler disconnect_handler_;
    
    // Statistics
    mutable std::mutex stats_mutex_;
    NetworkServerStats stats_;

    // World configuration for JoinAccept responses
    uint16_t world_width_ = 2000;
    uint16_t world_height_ = 2000;

    void setupHandlers();
    void setupHealthChecks();
    void startAccept();
    void handleAccept(boost::asio::ip::tcp::socket socket, const boost::system::error_code& error);
    void handleNewConnection(ClientId clientId);
    void handleConnectionMessage(ClientId clientId, const std::vector<uint8_t>& message);
    void handleConnectionDisconnect(ClientId clientId);
    void handleJoinRequest(ClientId clientId, const JoinRequest& request);
    void handleInput(ClientId clientId, const Input& input);

    // TLS-specific handlers
    void handleTlsHandshake(
        std::shared_ptr<boost::asio::ssl::stream<boost::asio::ip::tcp::socket>> ssl_stream,
        ClientId clientId,
        const boost::system::error_code& error
    );
    Result<void> initializeTls();
    
    ClientId generateClientId();
    
    // Helper functions for handleAccept refactoring
    bool shouldRejectConnection(const boost::system::error_code& error);
    bool isConnectionLimitReached();
    void rejectConnectionDueToLimit(boost::asio::ip::tcp::socket& socket);
    void logNewConnection(const boost::asio::ip::tcp::socket& socket, ClientId clientId);
    bool createAndStartConnection(boost::asio::ip::tcp::socket socket, ClientId clientId);
    void finalizeConnectionSetup(ClientId clientId);
};

} // namespace agar