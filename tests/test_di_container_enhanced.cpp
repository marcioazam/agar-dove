/**
 * @file test_di_container_enhanced.cpp
 * @brief Comprehensive tests for the enhanced dependency injection container
 */

#include <catch2/catch_test_macros.hpp>
#include <rapidcheck.h>
#include "../include/agar_server/di_container.hpp"
#include "../include/agar_server/result.hpp"
#include <memory>
#include <thread>
#include <vector>
#include <chrono>

using namespace agar;

// Test interfaces and implementations
class ITestService {
public:
    virtual ~ITestService() = default;
    virtual std::string get_name() const = 0;
    virtual int get_id() const = 0;
};

class TestServiceImpl : public ITestService {
private:
    static int next_id_;
    int id_;
    
public:
    TestServiceImpl() : id_(++next_id_) {}
    
    std::string get_name() const override {
        return "TestService";
    }
    
    int get_id() const override {
        return id_;
    }
};

int TestServiceImpl::next_id_ = 0;

class IDependentService {
public:
    virtual ~IDependentService() = default;
    virtual std::string get_dependency_name() const = 0;
};

class DependentServiceImpl : public IDependentService {
private:
    std::shared_ptr<ITestService> dependency_;
    
public:
    explicit DependentServiceImpl(std::shared_ptr<ITestService> dep) 
        : dependency_(std::move(dep)) {}
    
    std::string get_dependency_name() const override {
        return dependency_ ? dependency_->get_name() : "null";
    }
};

// Circular dependency test classes
class ICircularA {
public:
    virtual ~ICircularA() = default;
    virtual std::string get_name() const = 0;
};

class ICircularB {
public:
    virtual ~ICircularB() = default;
    virtual std::string get_name() const = 0;
};

class CircularA : public ICircularA {
private:
    std::shared_ptr<ICircularB> b_;
    
public:
    CircularA(DIContainer& container) {
        auto result = container.resolve<ICircularB>();
        if (result.is_ok()) {
            b_ = result.value();
        }
    }
    
    std::string get_name() const override {
        return "CircularA";
    }
};

class CircularB : public ICircularB {
private:
    std::shared_ptr<ICircularA> a_;
    
public:
    CircularB(DIContainer& container) {
        auto result = container.resolve<ICircularA>();
        if (result.is_ok()) {
            a_ = result.value();
        }
    }
    
    std::string get_name() const override {
        return "CircularB";
    }
};

// Failing factory for error testing
class FailingService : public ITestService {
public:
    FailingService() {
        throw std::runtime_error("Intentional factory failure");
    }
    
    std::string get_name() const override { return "FailingService"; }
    int get_id() const override { return -1; }
};

TEST_CASE("Enhanced DI Container - Basic functionality", "[di][enhanced]") {
    DIContainer container;
    
    SECTION("Register and resolve with Result pattern") {
        container.register_type<ITestService, TestServiceImpl>(DIContainer::Lifetime::SINGLETON);
        
        REQUIRE(container.is_registered<ITestService>());
        
        auto result = container.resolve<ITestService>();
        REQUIRE(result.is_ok());
        REQUIRE(result.value() != nullptr);
        REQUIRE(result.value()->get_name() == "TestService");
    }
    
    SECTION("Unregistered type returns error") {
        auto result = container.resolve<ITestService>();
        REQUIRE(result.is_error());
        REQUIRE(result.error().type == DIError::Type::TYPE_NOT_REGISTERED);
        REQUIRE_FALSE(result.error().message.empty());
    }
    
    SECTION("Legacy exception-based resolution") {
        container.register_type<ITestService, TestServiceImpl>();
        
        auto service = container.resolve_or_throw<ITestService>();
        REQUIRE(service != nullptr);
        REQUIRE(service->get_name() == "TestService");
        
        // Test exception for unregistered type
        REQUIRE_THROWS_AS(container.resolve_or_throw<IDependentService>(), std::runtime_error);
    }
}

