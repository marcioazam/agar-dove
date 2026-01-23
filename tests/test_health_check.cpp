/**
 * @file test_health_check.cpp
 * @brief Tests for health check system
 *
 * Tests health monitoring, component registration, and status calculation.
 *
 * Test Coverage:
 * - Component health registration and querying
 * - Overall status calculation
 * - JSON serialization
 * - Pre-built health checks
 * - Liveness/readiness/startup probes
 */

#include "../include/agar_server/health_check.hpp"
#include <catch2/catch_test_macros.hpp>
#include <thread>
#include <chrono>

using namespace agar;

TEST_CASE("HealthCheck - Component health creation", "[health][component]") {
    SECTION("Create healthy component") {
        ComponentHealth health("test_component", HealthStatus::HEALTHY, "All good");

        REQUIRE(health.name == "test_component");
        REQUIRE(health.status == HealthStatus::HEALTHY);
        REQUIRE(health.message == "All good");
    }

    SECTION("Create degraded component") {
        ComponentHealth health("test_component", HealthStatus::DEGRADED, "Minor issues");

        REQUIRE(health.status == HealthStatus::DEGRADED);
        REQUIRE(health.statusString() == "DEGRADED");
    }

    SECTION("Create unhealthy component") {
        ComponentHealth health("test_component", HealthStatus::UNHEALTHY, "Critical failure");

        REQUIRE(health.status == HealthStatus::UNHEALTHY);
        REQUIRE(health.statusString() == "UNHEALTHY");
    }

    SECTION("Add metrics to component") {
        ComponentHealth health("test_component");
        health.addMetric("requests", "1000");
        health.addMetric("errors", "5");

        REQUIRE(health.metrics.size() == 2);
        REQUIRE(health.metrics["requests"] == "1000");
        REQUIRE(health.metrics["errors"] == "5");
    }
}

TEST_CASE("HealthCheck - Manager registration and query", "[health][manager]") {
    HealthCheckManager manager("1.0.0");

    SECTION("Register component health check") {
        bool check_called = false;

        manager.registerComponent("test", [&]() {
            check_called = true;
            return ComponentHealth("test", HealthStatus::HEALTHY);
        });

        auto health = manager.checkHealth();
        REQUIRE(check_called);
        REQUIRE(health.components.count("test") == 1);
    }

    SECTION("Query multiple components") {
        manager.registerComponent("component1", []() {
            return ComponentHealth("component1", HealthStatus::HEALTHY);
        });

        manager.registerComponent("component2", []() {
            return ComponentHealth("component2", HealthStatus::HEALTHY);
        });

        auto health = manager.checkHealth();
        REQUIRE(health.components.size() == 2);
        REQUIRE(health.components.count("component1") == 1);
        REQUIRE(health.components.count("component2") == 1);
    }

    SECTION("Component check exception handling") {
        manager.registerComponent("failing_component", []() -> ComponentHealth {
            throw std::runtime_error("Simulated failure");
        });

        auto health = manager.checkHealth();
        REQUIRE(health.components.count("failing_component") == 1);

        auto& comp = health.components["failing_component"];
        REQUIRE(comp.status == HealthStatus::UNHEALTHY);
        REQUIRE(comp.message.find("exception") != std::string::npos);
    }
}

TEST_CASE("HealthCheck - Overall status calculation", "[health][status]") {
    HealthCheckManager manager;

    SECTION("All healthy -> overall healthy") {
        manager.registerComponent("comp1", []() {
            return ComponentHealth("comp1", HealthStatus::HEALTHY);
        });

        manager.registerComponent("comp2", []() {
            return ComponentHealth("comp2", HealthStatus::HEALTHY);
        });

        auto health = manager.checkHealth();
        REQUIRE(health.overall_status == HealthStatus::HEALTHY);
    }

    SECTION("One degraded -> overall degraded") {
        manager.registerComponent("comp1", []() {
            return ComponentHealth("comp1", HealthStatus::HEALTHY);
        });

        manager.registerComponent("comp2", []() {
            return ComponentHealth("comp2", HealthStatus::DEGRADED);
        });

        auto health = manager.checkHealth();
        REQUIRE(health.overall_status == HealthStatus::DEGRADED);
    }

    SECTION("One unhealthy -> overall unhealthy") {
        manager.registerComponent("comp1", []() {
            return ComponentHealth("comp1", HealthStatus::HEALTHY);
        });

        manager.registerComponent("comp2", []() {
            return ComponentHealth("comp2", HealthStatus::DEGRADED);
        });

        manager.registerComponent("comp3", []() {
            return ComponentHealth("comp3", HealthStatus::UNHEALTHY);
        });

        auto health = manager.checkHealth();
        REQUIRE(health.overall_status == HealthStatus::UNHEALTHY);
    }

    SECTION("No components -> healthy") {
        auto health = manager.checkHealth();
        REQUIRE(health.overall_status == HealthStatus::HEALTHY);
    }
}

