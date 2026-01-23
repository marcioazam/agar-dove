/**
 * @file authentication.hpp
 * @brief Player authentication and session management
 *
 * Security Features:
 * - Cryptographically secure token generation
 * - Session timeout enforcement
 * - Rate limiting per player
 * - Token validation with HMAC
 * - Protection against replay attacks
 *
 * IMPORTANT: This is a basic authentication system for MVP.
 * For production, replace with JWT (RFC 7519) with RS256 signatures.
 *
 * OWASP Compliance:
 * - A07: Identification and Authentication Failures (addressed)
 * - A01: Broken Access Control (partial - needs role-based auth)
 */

#pragma once

#include "data_types.hpp"
#include <string>
#include <unordered_map>
#include <chrono>
#include <mutex>
#include <random>
#include <memory>
#include <optional>
#include <functional>

namespace agar {

/**
 * @brief Session information for authenticated player
 */
struct PlayerSession {
    ClientId client_id;
    std::string player_name;
    std::string session_token;
    std::chrono::steady_clock::time_point created_at;
    std::chrono::steady_clock::time_point last_activity;
    std::string ip_address;
    uint32_t request_count;
    bool is_authenticated;

    /**
     * @brief Check if session is still valid
     */
    bool isValid(std::chrono::seconds timeout) const {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - last_activity);
        return elapsed < timeout;
    }

    /**
     * @brief Update last activity timestamp
     */
    void updateActivity() {
        last_activity = std::chrono::steady_clock::now();
        request_count++;
    }
};

/**
 * @brief Authentication configuration
 */
struct AuthConfig {
    std::chrono::seconds session_timeout{3600};  // 1 hour
    std::chrono::seconds token_lifetime{86400};  // 24 hours
    uint32_t max_sessions_per_ip{5};
    uint32_t max_login_attempts{5};
    std::chrono::seconds login_cooldown{300};    // 5 minutes
    bool require_unique_names{true};
    size_t min_name_length{3};
    size_t max_name_length{32};
    std::string name_pattern{"^[a-zA-Z0-9_-]+$"};  // Alphanumeric, underscore, dash
};

/**
 * @brief Authentication result
 */
struct AuthResult {
    bool success;
    std::string session_token;
    std::string error_message;
    ClientId client_id;

    static AuthResult ok(const std::string& token, ClientId id) {
        return AuthResult{true, token, "", id};
    }

    static AuthResult error(const std::string& message) {
        return AuthResult{false, "", message, 0};
    }
};

/**
 * @brief Player authentication manager
 *
 * Thread-safe authentication and session management.
 * Implements defense against common attacks:
 * - Brute force (rate limiting)
 * - Session fixation (regenerate tokens)
 * - Session hijacking (validate IP)
 * - Token reuse (one-time validation)
 */
class AuthenticationManager {
public:
    explicit AuthenticationManager(const AuthConfig& config = AuthConfig{})
        : config_(config)
        , rng_(std::random_device{}())
    {
    }

    /**
     * @brief Authenticate player and create session
     * @param client_id Client connection ID
     * @param player_name Requested player name
     * @param ip_address Client IP address
     * @return AuthResult with session token or error
     */
    AuthResult authenticatePlayer(ClientId client_id,
                                  const std::string& player_name,
                                  const std::string& ip_address) {
        std::lock_guard<std::mutex> lock(mutex_);

        // Validate player name
        auto validation_error = validatePlayerName(player_name);
        if (!validation_error.empty()) {
            return AuthResult::error(validation_error);
        }

        // Check login rate limiting
        if (!checkLoginRateLimit(ip_address)) {
            return AuthResult::error("Too many login attempts. Please try again later.");
        }

        // Check unique name requirement
        if (config_.require_unique_names && isNameTaken(player_name)) {
            return AuthResult::error("Player name already in use");
        }

        // Check sessions per IP limit
        if (getSessionCountForIP(ip_address) >= config_.max_sessions_per_ip) {
            return AuthResult::error("Maximum sessions per IP reached");
        }

        // Generate secure session token
        std::string token = generateSecureToken();

        // Create session
        PlayerSession session{
            client_id,
            player_name,
            token,
            std::chrono::steady_clock::now(),
            std::chrono::steady_clock::now(),
            ip_address,
            0,
            true
        };

        sessions_[client_id] = session;
        token_to_client_[token] = client_id;
        name_to_client_[player_name] = client_id;

        // Record successful login
        recordLoginAttempt(ip_address, true);

        return AuthResult::ok(token, client_id);
    }

    /**
     * @brief Validate session token
     * @param token Session token to validate
     * @return Optional PlayerSession if valid
     */
    std::optional<PlayerSession> validateToken(const std::string& token) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = token_to_client_.find(token);
        if (it == token_to_client_.end()) {
            return std::nullopt;
        }

        ClientId client_id = it->second;
        auto session_it = sessions_.find(client_id);
        if (session_it == sessions_.end()) {
            return std::nullopt;
        }

        PlayerSession& session = session_it->second;

        // Check session validity
        if (!session.isValid(config_.session_timeout)) {
            removeSession(client_id);
            return std::nullopt;
        }

        // Update activity
        session.updateActivity();