TEST_CASE("Enhanced DI Container - Lifetime management", "[di][enhanced][lifetime]") {
    DIContainer container;
    
    SECTION("Singleton lifetime") {
        container.register_type<ITestService, TestServiceImpl>(DIContainer::Lifetime::SINGLETON);
        
        auto result1 = container.resolve<ITestService>();
        auto result2 = container.resolve<ITestService>();
        
        REQUIRE(result1.is_ok());
        REQUIRE(result2.is_ok());
        REQUIRE(result1.value().get() == result2.value().get()); // Same instance
        REQUIRE(result1.value()->get_id() == result2.value()->get_id());
    }
    
    SECTION("Transient lifetime") {
        container.register_type<ITestService, TestServiceImpl>(DIContainer::Lifetime::TRANSIENT);
        
        auto result1 = container.resolve<ITestService>();
        auto result2 = container.resolve<ITestService>();
        
        REQUIRE(result1.is_ok());
        REQUIRE(result2.is_ok());
        REQUIRE(result1.value().get() != result2.value().get()); // Different instances
        REQUIRE(result1.value()->get_id() != result2.value()->get_id());
    }
    
    SECTION("Scoped lifetime") {
        container.register_type<ITestService, TestServiceImpl>(DIContainer::Lifetime::SCOPED);
        
        auto result1 = container.resolve<ITestService>();
        auto result2 = container.resolve<ITestService>();
        
        REQUIRE(result1.is_ok());
        REQUIRE(result2.is_ok());
        REQUIRE(result1.value().get() == result2.value().get()); // Same instance in scope
        
        // Clear scope and resolve again
        container.clear_scoped();
        auto result3 = container.resolve<ITestService>();
        
        REQUIRE(result3.is_ok());
        REQUIRE(result1.value().get() != result3.value().get()); // Different instance after scope clear
    }
}

TEST_CASE("Enhanced DI Container - Error handling", "[di][enhanced][errors]") {
    DIContainer container;
    
    SECTION("Factory failure handling") {
        container.register_type<ITestService, FailingService>();
        
        auto result = container.resolve<ITestService>();
        REQUIRE(result.is_error());
        REQUIRE(result.error().type == DIError::Type::FACTORY_FAILED);
        REQUIRE(result.error().message.find("Intentional factory failure") != std::string::npos);
    }
    
    SECTION("Custom factory with error handling") {
        auto failing_factory = []() -> Result<std::shared_ptr<ITestService>, DIError> {
            return DIError{DIError::Type::FACTORY_FAILED, "Custom factory error", "ITestService"};
        };
        
        container.register_factory<ITestService>(failing_factory);
        
        auto result = container.resolve<ITestService>();
        REQUIRE(result.is_error());
        REQUIRE(result.error().type == DIError::Type::FACTORY_FAILED);
        REQUIRE(result.error().message == "Custom factory error");
    }
    
    SECTION("Simple factory with null pointer") {
        auto null_factory = []() -> std::shared_ptr<ITestService> {
            return nullptr;
        };
        
        container.register_simple_factory<ITestService>(null_factory);
        
        auto result = container.resolve<ITestService>();
        REQUIRE(result.is_error());
        REQUIRE(result.error().type == DIError::Type::FACTORY_FAILED);
        REQUIRE(result.error().message.find("null pointer") != std::string::npos);
    }
}

