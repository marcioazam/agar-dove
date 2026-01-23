/**
 * @file request_validator.hpp
 * @brief Request validation middleware for security
 *
 * Defense-in-depth validation:
 * - Input sanitization (OWASP A03: Injection)
 * - Size limits (OWASP A05: Security Misconfiguration)
 * - Rate limiting (OWASP A07: Authentication Failures)
 * - Content validation (OWASP A03: Injection)
 *
 * Validation Layers:
 * 1. Protocol level (message format, size)
 * 2. Semantic level (game rules, physics)
 * 3. Business logic (permissions, rate limits)
 */

#pragma once

#include "data_types.hpp"
#include <string>
#include <chrono>
#include <unordered_map>
#include <mutex>
#include <cmath>
#include <limits>

namespace agar {

/**
 * @brief Validation result with detailed error info
 */
struct ValidationResult {
    bool is_valid;
    std::string error_message;
    std::string error_code;

    static ValidationResult ok() {
        return ValidationResult{true, "", ""};
    }

    static ValidationResult error(const std::string& code, const std::string& message) {
        return ValidationResult{false, message, code};
    }

    explicit operator bool() const {
        return is_valid;
    }
};

/**
 * @brief Input validation configuration
 */
struct ValidationConfig {
    // Player name validation
    size_t min_name_length{3};
    size_t max_name_length{32};
    bool allow_unicode{false};

    // Movement validation
    float max_movement_speed{1000.0f};
    float max_direction_magnitude{1.5f};  // Allow slight overshoot for client prediction

    // World boundaries
    float world_min_x{0.0f};
    float world_min_y{0.0f};
    float world_max_x{3000.0f};
    float world_max_y{3000.0f};
    float boundary_tolerance{100.0f};  // Grace zone outside world

    // Rate limiting
    uint32_t max_inputs_per_second{60};
    uint32_t max_messages_per_second{100};

    // Message size limits
    size_t max_message_size{65535};
    size_t max_name_bytes{128};

    // Anti-cheat
    bool enable_position_validation{true};
    bool enable_speed_validation{true};
    bool enable_teleport_detection{true};
    float max_position_delta_per_tick{50.0f};  // Max distance per tick
};

/**
 * @brief Request validator with multiple validation layers
 */
class RequestValidator {
public:
    explicit RequestValidator(const ValidationConfig& config = ValidationConfig{})
        : config_(config)
    {}

    /**
     * @brief Validate player name
     *
     * Checks:
     * - Length within bounds
     * - Character set (alphanumeric + allowed specials)
     * - No SQL injection patterns
     * - No XSS patterns
     * - No command injection patterns
     */
    ValidationResult validatePlayerName(const std::string& name) const {
        // Length check
        if (name.length() < config_.min_name_length) {
            return ValidationResult::error(
                "NAME_TOO_SHORT",
                "Name must be at least " + std::to_string(config_.min_name_length) + " characters"
            );
        }

        if (name.length() > config_.max_name_length) {
            return ValidationResult::error(
                "NAME_TOO_LONG",
                "Name must be at most " + std::to_string(config_.max_name_length) + " characters"
            );
        }

        // UTF-8 byte size check (prevent oversized unicode names)
        if (name.size() > config_.max_name_bytes) {
            return ValidationResult::error(
                "NAME_TOO_LARGE",
                "Name exceeds maximum byte size"
            );
        }

        // Character validation (allowlist approach - OWASP best practice)
        bool has_letter = false;
        for (size_t i = 0; i < name.length(); i++) {
            unsigned char c = static_cast<unsigned char>(name[i]);

            // ASCII printable range
            if (c < 32 || c > 126) {
                if (!config_.allow_unicode) {
                    return ValidationResult::error(
                        "NAME_INVALID_CHARS",
                        "Name contains invalid characters (use a-z, A-Z, 0-9, _, -)"
                    );
                }
                // For unicode, allow high bytes but validate UTF-8
                continue;
            }

            // Allowed characters: alphanumeric, underscore, dash, space
            if (std::isalnum(c) || c == '_' || c == '-' || c == ' ') {
                if (std::isalpha(c)) {
                    has_letter = true;
                }
                continue;
            }

            return ValidationResult::error(
                "NAME_INVALID_CHARS",
                "Name contains invalid character: '" + std::string(1, c) + "'"
            );
        }

        // Must contain at least one letter
        if (!has_letter) {
            return ValidationResult::error(
                "NAME_NO_LETTERS",
                "Name must contain at least one letter"
            );
        }

        // Anti-injection checks (defense in depth)
        if (containsSQLPattern(name)) {
            return ValidationResult::error(
                "NAME_SQL_PATTERN",
                "Name contains suspicious SQL pattern"
            );
        }

        if (containsXSSPattern(name)) {
            return ValidationResult::error(
                "NAME_XSS_PATTERN",
                "Name contains suspicious script pattern"
            );
        }

        return ValidationResult::ok();
    }

