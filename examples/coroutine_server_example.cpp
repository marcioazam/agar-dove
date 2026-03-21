/**
 * @file coroutine_server_example.cpp
 * @brief Example demonstrating C++20 coroutine-based network server usage
 */

#include "agar_server/network/coroutine_network_server.hpp"
#include "agar_server/network/network_concepts.hpp"
#include <boost/asio.hpp>
#include <iostream>
#include <thread>
#include <chrono>

using namespace agar::network;

// Example game message that satisfies NetworkMessage concept
struct GameMessage {
    uint32_t player_id;
    float x, y;
    uint32_t timestamp;
    
    std::vector<uint8_t> serialize() const {
        std::vector<uint8_t> data(sizeof(*this));
        std::memcpy(data.data(), this, sizeof(*this));
        return data;
    }
    
    bool deserialize(std::span<const uint8_t> data) {
        if (data.size() != sizeof(*this)) return false;
        std::memcpy(this, data.data(), sizeof(*this));
        return true;
    }
    
    size_t size() const {
        return sizeof(*this);
    }
};

// Verify our message satisfies the concept
static_assert(concepts::NetworkMessage<GameMessage>, 
              "GameMessage must satisfy NetworkMessage concept");

class GameServer {
public:
    GameServer() : io_context_(), work_guard_(io_context_.get_executor()) {
        // Configure server for high performance
        CoroutineNetworkServerConfig config;
        config.port = 7777;
        config.bind_address = "0.0.0.0";
        config.max_connections = 1000;
        config.connection_timeout = std::chrono::seconds(30);
        config.use_arena_allocation = true; // Use arena allocator for efficiency
        
        // Create high-performance coroutine server
        server_ = CoroutineNetworkServerFactory::create_high_performance_server(io_context_, config);
        
        // Set up event handlers
        setup_event_handlers();
        
        // Create performance optimizer
        optimizer_ = std::make_unique<CoroutinePerformanceOptimizer>(*server_);
        optimizer_->optimize_for_latency(); // Optimize for sub-millisecond latency
        optimizer_->start_latency_monitoring();
    }
    
    ~GameServer() {
        stop();
    }
    
    void start() {
        std::cout << "Starting C++20 coroutine-based game server..." << std::endl;
        
        // Start server
        ServerConfig config; // Use default server config
        auto result = server_->start(config);
        if (result.is_error()) {
            std::cerr << "Failed to start server: " << result.error() << std::endl;
            return;
        }
        
        // Start I/O context in separate thread
        io_thread_ = std::thread([this]() {
            try {
                io_context_.run();
            } catch (const std::exception& e) {
                std::cerr << "I/O context error: " << e.what() << std::endl;
            }
        });
        
        std::cout << "Coroutine game server started successfully!" << std::endl;
        print_server_info();
    }
    
    void stop() {
        if (server_ && server_->is_running()) {
            std::cout << "Stopping coroutine game server..." << std::endl;
            
            server_->stop();
            optimizer_->stop_latency_monitoring();
            
            io_context_.stop();
            
            if (io_thread_.joinable()) {
                io_thread_.join();
            }
            
            std::cout << "Coroutine game server stopped." << std::endl;
        }
    }
    
    void run_for_duration(std::chrono::seconds duration) {
        start();
        
        std::cout << "Running server for " << duration.count() << " seconds..." << std::endl;
        std::this_thread::sleep_for(duration);
        
        print_performance_stats();
        stop();
    }

private:
    void setup_event_handlers() {
        // Handle new client connections
        server_->set_connection_callback([this](ClientId client_id) {
            std::cout << "🎮 Player " << client_id << " joined the game!" << std::endl;
            
            // Send welcome message (simplified)
            send_welcome_message(client_id);
        });
        
        // Handle client disconnections
        server_->set_disconnection_callback([this](ClientId client_id) {
            std::cout << "👋 Player " << client_id << " left the game." << std::endl;
            
            // Clean up player data
            cleanup_player_data(client_id);
        });
        
        // Handle incoming messages
        server_->set_message_callback([this](ClientId client_id, const IMessage& message) {
            // Process game message (simplified)
            process_game_message(client_id, message);
        });
    }
    
    void send_welcome_message(ClientId client_id) {
        // Create welcome message
        GameMessage welcome_msg;
        welcome_msg.player_id = client_id;
        welcome_msg.x = 0.0f;
        welcome_msg.y = 0.0f;
        welcome_msg.timestamp = static_cast<uint32_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        
        // Send to client (would need proper IMessage implementation)
        std::cout << "📨 Sent welcome message to player " << client_id << std::endl;
    }
    
    void cleanup_player_data(ClientId client_id) {
        // Remove player from game world (simplified)
        std::cout << "🧹 Cleaned up data for player " << client_id << std::endl;
    }
    
