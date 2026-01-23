/**
 * @file result.hpp
 * @brief Result pattern implementation for error handling
 * 
 * Provides a type-safe way to handle operations that may fail,
 * avoiding exceptions for expected error conditions. Supports both
 * value-returning and void operations.
 */

#pragma once

#include <variant>
#include <string>
#include <type_traits>

namespace agar {

/**
 * @brief Empty type for void Results
 */
struct Unit {};

/**
 * @brief Result type implementing the Result pattern for error handling
 * 
 * @tparam T Success value type (use Unit for void operations)
 * @tparam E Error type (defaults to std::string)
 */
template<typename T, typename E = std::string>
class Result {
private:
    std::variant<T, E> value_;
    
public:
    /**
     * @brief Construct a successful result (move)
     */
    Result(T&& value) : value_(std::move(value)) {}
    
    /**
     * @brief Construct a successful result (copy)
     */
    Result(const T& value) : value_(value) {}
    
    /**
     * @brief Construct an error result (copy)
     */
    Result(const E& error) : value_(error) {}
    
    /**
     * @brief Construct an error result (move)
     */
    Result(E&& error) : value_(std::move(error)) {}
    
    /**
     * @brief Check if result contains a success value
     */
    bool is_ok() const noexcept { 
        return std::holds_alternative<T>(value_); 
    }
    
    /**
     * @brief Check if result contains an error
     */
    bool is_error() const noexcept { 
        return std::holds_alternative<E>(value_); 
    }
    
    /**
     * @brief Get the success value (throws if error)
     */
    const T& value() const { 
        return std::get<T>(value_); 
    }
    
    /**
     * @brief Get the success value (throws if error)
     */
    T& value() { 
        return std::get<T>(value_); 
    }
    
    /**
     * @brief Get the error value (throws if success)
     */
    const E& error() const { 
        return std::get<E>(value_); 
    }
    
    /**
     * @brief Get value or default if error
     */
    T value_or(const T& default_value) const {
        return is_ok() ? value() : default_value;
    }
    
    /**
     * @brief Convert to bool (true if success)
     */
    explicit operator bool() const noexcept {
        return is_ok();
    }

    // Compatibility aliases
    bool isSuccess() const noexcept { return is_ok(); }
    const E& getError() const { return error(); }

    // Static factory methods for compatibility
    static Result success(T value) { return Result(std::move(value)); }
    static Result failure(E err) { return Result(std::move(err)); }
};

/**
 * @brief Specialization for void operations
 */
template<typename E>
class Result<void, E> {
private:
    std::variant<Unit, E> value_;
    
public:
    /**
     * @brief Construct a successful void result
     */
    Result() : value_(Unit{}) {}
    
    /**
     * @brief Construct an error result (copy)
     */
    Result(const E& error) : value_(error) {}
    
    /**
     * @brief Construct an error result (move)
     */
    Result(E&& error) : value_(std::move(error)) {}
    
    /**
     * @brief Check if result is successful
     */
    bool is_ok() const noexcept { 
        return std::holds_alternative<Unit>(value_); 
    }
    
    /**
     * @brief Check if result contains an error
     */
    bool is_error() const noexcept { 
        return std::holds_alternative<E>(value_); 
    }
    
    /**
     * @brief Get the error value (throws if success)
     */
    const E& error() const { 
        return std::get<E>(value_); 
    }
    
    /**
     * @brief Convert to bool (true if success)
     */
    explicit operator bool() const noexcept {
        return is_ok();
    }

    // Compatibility aliases
    bool isSuccess() const noexcept { return is_ok(); }
    const E& getError() const { return error(); }

    // Static factory methods for compatibility
    static Result success() { return Result(); }
    static Result failure(E err) { return Result(std::move(err)); }
};

/**
 * @brief Helper function to create successful Result<void>
 */
inline Result<void> ok() {
    return Result<void>();
}

/**
 * @brief Helper function to create successful Result<T>
 */
template<typename T>
Result<T> ok(T&& value) {
    return Result<T>(std::forward<T>(value));
}

/**
 * @brief Helper function to create error Result
 */
template<typename E>
Result<void, E> error(E&& err) {
    return Result<void, E>(std::forward<E>(err));
}

/**
 * @brief Helper function to create error Result with value type
 */
template<typename T, typename E>
Result<T, E> error(E&& err) {
    return Result<T, E>(std::forward<E>(err));
}

} // namespace agar