TEST_CASE("HealthCheck - Uptime tracking", "[health][uptime]") {
    HealthCheckManager manager;

    SECTION("Uptime increases over time") {
        auto health1 = manager.checkHealth();
        auto uptime1 = health1.getUptime();

        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        auto health2 = manager.checkHealth();
        auto uptime2 = health2.getUptime();

        REQUIRE(uptime2 > uptime1);
    }
}

TEST_CASE("HealthCheck - JSON serialization", "[health][json]") {
    HealthCheckManager manager("1.0.0");

    SECTION("Serialize healthy system") {
        manager.registerComponent("test", []() {
            ComponentHealth health("test", HealthStatus::HEALTHY);
            health.addMetric("requests", "100");
            return health;
        });

        auto health = manager.checkHealth();
        std::string json = health.toJSON();

        REQUIRE(json.find("\"status\":\"HEALTHY\"") != std::string::npos);
        REQUIRE(json.find("\"version\":\"1.0.0\"") != std::string::npos);
        REQUIRE(json.find("\"test\"") != std::string::npos);
        REQUIRE(json.find("\"requests\":\"100\"") != std::string::npos);
    }

    SECTION("Serialize unhealthy system") {
        manager.registerComponent("test", []() {
            return ComponentHealth("test", HealthStatus::UNHEALTHY, "Error occurred");
        });

        auto health = manager.checkHealth();
        std::string json = health.toJSON();

        REQUIRE(json.find("\"status\":\"UNHEALTHY\"") != std::string::npos);
        REQUIRE(json.find("\"message\":\"Error occurred\"") != std::string::npos);
    }

    SECTION("JSON escaping") {
        manager.registerComponent("test", []() {
            return ComponentHealth("test", HealthStatus::HEALTHY, "Message with \"quotes\"");
        });

        auto health = manager.checkHealth();
        std::string json = health.toJSON();

        // Should have escaped quotes
        REQUIRE(json.find("\\\"quotes\\\"") != std::string::npos);
    }
}

TEST_CASE("HealthCheck - HTTP status codes", "[health][http]") {
    HealthCheckManager manager;

    SECTION("Healthy returns 200") {
        manager.registerComponent("test", []() {
            return ComponentHealth("test", HealthStatus::HEALTHY);
        });

        auto health = manager.checkHealth();
        REQUIRE(health.getHTTPStatusCode() == 200);
    }

    SECTION("Degraded returns 200") {
        manager.registerComponent("test", []() {
            return ComponentHealth("test", HealthStatus::DEGRADED);
        });

        auto health = manager.checkHealth();
        REQUIRE(health.getHTTPStatusCode() == 200);
    }

    SECTION("Unhealthy returns 503") {
        manager.registerComponent("test", []() {
            return ComponentHealth("test", HealthStatus::UNHEALTHY);
        });

        auto health = manager.checkHealth();
        REQUIRE(health.getHTTPStatusCode() == 503);
    }
}

TEST_CASE("HealthCheck - Probe types", "[health][probes]") {
    HealthCheckManager manager;

    SECTION("Liveness probe always returns HEALTHY") {
        // Even with no registered components
        REQUIRE(manager.getLiveness() == HealthStatus::HEALTHY);

        // Even with unhealthy components
        manager.registerComponent("test", []() {
            return ComponentHealth("test", HealthStatus::UNHEALTHY);
        });

        REQUIRE(manager.getLiveness() == HealthStatus::HEALTHY);
    }

    SECTION("Readiness probe checks overall health") {
        manager.registerComponent("test", []() {
            return ComponentHealth("test", HealthStatus::HEALTHY);
        });

        REQUIRE(manager.getReadiness() == HealthStatus::HEALTHY);

        manager.registerComponent("failing", []() {
            return ComponentHealth("failing", HealthStatus::UNHEALTHY);
        });

        REQUIRE(manager.getReadiness() == HealthStatus::UNHEALTHY);
    }

    SECTION("Startup probe requires registered components") {
        // No components -> unhealthy
        REQUIRE(manager.getStartup() == HealthStatus::UNHEALTHY);

        // With components -> healthy
        manager.registerComponent("test", []() {
            return ComponentHealth("test", HealthStatus::HEALTHY);
        });

        REQUIRE(manager.getStartup() == HealthStatus::HEALTHY);
    }
}