TEST_CASE("Enhanced DI Container - Thread safety", "[di][enhanced][threading]") {
    DIContainer container;
    container.register_type<ITestService, TestServiceImpl>(DIContainer::Lifetime::SINGLETON);
    
    SECTION("Concurrent singleton resolution") {
        std::vector<std::shared_ptr<ITestService>> services;
        std::vector<std::thread> threads;
        std::mutex services_mutex;
        
        // Launch multiple threads to resolve the same singleton
        for (int i = 0; i < 10; ++i) {
            threads.emplace_back([&container, &services, &services_mutex]() {
                auto result = container.resolve<ITestService>();
                if (result.is_ok()) {
                    std::lock_guard<std::mutex> lock(services_mutex);
                    services.push_back(result.value());
                }
            });
        }
        
        // Wait for all threads to complete
        for (auto& thread : threads) {
            thread.join();
        }
        
        // All services should be the same instance
        REQUIRE(services.size() == 10);
        for (size_t i = 1; i < services.size(); ++i) {
            REQUIRE(services[0].get() == services[i].get());
        }
    }
}

TEST_CASE("Enhanced DI Container - Diagnostics", "[di][enhanced][diagnostics]") {
    DIContainer container;
    
    SECTION("Registration and instance counting") {
        REQUIRE(container.registration_count() == 0);
        REQUIRE(container.scoped_instance_count() == 0);
        
        container.register_type<ITestService, TestServiceImpl>(DIContainer::Lifetime::SCOPED);
        REQUIRE(container.registration_count() == 1);
        REQUIRE(container.scoped_instance_count() == 0);
        
        auto result = container.resolve<ITestService>();
        REQUIRE(result.is_ok());
        REQUIRE(container.scoped_instance_count() == 1);
        
        container.clear_scoped();
        REQUIRE(container.scoped_instance_count() == 0);
        REQUIRE(container.registration_count() == 1); // Registration still exists
        
        container.clear();
        REQUIRE(container.registration_count() == 0);
    }
    
    SECTION("Resolution state tracking") {
        REQUIRE_FALSE(container.is_resolving());
        
        // This is harder to test directly due to the synchronous nature,
        // but we can verify the method exists and returns false when not resolving
        container.register_type<ITestService, TestServiceImpl>();
        auto result = container.resolve<ITestService>();
        REQUIRE(result.is_ok());
        REQUIRE_FALSE(container.is_resolving()); // Should be false after resolution
    }
}

// Property-based tests
TEST_CASE("Property: DI Container maintains singleton invariant", "[di][property]") {
    // **Validates: Requirements 3.2, 8.1**
    rc::check("Singleton instances are always the same", []() {
        DIContainer container;
        container.register_type<ITestService, TestServiceImpl>(DIContainer::Lifetime::SINGLETON);
        
        auto result1 = container.resolve<ITestService>();
        auto result2 = container.resolve<ITestService>();
        
        RC_ASSERT(result1.is_ok());
        RC_ASSERT(result2.is_ok());
        RC_ASSERT(result1.value().get() == result2.value().get());
        RC_ASSERT(result1.value()->get_id() == result2.value()->get_id());
    });
}

TEST_CASE("Property: DI Container creates unique transient instances", "[di][property]") {
    // **Validates: Requirements 3.2, 8.1**
    rc::check("Transient instances are always different", []() {
        DIContainer container;
        container.register_type<ITestService, TestServiceImpl>(DIContainer::Lifetime::TRANSIENT);
        
        auto result1 = container.resolve<ITestService>();
        auto result2 = container.resolve<ITestService>();
        
        RC_ASSERT(result1.is_ok());
        RC_ASSERT(result2.is_ok());
        RC_ASSERT(result1.value().get() != result2.value().get());
        RC_ASSERT(result1.value()->get_id() != result2.value()->get_id());
    });
}

TEST_CASE("Property: DI Container error handling is consistent", "[di][property]") {
    // **Validates: Requirements 3.2, 8.1**
    rc::check("Unregistered types always return TYPE_NOT_REGISTERED error", []() {
        DIContainer container;
        
        auto result = container.resolve<ITestService>();
        
        RC_ASSERT(result.is_error());
        RC_ASSERT(result.error().type == DIError::Type::TYPE_NOT_REGISTERED);
        RC_ASSERT(!result.error().message.empty());
    });
}