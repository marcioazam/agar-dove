/**
 * @file errors.hpp
 * @brief Typed error hierarchy for use with Result<T, E>.
 *
 * Provides domain-specific error types that carry category, message,
 * and context. These can be used as the E parameter in Result<T, E>
 * for richer error reporting than plain std::string.
 *
 * Hierarchy:
 *   Error (base)
 *     ├── ConfigError   — parse failures, validation, file access
 *     ├── NetworkError   — connection, protocol, timeout
 *     ├── GameError      — entity not found, boundary violation, tick timing
 *     └── RefactoringError — analysis, transformation, interface breakage
 *
 * @see result.hpp — Result<T, E> pattern that consumes these error types
 */

#pragma once

#include <string>
#include <vector>

namespace agar {

/**
 * @brief Base error type with category and context
 */
struct Error {
    enum class Category {
        CONFIGURATION,
        NETWORK,
        GAME_LOGIC,
        REFACTORING,
        MIGRATION
    };
    
    Category category;
    std::string message;
    std::string context;
    
    Error(Category cat, const std::string& msg, const std::string& ctx = "")
        : category(cat), message(msg), context(ctx) {}
};

/**
 * @brief Configuration-related errors
 */
struct ConfigError : public Error {
    enum class Type {
        PARSE_FAILED,
        VALIDATION_FAILED,
        FILE_ACCESS_FAILED
    };
    
    Type type;
    
    ConfigError(Type t, const std::string& msg, const std::string& ctx = "")
        : Error(Category::CONFIGURATION, msg, ctx), type(t) {}
};

/**
 * @brief Network-related errors
 */
struct NetworkError : public Error {
    enum class Type {
        CONNECTION_FAILED,
        PROTOCOL_VIOLATION,
        TIMEOUT,
        MESSAGE_TOO_LARGE
    };
    
    Type type;
    
    NetworkError(Type t, const std::string& msg, const std::string& ctx = "")
        : Error(Category::NETWORK, msg, ctx), type(t) {}
};

/**
 * @brief Game logic errors
 */
struct GameError : public Error {
    enum class Type {
        ENTITY_NOT_FOUND,
        WORLD_BOUNDARY_VIOLATION,
        TICK_TIMING_ERROR
    };
    
    Type type;
    
    GameError(Type t, const std::string& msg, const std::string& ctx = "")
        : Error(Category::GAME_LOGIC, msg, ctx), type(t) {}
};

/**
 * @brief Refactoring operation errors
 */
struct RefactoringError : public Error {
    enum class Type {
        ANALYSIS_FAILED,
        TRANSFORMATION_FAILED,
        VALIDATION_FAILED,
        INTERFACE_BROKEN,
        BEHAVIOR_CHANGED,
        DEPENDENCY_UNRESOLVED
    };
    
    Type type;
    std::string file_path;
    size_t line_number = 0;
    std::vector<std::string> suggestions;
    
    RefactoringError(Type t, const std::string& msg, const std::string& file = "")
        : Error(Category::REFACTORING, msg), type(t), file_path(file) {}
};

} // namespace agar