TEST_CASE("HealthCheck - Update component health", "[health][update]") {
    HealthCheckManager manager;

    SECTION("Update component health directly") {
        ComponentHealth initial("test", HealthStatus::HEALTHY);
        manager.updateComponentHealth("test", initial);

        auto health = manager.getCachedHealth();
        REQUIRE(health.components.count("test") == 1);
        REQUIRE(health.components["test"].status == HealthStatus::HEALTHY);

        // Update to degraded
        ComponentHealth updated("test", HealthStatus::DEGRADED, "Issue detected");
        manager.updateComponentHealth("test", updated);

        health = manager.getCachedHealth();
        REQUIRE(health.components["test"].status == HealthStatus::DEGRADED);
        REQUIRE(health.overall_status == HealthStatus::DEGRADED);
    }
}

TEST_CASE("HealthChecks - Pre-built checks", "[health][prebuilt]") {
    SECTION("Thread pool check - healthy") {
        auto health = HealthChecks::checkThreadPool(5, 10);

        REQUIRE(health.name == "thread_pool");
        REQUIRE(health.status == HealthStatus::HEALTHY);
        REQUIRE(health.metrics["active_threads"] == "5");
        REQUIRE(health.metrics["max_threads"] == "10");
    }

    SECTION("Thread pool check - degraded") {
        auto health = HealthChecks::checkThreadPool(9, 10);

        REQUIRE(health.status == HealthStatus::DEGRADED);
        REQUIRE(health.message.find("high") != std::string::npos);
    }

    SECTION("Thread pool check - exhausted") {
        auto health = HealthChecks::checkThreadPool(10, 10);

        REQUIRE(health.status == HealthStatus::UNHEALTHY);
        REQUIRE(health.message.find("exhausted") != std::string::npos);
    }

    SECTION("Connections check - healthy") {
        auto health = HealthChecks::checkConnections(40, 100);

        REQUIRE(health.name == "connections");
        REQUIRE(health.status == HealthStatus::HEALTHY);
        REQUIRE(health.metrics["usage_percent"] == "40");
    }

    SECTION("Connections check - degraded") {
        auto health = HealthChecks::checkConnections(85, 100);

        REQUIRE(health.status == HealthStatus::DEGRADED);
    }

    SECTION("Connections check - full") {
        auto health = HealthChecks::checkConnections(100, 100);

        REQUIRE(health.status == HealthStatus::UNHEALTHY);
    }

    SECTION("Memory check - healthy") {
        auto health = HealthChecks::checkMemory(500, 1000);

        REQUIRE(health.name == "memory");
        REQUIRE(health.status == HealthStatus::HEALTHY);
    }

    SECTION("Memory check - high") {
        auto health = HealthChecks::checkMemory(900, 1000);

        REQUIRE(health.status == HealthStatus::DEGRADED);
    }

    SECTION("Memory check - critical") {
        auto health = HealthChecks::checkMemory(970, 1000);

        REQUIRE(health.status == HealthStatus::UNHEALTHY);
    }

    SECTION("Game tick check - healthy") {
        auto health = HealthChecks::checkGameTick(45.0, 50.0);

        REQUIRE(health.name == "game_tick");
        REQUIRE(health.status == HealthStatus::HEALTHY);
    }

    SECTION("Game tick check - slow") {
        auto health = HealthChecks::checkGameTick(80.0, 50.0);

        REQUIRE(health.status == HealthStatus::DEGRADED);
    }

    SECTION("Game tick check - very slow") {
        auto health = HealthChecks::checkGameTick(120.0, 50.0);

        REQUIRE(health.status == HealthStatus::UNHEALTHY);
    }

    SECTION("Network check - healthy") {
        auto health = HealthChecks::checkNetwork(true, 5);

        REQUIRE(health.name == "network");
        REQUIRE(health.status == HealthStatus::HEALTHY);
    }

    SECTION("Network check - not accepting") {
        auto health = HealthChecks::checkNetwork(false, 0);

        REQUIRE(health.status == HealthStatus::UNHEALTHY);
        REQUIRE(health.message.find("Not accepting") != std::string::npos);
    }

    SECTION("Network check - high error rate") {
        auto health = HealthChecks::checkNetwork(true, 15);

        REQUIRE(health.status == HealthStatus::DEGRADED);
    }

    SECTION("Network check - critical error rate") {
        auto health = HealthChecks::checkNetwork(true, 30);

        REQUIRE(health.status == HealthStatus::UNHEALTHY);
    }
}

TEST_CASE("HealthCheck - Cached health", "[health][cache]") {
    HealthCheckManager manager;

    SECTION("Cached health without running checks") {
        manager.registerComponent("test", []() {
            return ComponentHealth("test", HealthStatus::HEALTHY);
        });

        // Run checks
        manager.checkHealth();

        // Get cached (doesn't run checks again)
        auto cached = manager.getCachedHealth();
        REQUIRE(cached.components.count("test") == 1);
    }
}

