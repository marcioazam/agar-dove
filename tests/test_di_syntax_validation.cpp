/**
 * @file test_di_syntax_validation.cpp
 * @brief Simple syntax validation for DI container implementation
 */

#include "../include/agar_server/di_container.hpp"
#include "../include/agar_server/result.hpp"
#include <memory>
#include <iostream>

using namespace agar;

// Simple test interface
class ISimpleService {
public:
    virtual ~ISimpleService() = default;
    virtual std::string getName() const = 0;
};

class SimpleServiceImpl : public ISimpleService {
public:
    std::string getName() const override {
        return "SimpleService";
    }
};

int main() {
    try {
        DIContainer container;
        
        // Test basic registration
        container.register_type<ISimpleService, SimpleServiceImpl>(DIContainer::Lifetime::SINGLETON);
        
        // Test resolution with Result pattern
        auto result = container.resolve<ISimpleService>();
        if (result.is_ok()) {
            std::cout << "✓ DI Container resolution successful: " << result.value()->getName() << std::endl;
        } else {
            std::cout << "✗ DI Container resolution failed: " << result.error().message << std::endl;
            return 1;
        }
        
        // Test legacy API
        auto service = container.resolve_or_throw<ISimpleService>();
        std::cout << "✓ Legacy API works: " << service->getName() << std::endl;
        
        // Test diagnostics
        std::cout << "✓ Registration count: " << container.registration_count() << std::endl;
        std::cout << "✓ Scoped instance count: " << container.scoped_instance_count() << std::endl;
        
        std::cout << "All syntax validation tests passed!" << std::endl;
        return 0;
        
    } catch (const std::exception& e) {
        std::cout << "✗ Exception: " << e.what() << std::endl;
        return 1;
    }
}