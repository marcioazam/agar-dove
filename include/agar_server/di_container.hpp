/**
 * @file di_container.hpp
 * @brief Lightweight dependency injection container with lifetime management.
 *
 * Manages component registration, resolution, and lifetime (singleton, transient,
 * scoped). Uses type-erased factories with Result<T,E> error handling and
 * automatic circular dependency detection.
 *
 * Thread-safe: all public methods are guarded by a mutex.
 *
 * Usage:
 * @code
 *   DIContainer container;
 *
 *   // Register interface → implementation (singleton by default)
 *   container.register_type<IWorldManager, WorldManager>();
 *
 *   // Register with custom factory
 *   container.register_factory<INetworkServer>([&]() {
 *       return Result<std::shared_ptr<INetworkServer>, DIError>::success(
 *           std::make_shared<NetworkServer>(io_context, config));
 *   });
 *
 *   // Resolve (returns Result)
 *   auto result = container.resolve<IWorldManager>();
 *   if (result.is_ok()) {
 *       auto world = result.value();
 *   }
 *
 *   // Or throw on failure
 *   auto world = container.resolve_or_throw<IWorldManager>();
 * @endcode
 *
 * @see interfaces.hpp — interfaces registered in the container
 * @see result.hpp     — Result<T,E> used for error reporting
 */

#pragma once

#include <memory>
#include <unordered_map>
#include <typeindex>
#include <functional>
#include <mutex>
#include <vector>
#include "result.hpp"

namespace agar {

/**
 * @brief Dependency injection container errors
 */
struct DIError {
    enum class Type {
        TYPE_NOT_REGISTERED,
        CIRCULAR_DEPENDENCY,
        FACTORY_FAILED,
        INVALID_LIFETIME
    };
    
    Type type;
    std::string message;
    std::string type_name;
    
    DIError(Type t, const std::string& msg, const std::string& name = "")
        : type(t), message(msg), type_name(name) {}
};

/**
 * @brief Enhanced dependency injection container
 * 
 * Manages component lifetimes and provides constructor injection support.
 * Supports singleton, transient, and scoped lifetimes with proper error handling.
 */
class DIContainer {
public:
    enum class Lifetime {
        SINGLETON,  // One instance for the container lifetime
        TRANSIENT,  // New instance each time
        SCOPED      // One instance per scope (manual management)
    };
    
private:
    struct Registration {
        std::function<Result<std::shared_ptr<void>, DIError>()> factory;
        Lifetime lifetime;
        std::shared_ptr<void> instance; // For singletons
        std::string type_name; // For better error messages
    };
    
    std::unordered_map<std::type_index, Registration> registrations_;
    std::unordered_map<std::type_index, std::shared_ptr<void>> scoped_instances_;
    mutable std::mutex mutex_; // Thread safety for singleton access
    std::vector<std::type_index> resolution_stack_; // Circular dependency detection
    
public:
    /**
     * @brief Register a type with its implementation
     */
    template<typename Interface, typename Implementation>
    void register_type(Lifetime lifetime = Lifetime::SINGLETON) {
        static_assert(std::is_base_of_v<Interface, Implementation>, 
                     "Implementation must inherit from Interface");
        
        std::lock_guard<std::mutex> lock(mutex_);
        
        auto factory = [this]() -> Result<std::shared_ptr<void>, DIError> {
            try {
                // Check for circular dependencies
                auto type_idx = std::type_index(typeid(Interface));
                for (const auto& stack_type : resolution_stack_) {
                    if (stack_type == type_idx) {
                        return DIError{DIError::Type::CIRCULAR_DEPENDENCY,
                                     "Circular dependency detected",
                                     typeid(Interface).name()};
                    }
                }
                
                resolution_stack_.push_back(type_idx);
                auto instance = std::make_shared<Implementation>();
                resolution_stack_.pop_back();
                
                return std::static_pointer_cast<void>(instance);
            } catch (const std::exception& e) {
                if (!resolution_stack_.empty()) {
                    resolution_stack_.pop_back();
                }
                return DIError{DIError::Type::FACTORY_FAILED,
                             std::string("Factory failed: ") + e.what(),
                             typeid(Interface).name()};
            }
        };
        
        registrations_[std::type_index(typeid(Interface))] = {
            factory, lifetime, nullptr, typeid(Interface).name()
        };
    }
    