TEST_CASE("HealthCheck - Component metrics", "[health][metrics]") {
    SECTION("Multiple metrics") {
        ComponentHealth health("test");
        health.addMetric("cpu_usage", "45.5");
        health.addMetric("memory_mb", "512");
        health.addMetric("requests_per_sec", "1000");

        REQUIRE(health.metrics.size() == 3);
        REQUIRE(health.metrics["cpu_usage"] == "45.5");
        REQUIRE(health.metrics["memory_mb"] == "512");
        REQUIRE(health.metrics["requests_per_sec"] == "1000");
    }

    SECTION("Overwrite metric") {
        ComponentHealth health("test");
        health.addMetric("counter", "10");
        health.addMetric("counter", "20");

        REQUIRE(health.metrics["counter"] == "20");
    }
}

TEST_CASE("HealthCheck - Thread safety", "[health][concurrency]") {
    HealthCheckManager manager;

    SECTION("Concurrent component registration") {
        std::vector<std::thread> threads;

        for (int i = 0; i < 10; i++) {
            threads.emplace_back([&, i]() {
                manager.registerComponent("component_" + std::to_string(i), [i]() {
                    return ComponentHealth("component_" + std::to_string(i), HealthStatus::HEALTHY);
                });
            });
        }

        for (auto& t : threads) {
            t.join();
        }

        auto health = manager.checkHealth();
        REQUIRE(health.components.size() == 10);
    }

    SECTION("Concurrent health checks") {
        manager.registerComponent("test", []() {
            return ComponentHealth("test", HealthStatus::HEALTHY);
        });

        std::vector<std::thread> threads;
        std::atomic<int> success_count{0};

        for (int i = 0; i < 100; i++) {
            threads.emplace_back([&]() {
                auto health = manager.checkHealth();
                if (health.overall_status == HealthStatus::HEALTHY) {
                    success_count++;
                }
            });
        }

        for (auto& t : threads) {
            t.join();
        }

        REQUIRE(success_count == 100);
    }
}

TEST_CASE("HealthCheck - Real-world scenarios", "[health][integration]") {
    SECTION("Simulated server health monitoring") {
        HealthCheckManager manager("1.0.0");

        // Register typical server components
        manager.registerComponent("database", []() {
            // Simulate database check
            return ComponentHealth("database", HealthStatus::HEALTHY, "Connection pool: 10/100");
        });

        manager.registerComponent("cache", []() {
            // Simulate cache check
            return ComponentHealth("cache", HealthStatus::HEALTHY, "Hit rate: 95%");
        });

        manager.registerComponent("thread_pool", []() {
            return HealthChecks::checkThreadPool(8, 16);
        });

        manager.registerComponent("connections", []() {
            return HealthChecks::checkConnections(50, 1000);
        });

        auto health = manager.checkHealth();

        REQUIRE(health.overall_status == HealthStatus::HEALTHY);
        REQUIRE(health.components.size() == 4);
        REQUIRE(health.getHTTPStatusCode() == 200);

        std::string json = health.toJSON();
        REQUIRE(!json.empty());
        REQUIRE(json.find("\"database\"") != std::string::npos);
        REQUIRE(json.find("\"cache\"") != std::string::npos);
    }

    SECTION("Degraded performance scenario") {
        HealthCheckManager manager;

        manager.registerComponent("cpu", []() {
            return ComponentHealth("cpu", HealthStatus::DEGRADED, "CPU usage high (85%)");
        });

        manager.registerComponent("memory", []() {
            return HealthChecks::checkMemory(900, 1000);
        });

        manager.registerComponent("network", []() {
            return ComponentHealth("network", HealthStatus::HEALTHY);
        });

        auto health = manager.checkHealth();

        // System is degraded but still serving traffic
        REQUIRE(health.overall_status == HealthStatus::DEGRADED);
        REQUIRE(health.getHTTPStatusCode() == 200); // Still returns 200
    }

    SECTION("Critical failure scenario") {
        HealthCheckManager manager;

        manager.registerComponent("database", []() {
            return ComponentHealth("database", HealthStatus::UNHEALTHY, "Connection failed");
        });

        manager.registerComponent("other_services", []() {
            return ComponentHealth("other_services", HealthStatus::HEALTHY);
        });

        auto health = manager.checkHealth();

        // One critical component failure -> overall unhealthy
        REQUIRE(health.overall_status == HealthStatus::UNHEALTHY);
        REQUIRE(health.getHTTPStatusCode() == 503); // Service unavailable
    }
}
