/**
 * @file test_infrastructure.cpp
 * @brief Tests for the refactoring infrastructure components
 */

#include <catch2/catch_test_macros.hpp>
#include <rapidcheck.h>
#include "../include/agar_server/result.hpp"
#include "../include/agar_server/errors.hpp"
#include "../include/agar_server/di_container.hpp"
#include "../src/utils/code_analyzer.hpp"

using namespace agar;

// Test Result pattern
TEST_CASE("Result pattern handles success and error cases", "[infrastructure][result]") {
    SECTION("Success case") {
        Result<int> success_result(42);
        
        REQUIRE(success_result.is_ok());
        REQUIRE_FALSE(success_result.is_error());
        REQUIRE(success_result.value() == 42);
        REQUIRE(success_result.value_or(0) == 42);
    }
    
    SECTION("Error case") {
        Result<int> error_result(std::string("Something went wrong"));
        
        REQUIRE_FALSE(error_result.is_ok());
        REQUIRE(error_result.is_error());
        REQUIRE(error_result.error() == "Something went wrong");
        REQUIRE(error_result.value_or(99) == 99);
    }
}

// Test Error types
TEST_CASE("Error types provide structured error information", "[infrastructure][errors]") {
    SECTION("ConfigError") {
        ConfigError config_err(ConfigError::Type::PARSE_FAILED, 
                              "Invalid JSON syntax", 
                              "config.json:line 5");
        
        REQUIRE(config_err.category == Error::Category::CONFIGURATION);
        REQUIRE(config_err.type == ConfigError::Type::PARSE_FAILED);
        REQUIRE(config_err.message == "Invalid JSON syntax");
        REQUIRE(config_err.context == "config.json:line 5");
    }
    
    SECTION("NetworkError") {
        NetworkError net_err(NetworkError::Type::CONNECTION_FAILED,
                            "Connection timeout");
        
        REQUIRE(net_err.category == Error::Category::NETWORK);
        REQUIRE(net_err.type == NetworkError::Type::CONNECTION_FAILED);
    }
}

// Mock interface for DI testing
class ITestService {
public:
    virtual ~ITestService() = default;
    virtual std::string get_name() const = 0;
};

class TestServiceImpl : public ITestService {
public:
    std::string get_name() const override {
        return "TestService";
    }
};

// Test Dependency Injection Container
TEST_CASE("DI Container manages component lifetimes", "[infrastructure][di]") {
    DIContainer container;
    
    SECTION("Register and resolve singleton") {
        container.register_type<ITestService, TestServiceImpl>(DIContainer::Lifetime::SINGLETON);
        
        REQUIRE(container.is_registered<ITestService>());
        
        // Test new Result-based API
        auto result1 = container.resolve<ITestService>();
        auto result2 = container.resolve<ITestService>();
        
        REQUIRE(result1.is_ok());
        REQUIRE(result2.is_ok());
        REQUIRE(result1.value() != nullptr);
        REQUIRE(result2.value() != nullptr);
        REQUIRE(result1.value().get() == result2.value().get()); // Same instance for singleton
        REQUIRE(result1.value()->get_name() == "TestService");
        
        // Test legacy exception-based API for backward compatibility
        auto service1 = container.resolve_or_throw<ITestService>();
        auto service2 = container.resolve_or_throw<ITestService>();
        REQUIRE(service1.get() == service2.get()); // Same instance for singleton
    }
    
    SECTION("Register and resolve transient") {
        container.register_type<ITestService, TestServiceImpl>(DIContainer::Lifetime::TRANSIENT);
        
        auto result1 = container.resolve<ITestService>();
        auto result2 = container.resolve<ITestService>();
        
        REQUIRE(result1.is_ok());
        REQUIRE(result2.is_ok());
        REQUIRE(result1.value() != nullptr);
        REQUIRE(result2.value() != nullptr);
        REQUIRE(result1.value().get() != result2.value().get()); // Different instances for transient
    }
    
    SECTION("Unregistered type returns error") {
        auto result = container.resolve<ITestService>();
        REQUIRE(result.is_error());
        REQUIRE(result.error().type == DIError::Type::TYPE_NOT_REGISTERED);
        
        // Legacy exception-based API should still throw
        REQUIRE_THROWS_AS(container.resolve_or_throw<ITestService>(), std::runtime_error);
    }
    
    SECTION("Enhanced lifecycle management") {
        // Test scoped lifetime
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

// Test Code Analyzer
TEST_CASE("Code Analyzer identifies quality issues", "[infrastructure][analyzer]") {
    CodeAnalyzer analyzer;
    
    SECTION("Line counting") {
        // Create a temporary test file
        std::filesystem::path temp_file = "test_temp.cpp";
        std::ofstream file(temp_file);
        file << "line 1\nline 2\nline 3\n";
        file.close();
        
        auto analysis = analyzer.analyze_file(temp_file);
        REQUIRE(analysis.metrics.line_count == 3);
        
        // Clean up
        std::filesystem::remove(temp_file);
    }
    
    SECTION("Size limit detection") {
        std::filesystem::path temp_file = "test_large.cpp";
        std::ofstream file(temp_file);
        
        // Write more than 500 lines
        for (int i = 0; i < 600; ++i) {
            file << "// Line " << i << "\n";
        }
        file.close();
        
        REQUIRE(analyzer.exceeds_size_limit(temp_file, 500));
        
        auto analysis = analyzer.analyze_file(temp_file);
        REQUIRE(analysis.needs_refactoring);
        REQUIRE_FALSE(analysis.issues.empty());
        
        // Clean up
        std::filesystem::remove(temp_file);
    }
}

// Property-based test for Result pattern
TEST_CASE("Property: Result pattern preserves value integrity", "[infrastructure][property]") {
    rc::check("Result preserves success values", []() {
        auto value = *rc::gen::arbitrary<int>();
        Result<int> result(value);
        
        RC_ASSERT(result.is_ok());
        RC_ASSERT(result.value() == value);
        RC_ASSERT(result.value_or(0) == value);
    });
    
    rc::check("Result preserves error messages", []() {
        auto error_msg = *rc::gen::arbitrary<std::string>();
        Result<int> result(error_msg);
        
        RC_ASSERT(result.is_error());
        RC_ASSERT(result.error() == error_msg);
    });
}