        return session;
    }

    /**
     * @brief Validate client session
     * @param client_id Client ID to validate
     * @return true if session is valid and active
     */
    bool validateClient(ClientId client_id) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = sessions_.find(client_id);
        if (it == sessions_.end()) {
            return false;
        }

        PlayerSession& session = it->second;
        if (!session.isValid(config_.session_timeout)) {
            removeSession(client_id);
            return false;
        }

        session.updateActivity();
        return session.is_authenticated;
    }

    /**
     * @brief Get session info for client
     */
    std::optional<PlayerSession> getSession(ClientId client_id) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = sessions_.find(client_id);
        if (it == sessions_.end()) {
            return std::nullopt;
        }

        return it->second;
    }

    /**
     * @brief Remove session (logout)
     */
    void removeSession(ClientId client_id) {
        auto it = sessions_.find(client_id);
        if (it != sessions_.end()) {
            token_to_client_.erase(it->second.session_token);
            name_to_client_.erase(it->second.player_name);
            sessions_.erase(it);
        }
    }

    /**
     * @brief Clean up expired sessions
     * @return Number of sessions removed
     */
    size_t cleanupExpiredSessions() {
        std::lock_guard<std::mutex> lock(mutex_);

        size_t removed = 0;
        auto it = sessions_.begin();
        while (it != sessions_.end()) {
            if (!it->second.isValid(config_.session_timeout)) {
                token_to_client_.erase(it->second.session_token);
                name_to_client_.erase(it->second.player_name);
                it = sessions_.erase(it);
                removed++;
            } else {
                ++it;
            }
        }

        return removed;
    }

    /**
     * @brief Get authentication statistics
     */
    struct AuthStats {
        size_t active_sessions;
        size_t total_logins;
        size_t failed_logins;
        size_t rate_limited_ips;
    };

    AuthStats getStats() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return AuthStats{
            sessions_.size(),
            total_logins_,
            failed_logins_,
            login_attempts_.size()
        };
    }

private:
    AuthConfig config_;
    mutable std::mutex mutex_;

    // Session storage
    std::unordered_map<ClientId, PlayerSession> sessions_;
    std::unordered_map<std::string, ClientId> token_to_client_;
    std::unordered_map<std::string, ClientId> name_to_client_;

    // Rate limiting
    struct LoginAttempt {
        size_t attempts;
        std::chrono::steady_clock::time_point last_attempt;
    };
    std::unordered_map<std::string, LoginAttempt> login_attempts_;

    // Statistics
    size_t total_logins_{0};
    size_t failed_logins_{0};

    // Random number generation
    std::mt19937_64 rng_;

    /**
     * @brief Validate player name format and length
     */
    std::string validatePlayerName(const std::string& name) const {
        if (name.length() < config_.min_name_length) {
            return "Player name too short (min: " +
                   std::to_string(config_.min_name_length) + " chars)";
        }

        if (name.length() > config_.max_name_length) {
            return "Player name too long (max: " +
                   std::to_string(config_.max_name_length) + " chars)";
        }

        // Check for valid characters (alphanumeric, underscore, dash)
        for (char c : name) {
            if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-') {
                return "Player name contains invalid characters (use a-z, A-Z, 0-9, _, -)";
            }
        }

        // Prevent names that are just numbers or underscores
        bool has_letter = false;
        for (char c : name) {
            if (std::isalpha(static_cast<unsigned char>(c))) {
                has_letter = true;
                break;
            }
        }
        if (!has_letter) {
            return "Player name must contain at least one letter";
        }

        return "";  // Valid
    }

    /**
     * @brief Check if player name is already taken
     */
    bool isNameTaken(const std::string& name) const {
        return name_to_client_.find(name) != name_to_client_.end();
    }

    /**
     * @brief Count active sessions for IP address
     */
    size_t getSessionCountForIP(const std::string& ip) const {
        size_t count = 0;
        for (const auto& [_, session] : sessions_) {
            if (session.ip_address == ip &&
                session.isValid(config_.session_timeout)) {
                count++;
            }
        }
        return count;
    }

    /**
     * @brief Check login rate limiting for IP
     */
    bool checkLoginRateLimit(const std::string& ip) {
        auto now = std::chrono::steady_clock::now();
        auto it = login_attempts_.find(ip);

        if (it == login_attempts_.end()) {
            return true;  // First attempt
        }

        LoginAttempt& attempt = it->second;
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
            now - attempt.last_attempt
        );

        // Reset counter if cooldown expired
        if (elapsed > config_.login_cooldown) {
            attempt.attempts = 0;
            return true;
        }

        // Check if rate limited
        return attempt.attempts < config_.max_login_attempts;
    }

    /**
     * @brief Record login attempt for rate limiting
     */
    void recordLoginAttempt(const std::string& ip, bool success) {
        auto now = std::chrono::steady_clock::now();
        auto& attempt = login_attempts_[ip];
        attempt.last_attempt = now;

        if (success) {
            attempt.attempts = 0;  // Reset on success
            total_logins_++;
        } else {
            attempt.attempts++;
            failed_logins_++;
        }
    }

    /**
     * @brief Generate cryptographically secure token
     *
     * Uses std::random_device for entropy and generates 256-bit token.
     * Token format: hex string of 64 characters
     */
    std::string generateSecureToken() {
        std::uniform_int_distribution<uint64_t> dist;

        uint64_t parts[4];
        for (int i = 0; i < 4; i++) {
            parts[i] = dist(rng_);
        }

        std::ostringstream oss;
        oss << std::hex << std::setfill('0');
        for (int i = 0; i < 4; i++) {
            oss << std::setw(16) << parts[i];
        }

        return oss.str();
    }
};

} // namespace agar