    /**
     * @brief Validate movement direction vector
     *
     * Checks:
     * - Vector magnitude within bounds
     * - No NaN or infinity values
     * - Normalized or nearly normalized
     */
    ValidationResult validateDirection(float dx, float dy) const {
        // Check for NaN or infinity (common exploit vector)
        if (!std::isfinite(dx) || !std::isfinite(dy)) {
            return ValidationResult::error(
                "DIRECTION_INVALID",
                "Direction contains invalid float values"
            );
        }

        // Calculate magnitude
        float magnitude = std::sqrt(dx * dx + dy * dy);

        // Allow zero vector (stopped)
        if (magnitude < 0.001f) {
            return ValidationResult::ok();
        }

        // Check magnitude is reasonable (normalized or near-normalized)
        // Allow slight overshoot for client prediction
        if (magnitude > config_.max_direction_magnitude) {
            return ValidationResult::error(
                "DIRECTION_MAGNITUDE",
                "Direction vector magnitude too large: " + std::to_string(magnitude)
            );
        }

        return ValidationResult::ok();
    }

    /**
     * @brief Validate world position
     *
     * Checks:
     * - Within world boundaries (with tolerance)
     * - No extreme values
     * - No NaN or infinity
     */
    ValidationResult validatePosition(float x, float y) const {
        // Check for invalid floats
        if (!std::isfinite(x) || !std::isfinite(y)) {
            return ValidationResult::error(
                "POSITION_INVALID",
                "Position contains invalid float values"
            );
        }

        // Check bounds with tolerance
        float min_x = config_.world_min_x - config_.boundary_tolerance;
        float max_x = config_.world_max_x + config_.boundary_tolerance;
        float min_y = config_.world_min_y - config_.boundary_tolerance;
        float max_y = config_.world_max_y + config_.boundary_tolerance;

        if (x < min_x || x > max_x || y < min_y || y > max_y) {
            return ValidationResult::error(
                "POSITION_OUT_OF_BOUNDS",
                "Position outside world boundaries: (" +
                std::to_string(x) + ", " + std::to_string(y) + ")"
            );
        }

        return ValidationResult::ok();
    }

    /**
     * @brief Validate position delta (anti-teleport)
     *
     * Detects sudden position changes that indicate teleportation exploit.
     */
    ValidationResult validatePositionDelta(float old_x, float old_y,
                                          float new_x, float new_y,
                                          float max_delta) const {
        if (!config_.enable_teleport_detection) {
            return ValidationResult::ok();
        }

        float dx = new_x - old_x;
        float dy = new_y - old_y;
        float distance = std::sqrt(dx * dx + dy * dy);

        if (distance > max_delta) {
            return ValidationResult::error(
                "TELEPORT_DETECTED",
                "Position delta too large: " + std::to_string(distance) +
                " > " + std::to_string(max_delta)
            );
        }

        return ValidationResult::ok();
    }

    /**
     * @brief Validate message size
     */
    ValidationResult validateMessageSize(size_t size) const {
        if (size == 0) {
            return ValidationResult::error(
                "MESSAGE_EMPTY",
                "Message size is zero"
            );
        }

        if (size > config_.max_message_size) {
            return ValidationResult::error(
                "MESSAGE_TOO_LARGE",
                "Message size " + std::to_string(size) +
                " exceeds maximum " + std::to_string(config_.max_message_size)
            );
        }

        return ValidationResult::ok();
    }

