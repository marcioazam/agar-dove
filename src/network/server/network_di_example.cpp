/**
 * @file network_di_example.cpp
 * @brief Example usage of network components with dependency injection
 * 
 * Demonstrates how to configure and use network components with the DI container.
 */

#include "network_module_factory.hpp"
#include "../../include/agar_server/di_container.hpp"
#include <boost/asio.hpp>
#include <iostream>

namespace agar {

/**
 * @brief Example of setting up network components with dependency injection
 */
class NetworkDIExample {
public:
    static void demonstrate_network_di() {
        std::cout << "=== Network Dependency Injection Example ===" << std::endl;
        
        // Create IO context for network operations
        boost::asio::io_context io_context;
        
        // Create DI container
        DIContainer container;
        
        // Configure network server settings
        NetworkServerConfig config;
        config.port = 8080;
        config.bind_address = "127.0.0.1";
        config.max_connections = 50;
        
        // Register network components in DI container
        auto register_result = NetworkModuleFactory::register_network_components(
            container, io_context, config);
        
        if (register_result.is_error()) {
            std::cerr << "Failed to register network components: " 
                      << register_result.error() << std::endl;
            return;
        }
        
        std::cout << "Network components registered successfully" << std::endl;
        
        // Resolve network components through DI
        auto components_result = NetworkDIConfig::get_components(container);
        if (components_result.is_error()) {
            std::cerr << "Failed to resolve network components: " 
                      << components_result.error() << std::endl;
            return;
        }
        
        auto components = components_result.value();
        std::cout << "Network components resolved successfully" << std::endl;
        
        // Use the components
        demonstrate_component_usage(components);
        
        std::cout << "=== Network DI Example Complete ===" << std::endl;
    }

private:
    static void demonstrate_component_usage(const NetworkDIConfig::NetworkComponents& components) {
        std::cout << "Demonstrating component usage..." << std::endl;
        
        // Test connection manager
        auto active_connections = components.connection_manager->get_active_connections();
        std::cout << "Active connections: " << active_connections.size() << std::endl;
        
        // Test protocol handler
        MessageHeader test_header;
        test_header.type = MessageType::JOIN_REQUEST;
        test_header.length = sizeof(JoinRequest);
        test_header.sequence = 1;
        
        auto validation_result = components.protocol_handler->validate_message_header(test_header);
        if (validation_result.is_ok()) {
            std::cout << "Message header validation: PASSED" << std::endl;
        } else {
            std::cout << "Message header validation: FAILED - " 
                      << validation_result.error() << std::endl;
        }
        
        // Test network server
        std::cout << "Network server running: " 
                  << (components.network_server->is_running() ? "YES" : "NO") << std::endl;
        std::cout << "Connection count: " 
                  << components.network_server->get_connection_count() << std::endl;
    }
};

/**
 * @brief Example of creating network server with injected dependencies
 */
class NetworkServerDIExample {
public:
    static std::shared_ptr<NetworkServer> create_with_di(boost::asio::io_context& io_context) {
        // Create dependencies
        auto connection_manager = std::make_shared<ConnectionManager>(io_context);
        auto protocol_handler = std::make_shared<ProtocolHandler>();
        
        // Create network server with injected dependencies
        NetworkServerConfig config;
        config.port = 9090;
        config.bind_address = "0.0.0.0";
        
        return std::make_shared<NetworkServer>(
            io_context,
            std::static_pointer_cast<IConnectionManager>(connection_manager),
            std::static_pointer_cast<IProtocolHandler>(protocol_handler),
            config
        );
    }
    
    static void demonstrate_manual_di() {
        std::cout << "=== Manual Dependency Injection Example ===" << std::endl;
        
        boost::asio::io_context io_context;
        
        // Create network server with manual dependency injection
        auto network_server = create_with_di(io_context);
        
        std::cout << "Network server created with injected dependencies" << std::endl;
        std::cout << "Server running: " << (network_server->is_running() ? "YES" : "NO") << std::endl;
        
        // Set up event handlers
        network_server->set_join_request_handler(
            [](uint32_t player_id, const std::string& player_name) {
                std::cout << "Join request: Player " << player_id 
                          << " (" << player_name << ")" << std::endl;
            }
        );
        
        network_server->set_input_handler(
            [](uint32_t player_id, const Input& input) {
                std::cout << "Input from player " << player_id << std::endl;
            }
        );
        
        network_server->set_disconnect_handler(
            [](uint32_t player_id) {
                std::cout << "Player " << player_id << " disconnected" << std::endl;
            }
        );
        
        std::cout << "Event handlers configured" << std::endl;
        std::cout << "=== Manual DI Example Complete ===" << std::endl;
    }
};

} // namespace agar

// Example usage (commented out to avoid main function conflicts)
/*
int main() {
    try {
        agar::NetworkDIExample::demonstrate_network_di();
        agar::NetworkServerDIExample::demonstrate_manual_di();
    } catch (const std::exception& e) {
        std::cerr << "Example failed: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
*/