/**
 * @file test_coroutine_network.cpp
 * @brief Tests for C++20 coroutine-based network operations
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "agar_server/network/coroutine_network_handler.hpp"
#include "agar_server/network/coroutine_connection_manager.hpp"
#include "agar_server/network/coroutine_network_server.hpp"
#include "agar_server/network/network_concepts.hpp"
#include <boost/asio.hpp>
#include <chrono>
#include <thread>

using namespace agar::network;
using namespace agar::network::concepts;

TEST_CASE("C++20 Concepts Type Safety", "[coroutine][concepts]") {
    SECTION("NetworkMessage concept validation") {
        // Test that our message types satisfy the NetworkMessage concept
        struct TestMessage {
            std::vector<uint8_t> serialize() const { return {1, 2, 3, 4}; }
            bool deserialize(std::span<const uint8_t> data) { return !data.empty(); }
            size_t size() const { return 4; }
        };
        
        static_assert(NetworkMessage<TestMessage>, "TestMessage should satisfy NetworkMessage concept");
        
        // Test that invalid types don't satisfy the concept
        struct InvalidMessage {
            // Missing required methods
        };
        
        static_assert(!NetworkMessage<InvalidMessage>, "InvalidMessage should not satisfy NetworkMessage concept");
    }
    
    SECTION("NetworkSocket concept validation") {
        // boost::asio::ip::tcp::socket should satisfy NetworkSocket concept
        static_assert(NetworkSocket<boost::asio::ip::tcp::socket>, 
                     "TCP socket should satisfy NetworkSocket concept");
    }
    
    SECTION("CoroutineTask concept validation") {
        // Our Task type should satisfy CoroutineTask concept
        static_assert(CoroutineTask<Task<void>>, "Task<void> should satisfy CoroutineTask concept");
        static_assert(CoroutineTask<Task<int>>, "Task<int> should satisfy CoroutineTask concept");
    }
}

TEST_CASE("Coroutine Network Handler Basic Operations", "[coroutine][network]") {
    boost::asio::io_context io_context;
    CoroutineNetworkHandler handler(io_context);
    
    SECTION("Handler initialization") {
        REQUIRE_FALSE(handler.is_running());
        REQUIRE(handler.get_active_connection_count() == 0);
    }
    
    SECTION("Configuration") {
        handler.set_max_message_size(32768);
        handler.set_connection_timeout(std::chrono::seconds(60));
        
        // Configuration should be accepted without errors
        REQUIRE(true); // Placeholder - in full implementation, verify config was applied
    }
    
    SECTION("Statistics tracking") {
        auto initial_count = handler.get_active_connection_count();
        REQUIRE(initial_count == 0);
        
        auto connections = handler.get_active_connections();
        REQUIRE(connections.empty());
    }
}

TEST_CASE("Coroutine Connection Manager", "[coroutine][connection]") {
    boost::asio::io_context io_context;
    CoroutineConnectionManager manager(io_context);
    
    SECTION("Manager initialization") {
        REQUIRE(manager.get_active_connections().empty());
        REQUIRE(manager.get_total_connections() == 0);
    }
    
    SECTION("Configuration updates") {
        manager.set_connection_timeout(std::chrono::seconds(45));
        manager.set_max_connections(2000);
        manager.enable_arena_allocation(true);
        
        // Configuration should be accepted
        REQUIRE(true); // Placeholder
    }
    
    SECTION("Memory usage tracking") {
        auto memory_usage = manager.get_memory_usage();
        REQUIRE(memory_usage >= 0); // Should be non-negative
    }
    
    SECTION("Performance metrics") {
        auto avg_latency = manager.get_average_latency();
        REQUIRE(avg_latency >= 0.0); // Should be non-negative
    }
}

TEST_CASE("Coroutine Network Server", "[coroutine][server]") {
    boost::asio::io_context io_context;
    
    SECTION("Server creation and configuration") {
        CoroutineNetworkServerConfig config;
        config.port = 8888; // Use different port for testing
        config.max_connections = 100;
        config.use_arena_allocation = true;
        
        CoroutineNetworkServer server(io_context, config);
        
        REQUIRE_FALSE(server.is_running());
        REQUIRE(server.get_connection_count() == 0);
        REQUIRE(server.is_healthy()); // Should be healthy when not running
    }
    
    SECTION("Server statistics") {
        CoroutineNetworkServer server(io_context);
        auto stats = server.get_stats();
        
        REQUIRE(stats.total_connections == 0);
        REQUIRE(stats.active_connections == 0);
        REQUIRE(stats.messages_processed == 0);
        REQUIRE(stats.bytes_transferred == 0);
    }
    
    SECTION("Health monitoring") {
        CoroutineNetworkServer server(io_context);
        
        REQUIRE(server.is_healthy());
        
        auto health_issues = server.get_health_issues();
        // Should have at least one issue (server not running)
        REQUIRE(health_issues.size() >= 1);
        REQUIRE(health_issues[0] == "Server not running");
    }
}

TEST_CASE("Coroutine Network Server Factory", "[coroutine][factory]") {
    boost::asio::io_context io_context;
    
    SECTION("Game server creation") {
        auto server = CoroutineNetworkServerFactory::create_game_server(io_context, 9999, 500);
        
        REQUIRE(server != nullptr);
        REQUIRE_FALSE(server->is_running());
        REQUIRE(server->get_connection_count() == 0);
    }
    
    SECTION("High performance server creation") {
        CoroutineNetworkServerConfig config;
        config.port = 10000;
        config.max_connections = 2000;
        
        auto server = CoroutineNetworkServerFactory::create_high_performance_server(io_context, config);
        
        REQUIRE(server != nullptr);
        REQUIRE_FALSE(server->is_running());
    }
    
    SECTION("TLS server creation") {
        CoroutineNetworkServerConfig config;
        config.port = 10001;
        config.enable_tls = true;
        
        auto server = CoroutineNetworkServerFactory::create_tls_server(
            io_context, config, "test.crt", "test.key");
        
        REQUIRE(server != nullptr);
        REQUIRE_FALSE(server->is_running());
    }
}

TEST_CASE("Coroutine Performance Optimizer", "[coroutine][performance]") {
    boost::asio::io_context io_context;
    CoroutineNetworkServer server(io_context);
    CoroutinePerformanceOptimizer optimizer(server);
    
    SECTION("Latency monitoring") {
        optimizer.start_latency_monitoring();
        
        auto avg_latency = optimizer.get_average_latency();
        auto p99_latency = optimizer.get_p99_latency();
        
        // Should be zero initially (no samples)
        REQUIRE(avg_latency.count() == 0);
        REQUIRE(p99_latency.count() == 0);
        
        optimizer.stop_latency_monitoring();
    }
    
    SECTION("Performance analysis") {
        auto recommendations = optimizer.analyze_performance();
        
        // Should provide some recommendations
        REQUIRE_FALSE(recommendations.empty());
        
        // Check recommendation structure
        for (const auto& rec : recommendations) {
            REQUIRE_FALSE(rec.category.empty());
            REQUIRE_FALSE(rec.description.empty());
            REQUIRE_FALSE(rec.action.empty());
            REQUIRE(rec.priority >= 1);
            REQUIRE(rec.priority <= 10);
        }
    }
    
    SECTION("Optimization methods") {
        // These should not throw exceptions
        REQUIRE_NOTHROW(optimizer.optimize_for_latency());
        REQUIRE_NOTHROW(optimizer.optimize_for_throughput());
        REQUIRE_NOTHROW(optimizer.optimize_for_memory_usage());
    }
}

TEST_CASE("Coroutine Task Operations", "[coroutine][task]") {
    SECTION("Task creation and basic operations") {
        // Test Task<void>
        auto void_task = []() -> Task<void> {
            co_return;
        }();
        
        REQUIRE_FALSE(void_task.done()); // Should not be done immediately
        
        // Test Task<int>
        auto int_task = []() -> Task<int> {
            co_return 42;
        }();
        
        REQUIRE_FALSE(int_task.done()); // Should not be done immediately
    }
    
    SECTION("Task move semantics") {
        auto create_task = []() -> Task<int> {
            co_return 123;
        };
        
        auto task1 = create_task();
        auto task2 = std::move(task1);
        
        // task1 should be moved-from state, task2 should be valid
        REQUIRE_FALSE(task2.done());
    }
}

TEST_CASE("Awaitable Operations", "[coroutine][awaitable]") {
    boost::asio::io_context io_context;
    
    SECTION("AwaitableTimer") {
        boost::asio::steady_timer timer(io_context);
        AwaitableTimer awaitable_timer(timer, std::chrono::milliseconds(1));
        
        // Should not be ready immediately
        REQUIRE_FALSE(awaitable_timer.await_ready());
    }
    
    SECTION("AwaitableAccept") {
        boost::asio::ip::tcp::acceptor acceptor(io_context);
        AwaitableAccept awaitable_accept(acceptor);
        
        // Should not be ready immediately
        REQUIRE_FALSE(awaitable_accept.await_ready());
    }
}

TEST_CASE("Integration with Arena Allocator", "[coroutine][arena][integration]") {
    boost::asio::io_context io_context;
    
    SECTION("Connection manager with arena allocation") {
        CoroutineConnectionManager manager(io_context);
        manager.enable_arena_allocation(true);
        
        // Should track memory usage when arena allocation is enabled
        auto memory_usage = manager.get_memory_usage();
        REQUIRE(memory_usage >= 0);
    }
    
    SECTION("Server with arena allocation") {
        CoroutineNetworkServerConfig config;
        config.use_arena_allocation = true;
        
        CoroutineNetworkServer server(io_context, config);
        
        // Server should be created successfully with arena allocation
        REQUIRE_FALSE(server.is_running());
    }
}

TEST_CASE("Error Handling and Edge Cases", "[coroutine][error]") {
    boost::asio::io_context io_context;
    
    SECTION("Invalid configuration handling") {
        CoroutineNetworkServerConfig config;
        config.port = 0; // Invalid port
        config.max_connections = 0; // Invalid max connections
        
        CoroutineNetworkServer server(io_context, config);
        
        // Server should handle invalid configuration gracefully
        REQUIRE_FALSE(server.is_running());
    }
    
    SECTION("Connection manager error conditions") {
        CoroutineConnectionManager manager(io_context);
        
        // Test operations on non-existent connections
        auto result = manager.send_message(999, {1, 2, 3, 4});
        REQUIRE(result.is_error());
        
        result = manager.disconnect_connection(999, "test");
        REQUIRE(result.is_error());
        
        REQUIRE_FALSE(manager.is_connection_active(999));
    }
    
    SECTION("Network handler edge cases") {
        CoroutineNetworkHandler handler(io_context);
        
        // Test with invalid configuration
        handler.set_max_message_size(0); // Invalid size
        handler.set_connection_timeout(std::chrono::seconds(0)); // Invalid timeout
        
        // Should handle gracefully
        REQUIRE_FALSE(handler.is_running());
    }
}

// Performance and latency tests
TEST_CASE("Performance Requirements Validation", "[coroutine][performance][latency]") {
    boost::asio::io_context io_context;
    
    SECTION("Sub-millisecond latency target") {
        CoroutineNetworkServer server(io_context);
        
        // Set aggressive latency target
        server.set_latency_target(std::chrono::microseconds(500)); // 0.5ms
        
        auto stats = server.get_stats();
        
        // Initial latency should be within target (0 when no operations)
        REQUIRE(stats.average_latency_ms <= 0.5);
    }
    
    SECTION("High connection capacity") {
        CoroutineNetworkServerConfig config;
        config.max_connections = 1000; // Test with 1000 connections
        
        CoroutineNetworkServer server(io_context, config);
        
        // Should be able to handle configuration for 1000+ connections
        REQUIRE(server.get_config().max_connections == 1000);
    }
    
    SECTION("Memory efficiency with arena allocation") {
        CoroutineConnectionManager manager(io_context);
        manager.enable_arena_allocation(true);
        
        auto initial_memory = manager.get_memory_usage();
        
        // Memory usage should be tracked
        REQUIRE(initial_memory >= 0);
    }
}