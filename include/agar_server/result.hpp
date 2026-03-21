/**
 * @file result.hpp
 * @brief Result<T, E> — type-safe error handling without exceptions.
 *
 * Provides a monadic result type for operations that may fail with
 * expected error conditions. Exceptions are reserved for truly
 * unrecoverable situations; all business-logic errors use Result.
 *
 * Features:
 *   - Value-returning results: Result<T, E>
 *   - Void results: Result<void, E>  (success = no value, just "ok")
 *   - Default error type: std::string
 *   - Implicit conversion from T when T != E
 *   - Safe access: is_ok(), value(), error(), value_or(default)
 *   - Bool conversion: if (result) { ... }
 *   - Monadic: map() to transform success values
 *   - Factory helpers: ok(), ok(val), error<T,E>(err)
 *
 * Usage:
 * @code
 *   Result<Player*, std::string> findPlayer(uint32_t id) {
 *       if (id == 0) return Result<Player*, std::string>::failure("Invalid ID");
 *       return Result<Player*, std::string>::success(players_[id]);
 *   }
 *
 *   auto result = findPlayer(42);
 *   if (result.is_ok()) {
 *       Player* p = result.value();
 *   } else {
 *       log(result.error());
 *   }
 *
 *   // Void result:
 *   Result<void> removePlayer(uint32_t id) {
 *       if (!exists(id)) return std::string("Not found");
 *       erase(id);
 *       return ok();
 *   }
 * @endcode
 *
 * @see interfaces.hpp — all interface methods return Result
 * @see errors.hpp     — custom error types for specific domains
 */

#pragma once

#include <variant>
#include <string>
#include <type_traits>
#include <optional>

namespace agar {

/**
 * @brief Empty type for void Results
 */
struct Unit {};

/**
 * @brief Wrapper to distinguish success from error when types are the same
 */
template<typename T>
struct SuccessValue {
    T value;
    explicit SuccessValue(T v) : value(std::move(v)) {}
};

template<typename E>
struct ErrorValue {
    E error;
    explicit ErrorValue(E e) : error(std::move(e)) {}
};

/**
 * @brief Result type implementing the Result pattern for error handling
 *
 * @tparam T Success value type (use Unit for void operations)
 * @tparam E Error type (defaults to std::string)
 */
template<typename T, typename E = std::string>
class Result {
private:
    // When T == E, we need a different storage strategy
    static constexpr bool same_types = std::is_same_v<T, E>;

    // Use optional<T> for value, bool+T for same types
    std::conditional_t<same_types, T, std::variant<T, E>> storage_;
    bool is_success_;

    // Private constructors
    template<bool SameTypes = same_types>
    Result(SuccessValue<T> sv, std::enable_if_t<SameTypes, int> = 0)
        : storage_(std::move(sv.value)), is_success_(true) {}

    template<bool SameTypes = same_types>
    Result(ErrorValue<E> ev, std::enable_if_t<SameTypes, int> = 0)
        : storage_(std::move(ev.error)), is_success_(false) {}

    template<bool SameTypes = same_types>
    Result(SuccessValue<T> sv, std::enable_if_t<!SameTypes, int> = 0)
        : storage_(std::move(sv.value)), is_success_(true) {}

    template<bool SameTypes = same_types>
    Result(ErrorValue<E> ev, std::enable_if_t<!SameTypes, int> = 0)
        : storage_(std::move(ev.error)), is_success_(false) {}

public:
    /**
     * @brief Create a successful result
     */
    static Result success(T value) {
        return Result(SuccessValue<T>(std::move(value)));
    }

    /**
     * @brief Create a failed result
     */
    static Result failure(E error) {
        return Result(ErrorValue<E>(std::move(error)));
    }

    // Allow implicit conversion from T when T != E (convenience)
    template<typename U = T, typename = std::enable_if_t<!same_types && std::is_convertible_v<U, T>>>
    Result(U&& value) : storage_(std::forward<U>(value)), is_success_(true) {}

    /**
     * @brief Check if result contains a success value
     */
    bool is_ok() const noexcept {
        return is_success_;
    }

    /**
     * @brief Check if result contains an error
     */
    bool is_error() const noexcept {
        return !is_success_;
    }

    /**
     * @brief Get the success value (throws if error)
     */
    const T& value() const {
        if constexpr (same_types) {
            return storage_;
        } else {
            return std::get<T>(storage_);
        }
    }

    /**
     * @brief Get the success value (throws if error)
     */
    T& value() {
        if constexpr (same_types) {
            return storage_;
        } else {
            return std::get<T>(storage_);
        }
    }

    /**
     * @brief Get the error value (throws if success)
     */
    const E& error() const {
        if constexpr (same_types) {
            return storage_;
        } else {
            return std::get<E>(storage_);
        }
    }

    /**
     * @brief Get value or default if error.
     */
    T value_or(const T& default_value) const {
        return is_ok() ? value() : default_value;
    }

    /**
     * @brief Transform the success value with a function.
     *
     * If this Result is a success, applies @p fn to the value and returns
     * a new Result with the transformed value. If this is an error, the
     * error is forwarded unchanged.
     *
     * @tparam F Callable with signature U(const T&)
     * @param fn Transformation function
     * @return Result<U, E> with transformed value or forwarded error
     *
     * @code
     *   Result<int> r = ok(42);
     *   Result<std::string> s = r.map([](int v) { return std::to_string(v); });
     * @endcode
     */
    template<typename F>
    auto map(F&& fn) const -> Result<decltype(fn(std::declval<T>())), E> {
        using U = decltype(fn(std::declval<T>()));
        if (is_ok()) {
            return Result<U, E>::success(fn(value()));
        }
        return Result<U, E>::failure(error());
    }

    /**
     * @brief Convert to bool (true if success).
     */
    explicit operator bool() const noexcept {
        return is_ok();
    }

    // Compatibility aliases
    bool isSuccess() const noexcept { return is_ok(); }
    const E& getError() const { return error(); }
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
    return Result<T>::success(std::forward<T>(value));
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
    return Result<T, E>::failure(std::forward<E>(err));
}

} // namespace agar