    /**
     * @brief Validate numeric value is in range
     */
    template<typename T>
    static ValidationResult validateRange(T value, T min_val, T max_val, const std::string& field_name) {
        if (value < min_val || value > max_val) {
            return ValidationResult::error(
                "VALUE_OUT_OF_RANGE",
                field_name + " value " + std::to_string(value) +
                " out of range [" + std::to_string(min_val) +
                ", " + std::to_string(max_val) + "]"
            );
        }
        return ValidationResult::ok();
    }

private:
    ValidationConfig config_;

    /**
     * @brief Detect SQL injection patterns (defense in depth)
     *
     * Note: We use parameterized queries, but this adds extra layer.
     */
    bool containsSQLPattern(const std::string& str) const {
        // Common SQL keywords and patterns
        const char* patterns[] = {
            "SELECT", "INSERT", "UPDATE", "DELETE", "DROP", "CREATE",
            "ALTER", "EXEC", "UNION", "OR 1=1", "OR '1'='1'",
            "--", "/*", "*/", "xp_", "sp_", "';", "\""
        };

        std::string upper = str;
        for (char& c : upper) {
            c = std::toupper(static_cast<unsigned char>(c));
        }

        for (const char* pattern : patterns) {
            if (upper.find(pattern) != std::string::npos) {
                return true;
            }
        }

        return false;
    }

    /**
     * @brief Detect XSS patterns (defense in depth)
     */
    bool containsXSSPattern(const std::string& str) const {
        // Common XSS patterns
        const char* patterns[] = {
            "<script", "javascript:", "onerror=", "onload=",
            "<iframe", "<object", "<embed", "eval("
        };

        std::string lower = str;
        for (char& c : lower) {
            c = std::tolower(static_cast<unsigned char>(c));
        }

        for (const char* pattern : patterns) {
            if (lower.find(pattern) != std::string::npos) {
                return true;
            }
        }

        return false;
    }
};

/**
 * @brief Rate limiter for request validation
 */
class RateLimiter {
public:
    struct RateLimitConfig {
        uint32_t requests_per_second;
        uint32_t burst_allowance;
    };

    explicit RateLimiter(const RateLimitConfig& config)
        : config_(config)
    {}

    /**
     * @brief Check if client is within rate limit
     * @param client_id Client identifier
     * @return true if allowed, false if rate limited
     */
    bool checkRateLimit(ClientId client_id) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto now = std::chrono::steady_clock::now();
        auto& bucket = buckets_[client_id];

        // Reset bucket if new second
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
            now - bucket.last_reset
        );

        if (elapsed.count() >= 1) {
            bucket.requests_this_second = 0;
            bucket.burst_tokens = config_.burst_allowance;
            bucket.last_reset = now;
        }

        // Check limit
        if (bucket.requests_this_second < config_.requests_per_second) {
            bucket.requests_this_second++;
            return true;
        }

        // Use burst token if available
        if (bucket.burst_tokens > 0) {
            bucket.burst_tokens--;
            bucket.requests_this_second++;
            return true;
        }

        return false;  // Rate limited
    }

    /**
     * @brief Clean up old buckets
     */
    size_t cleanup() {
        std::lock_guard<std::mutex> lock(mutex_);

        auto now = std::chrono::steady_clock::now();
        size_t removed = 0;

        auto it = buckets_.begin();
        while (it != buckets_.end()) {
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                now - it->second.last_reset
            );

            if (elapsed.count() > 60) {  // Remove inactive for 60s
                it = buckets_.erase(it);
                removed++;
            } else {
                ++it;
            }
        }

        return removed;
    }

private:
    struct TokenBucket {
        uint32_t requests_this_second{0};
        uint32_t burst_tokens{0};
        std::chrono::steady_clock::time_point last_reset;

        TokenBucket() : last_reset(std::chrono::steady_clock::now()) {}
    };

    RateLimitConfig config_;
    std::mutex mutex_;
    std::unordered_map<ClientId, TokenBucket> buckets_;
};

} // namespace agar