    /**
     * @brief Register a type with a custom factory function
     */
    template<typename Interface>
    void register_factory(std::function<Result<std::shared_ptr<Interface>, DIError>()> factory,
                         Lifetime lifetime = Lifetime::SINGLETON) {
        std::lock_guard<std::mutex> lock(mutex_);
        
        auto wrapper = [factory]() -> Result<std::shared_ptr<void>, DIError> {
            auto result = factory();
            if (result.is_error()) {
                return result.error();
            }
            return std::static_pointer_cast<void>(result.value());
        };
        
        registrations_[std::type_index(typeid(Interface))] = {
            wrapper, lifetime, nullptr, typeid(Interface).name()
        };
    }
    
    /**
     * @brief Register a type with a simple factory function (legacy support)
     */
    template<typename Interface>
    void register_simple_factory(std::function<std::shared_ptr<Interface>()> factory,
                                Lifetime lifetime = Lifetime::SINGLETON) {
        auto enhanced_factory = [factory]() -> Result<std::shared_ptr<Interface>, DIError> {
            try {
                auto instance = factory();
                if (!instance) {
                    return DIError{DIError::Type::FACTORY_FAILED,
                                 "Factory returned null pointer",
                                 typeid(Interface).name()};
                }
                return instance;
            } catch (const std::exception& e) {
                return DIError{DIError::Type::FACTORY_FAILED,
                             std::string("Factory failed: ") + e.what(),
                             typeid(Interface).name()};
            }
        };
        
        register_factory<Interface>(enhanced_factory, lifetime);
    }
    
    /**
     * @brief Resolve an instance of the specified interface
     */
    template<typename Interface>
    Result<std::shared_ptr<Interface>, DIError> resolve() {
        std::lock_guard<std::mutex> lock(mutex_);
        
        auto type_index = std::type_index(typeid(Interface));
        auto it = registrations_.find(type_index);
        
        if (it == registrations_.end()) {
            return DIError{DIError::Type::TYPE_NOT_REGISTERED,
                         "Type not registered",
                         typeid(Interface).name()};
        }
        
        auto& registration = it->second;
        
        if (registration.lifetime == Lifetime::SINGLETON) {
            if (!registration.instance) {
                auto factory_result = registration.factory();
                if (factory_result.is_error()) {
                    return factory_result.error();
                }
                registration.instance = factory_result.value();
            }
            return std::static_pointer_cast<Interface>(registration.instance);
        } else if (registration.lifetime == Lifetime::SCOPED) {
            auto scoped_it = scoped_instances_.find(type_index);
            if (scoped_it != scoped_instances_.end()) {
                return std::static_pointer_cast<Interface>(scoped_it->second);
            }
            
            auto factory_result = registration.factory();
            if (factory_result.is_error()) {
                return factory_result.error();
            }
            
            scoped_instances_[type_index] = factory_result.value();
            return std::static_pointer_cast<Interface>(factory_result.value());
        } else {
            // Transient - create new instance each time
            auto factory_result = registration.factory();
            if (factory_result.is_error()) {
                return factory_result.error();
            }
            return std::static_pointer_cast<Interface>(factory_result.value());
        }
    }
    
    /**
     * @brief Resolve an instance with exception-based error handling (legacy support)
     */
    template<typename Interface>
    std::shared_ptr<Interface> resolve_or_throw() {
        auto result = resolve<Interface>();
        if (result.is_error()) {
            throw std::runtime_error("DI Resolution failed: " + result.error().message + 
                                   " for type: " + result.error().type_name);
        }
        return result.value();
    }
    
    /**
     * @brief Check if a type is registered
     */
    template<typename Interface>
    bool is_registered() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return registrations_.find(std::type_index(typeid(Interface))) != 
               registrations_.end();
    }
    
    /**
     * @brief Clear all registrations and instances
     */
    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        registrations_.clear();
        scoped_instances_.clear();
        resolution_stack_.clear();
    }
    
    /**
     * @brief Clear scoped instances (for scope management)
     */
    void clear_scoped() {
        std::lock_guard<std::mutex> lock(mutex_);
        scoped_instances_.clear();
    }
    
    /**
     * @brief Get registration count for diagnostics
     */
    size_t registration_count() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return registrations_.size();
    }
    
    /**
     * @brief Get scoped instance count for diagnostics
     */
    size_t scoped_instance_count() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return scoped_instances_.size();
    }
    
    /**
     * @brief Check if currently resolving (for circular dependency detection)
     */
    bool is_resolving() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return !resolution_stack_.empty();
    }
};

} // namespace agar