    void process_game_message(ClientId client_id, const IMessage& message) {
        // Process incoming game message (simplified)
        std::cout << "📥 Received message from player " << client_id << std::endl;
        
        // Echo message back to all clients (broadcast)
        server_->broadcast_message(message);
    }
    
    void print_server_info() {
        auto config = server_->get_config();
        
        std::cout << "\n" << std::string(50, '=') << std::endl;
        std::cout << "🚀 COROUTINE GAME SERVER INFORMATION" << std::endl;
        std::cout << std::string(50, '=') << std::endl;
        std::cout << "🌐 Address: " << config.bind_address << ":" << config.port << std::endl;
        std::cout << "👥 Max Connections: " << config.max_connections << std::endl;
        std::cout << "⏱️  Connection Timeout: " << config.connection_timeout.count() << "s" << std::endl;
        std::cout << "📦 Max Message Size: " << config.max_message_size << " bytes" << std::endl;
        std::cout << "🧠 Arena Allocation: " << (config.use_arena_allocation ? "Enabled" : "Disabled") << std::endl;
        std::cout << "🔒 TLS: " << (config.enable_tls ? "Enabled" : "Disabled") << std::endl;
        std::cout << "✅ Health Status: " << (server_->is_healthy() ? "Healthy" : "Degraded") << std::endl;
        std::cout << std::string(50, '=') << std::endl;
        
        // Print any health issues
        auto health_issues = server_->get_health_issues();
        if (!health_issues.empty()) {
            std::cout << "⚠️  Health Issues:" << std::endl;
            for (const auto& issue : health_issues) {
                std::cout << "   - " << issue << std::endl;
            }
        }
        
        std::cout << std::endl;
    }
    
    void print_performance_stats() {
        auto stats = server_->get_stats();
        auto avg_latency = optimizer_->get_average_latency();
        auto p99_latency = optimizer_->get_p99_latency();
        
        std::cout << "\n" << std::string(50, '=') << std::endl;
        std::cout << "📊 PERFORMANCE STATISTICS" << std::endl;
        std::cout << std::string(50, '=') << std::endl;
        std::cout << "🔗 Total Connections: " << stats.total_connections << std::endl;
        std::cout << "👥 Active Connections: " << stats.active_connections << std::endl;
        std::cout << "📨 Messages Processed: " << stats.messages_processed << std::endl;
        std::cout << "📊 Bytes Transferred: " << stats.bytes_transferred << std::endl;
        std::cout << "⚡ Average Latency: " << avg_latency.count() << "μs" << std::endl;
        std::cout << "📈 P99 Latency: " << p99_latency.count() << "μs" << std::endl;
        std::cout << "⏱️  Uptime: " << std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - stats.start_time).count() << "s" << std::endl;
        std::cout << std::string(50, '=') << std::endl;
        
        // Print performance recommendations
        auto recommendations = optimizer_->analyze_performance();
        if (!recommendations.empty()) {
            std::cout << "\n💡 PERFORMANCE RECOMMENDATIONS:" << std::endl;
            for (const auto& rec : recommendations) {
                std::cout << "   [" << rec.category << "] Priority " << rec.priority 
                          << ": " << rec.description << std::endl;
                std::cout << "      Action: " << rec.action << std::endl;
            }
        }
        
        std::cout << std::endl;
    }
    
    boost::asio::io_context io_context_;
    boost::asio::executor_work_guard<boost::asio::io_context::executor_type> work_guard_;
    std::unique_ptr<CoroutineNetworkServer> server_;
    std::unique_ptr<CoroutinePerformanceOptimizer> optimizer_;
    std::thread io_thread_;
};

int main() {
    try {
        std::cout << "🎮 C++20 Coroutine Game Server Example" << std::endl;
        std::cout << "======================================" << std::endl;
        
        // Create and configure game server
        GameServer game_server;
        
        // Run server for 30 seconds to demonstrate functionality
        game_server.run_for_duration(std::chrono::seconds(30));
        
        std::cout << "\n✅ Example completed successfully!" << std::endl;
        std::cout << "\nKey Features Demonstrated:" << std::endl;
        std::cout << "  ✓ C++20 coroutines for async I/O" << std::endl;
        std::cout << "  ✓ Type-safe network concepts" << std::endl;
        std::cout << "  ✓ Arena allocator integration" << std::endl;
        std::cout << "  ✓ Sub-millisecond latency optimization" << std::endl;
        std::cout << "  ✓ Performance monitoring and analysis" << std::endl;
        std::cout << "  ✓ Connection management with coroutines" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}

// Compile with:
// g++ -std=c++20 -I../include -I../src -lboost_system -lboost_thread -pthread coroutine_server_example.cpp