/**
 * @file network_module_factory.hpp
 * @brief Factory for creating network components with dependency injection
 * 
 * Provides factory functions for creating network components with proper
 * dependency injection and interface-based design.
 */

#pragma once

#include "../../include/agar_server/interfaces.hpp"
#include "../../include/agar_server/di_container.hpp"
#include "../../include/agar_server/result.hpp"
#include "connection_manager.hpp"
#include "protocol_handler.hpp"
#include "network_server.hpp"
#include <boost/asio.hpp>
#include <memory>

namespace agar {

/**
 * @brief Factory for creating network components with dependency injection
 */
class NetworkModuleFactory {
public:
    /**
     * @brief Register network components in DI container
     * @param container DI container to register components in
     * @param io_context Boost.Asio IO context for network operations
     * @param config Network server configuration
     * @return Result indicating success or error details
     */
    static Result<void> register_network_components(DIContainer& container,
                                                   boost::asio::io_context& io_context,
                                                   const NetworkServerConfig& config = {}) {
        try {
            // Register IConnectionManager with ConnectionManager implementation
            container.register_factory<IConnectionManager>(
                [&io_context]() -> Result<std::shared_ptr<IConnectionManager>, DIError> {
                    try {
                        auto manager = std::make_shared<ConnectionManager>(io_context);
                        return std::static_pointer_cast<IConnectionManager>(manager);
                    } catch (const std::exception& e) {
                        return DIError{DIError::Type::FACTORY_FAILED,
                                     std::string("Failed to create ConnectionManager: ") + e.what(),
                                     "IConnectionManager"};
                    }
                },
                DIContainer::Lifetime::SINGLETON
            );
            
            // Register IProtocolHandler with ProtocolHandler implementation
            container.register_factory<IProtocolHandler>(
                []() -> Result<std::shared_ptr<IProtocolHandler>, DIError> {
                    try {
                        auto handler = std::make_shared<ProtocolHandler>();
                        return std::static_pointer_cast<IProtocolHandler>(handler);
                    } catch (const std::exception& e) {
                        return DIError{DIError::Type::FACTORY_FAILED,
                                     std::string("Failed to create ProtocolHandler: ") + e.what(),
                                     "IProtocolHandler"};
                    }
                },
                DIContainer::Lifetime::SINGLETON
            );
            
            // Register INetworkServer with NetworkServer implementation
            container.register_factory<INetworkServer>(
                [&io_context, config]() -> Result<std::shared_ptr<INetworkServer>, DIError> {
                    try {
                        auto server = std::make_shared<NetworkServer>(io_context, config);
                        return std::static_pointer_cast<INetworkServer>(server);
                    } catch (const std::exception& e) {
                        return DIError{DIError::Type::FACTORY_FAILED,
                                     std::string("Failed to create NetworkServer: ") + e.what(),
                                     "INetworkServer"};
                    }
                },
                DIContainer::Lifetime::SINGLETON
            );
            
            return Result<void>::ok();
        } catch (const std::exception& e) {
            return Result<void>::error("Failed to register network components: " + std::string(e.what()));
        }
    }
    
    /**
     * @brief Create a complete network system with dependency injection
     * @param container DI container with registered components
     * @return Result containing configured network server or error
     */
    static Result<std::shared_ptr<INetworkServer>> create_network_system(DIContainer& container) {
        // Resolve network server (which will automatically resolve its dependencies)
        auto server_result = container.resolve<INetworkServer>();
        if (server_result.is_error()) {
            return Result<std::shared_ptr<INetworkServer>>::error(
                "Failed to resolve network server: " + server_result.error().message);
        }
        
        return server_result;
    }
    
    /**
     * @brief Create connection manager with dependency injection
     * @param container DI container with registered components
     * @return Result containing connection manager or error
     */
    static Result<std::shared_ptr<IConnectionManager>> create_connection_manager(DIContainer& container) {
        auto manager_result = container.resolve<IConnectionManager>();
        if (manager_result.is_error()) {
            return Result<std::shared_ptr<IConnectionManager>>::error(
                "Failed to resolve connection manager: " + manager_result.error().message);
        }
        
        return manager_result;
    }
    
    /**
     * @brief Create protocol handler with dependency injection
     * @param container DI container with registered components
     * @return Result containing protocol handler or error
     */
    static Result<std::shared_ptr<IProtocolHandler>> create_protocol_handler(DIContainer& container) {
        auto handler_result = container.resolve<IProtocolHandler>();
        if (handler_result.is_error()) {
            return Result<std::shared_ptr<IProtocolHandler>>::error(
                "Failed to resolve protocol handler: " + handler_result.error().message);
        }
        
        return handler_result;
    }
};

/**
 * @brief Network dependency injection configuration
 * 
 * Provides a convenient way to configure network components with dependency injection.
 */
class NetworkDIConfig {
public:
    /**
     * @brief Configure network components for dependency injection
     * @param container DI container to configure
     * @param io_context Boost.Asio IO context
     * @param server_config Network server configuration
     * @return Result indicating success or error details
     */
    static Result<void> configure(DIContainer& container,
                                 boost::asio::io_context& io_context,
                                 const NetworkServerConfig& server_config = {}) {
        // Register network components
        auto register_result = NetworkModuleFactory::register_network_components(
            container, io_context, server_config);
        
        if (register_result.is_error()) {
            return register_result;
        }
        
        // Verify all components can be resolved
        auto connection_manager_result = container.resolve<IConnectionManager>();
        if (connection_manager_result.is_error()) {
            return Result<void>::error("Failed to verify connection manager registration: " + 
                                     connection_manager_result.error().message);
        }
        
        auto protocol_handler_result = container.resolve<IProtocolHandler>();
        if (protocol_handler_result.is_error()) {
            return Result<void>::error("Failed to verify protocol handler registration: " + 
                                     protocol_handler_result.error().message);
        }
        
        auto network_server_result = container.resolve<INetworkServer>();
        if (network_server_result.is_error()) {
            return Result<void>::error("Failed to verify network server registration: " + 
                                     network_server_result.error().message);
        }
        
        return Result<void>::ok();
    }
    
    /**
     * @brief Get network component dependencies
     * @param container Configured DI container
     * @return Result containing network components or error
     */
    struct NetworkComponents {
        std::shared_ptr<IConnectionManager> connection_manager;
        std::shared_ptr<IProtocolHandler> protocol_handler;
        std::shared_ptr<INetworkServer> network_server;
    };
    
    static Result<NetworkComponents> get_components(DIContainer& container) {
        NetworkComponents components;
        
        // Resolve connection manager
        auto connection_manager_result = container.resolve<IConnectionManager>();
        if (connection_manager_result.is_error()) {
            return Result<NetworkComponents>::error(
                "Failed to resolve connection manager: " + connection_manager_result.error().message);
        }
        components.connection_manager = connection_manager_result.value();
        
        // Resolve protocol handler
        auto protocol_handler_result = container.resolve<IProtocolHandler>();
        if (protocol_handler_result.is_error()) {
            return Result<NetworkComponents>::error(
                "Failed to resolve protocol handler: " + protocol_handler_result.error().message);
        }
        components.protocol_handler = protocol_handler_result.value();
        
        // Resolve network server
        auto network_server_result = container.resolve<INetworkServer>();
        if (network_server_result.is_error()) {
            return Result<NetworkComponents>::error(
                "Failed to resolve network server: " + network_server_result.error().message);
        }
        components.network_server = network_server_result.value();
        
        return Result<NetworkComponents>::ok(components);
    }
};

} // namespace agar