#ifndef AGAR_TLS_CONFIG_HPP
#define AGAR_TLS_CONFIG_HPP

#include <string>
#include <vector>
#include <chrono>
#include <optional>

namespace agar {

/**
 * TLS/SSL configuration for secure network communication
 * Supports TLS 1.2 and TLS 1.3 with configurable cipher suites
 */
struct TlsConfig {
    // Certificate and key file paths
    std::string certificate_file;           // Server certificate (PEM format)
    std::string private_key_file;          // Private key (PEM format)
    std::optional<std::string> ca_file;    // Certificate Authority file (optional)
    std::optional<std::string> dh_params_file; // Diffie-Hellman parameters (optional)

    // TLS version configuration
    enum class TlsVersion {
        TLS_1_2,  // TLS 1.2 (minimum supported)
        TLS_1_3   // TLS 1.3 (recommended)
    };
    TlsVersion min_version = TlsVersion::TLS_1_2;
    TlsVersion max_version = TlsVersion::TLS_1_3;

    // Cipher suite configuration
    // Default: Strong cipher suites only (AEAD, forward secrecy)
    std::vector<std::string> cipher_suites = {
        // TLS 1.3 cipher suites (AEAD only)
        "TLS_AES_256_GCM_SHA384",
        "TLS_CHACHA20_POLY1305_SHA256",
        "TLS_AES_128_GCM_SHA256",

        // TLS 1.2 cipher suites (forward secrecy, AEAD)
        "ECDHE-RSA-AES256-GCM-SHA384",
        "ECDHE-RSA-AES128-GCM-SHA256",
        "ECDHE-RSA-CHACHA20-POLY1305"
    };

    // Security settings
    bool require_client_cert = false;      // Mutual TLS (mTLS)
    bool verify_peer = false;              // Verify client certificates
    int verify_depth = 5;                  // Certificate chain verification depth

    // Session management
    std::chrono::seconds session_timeout{300};  // 5 minutes
    bool enable_session_cache = true;
    size_t session_cache_size = 1024;

    // Performance settings
    bool enable_compression = false;       // CRIME vulnerability - keep disabled
    size_t ssl_buffer_size = 16384;       // 16KB default

    // Certificate validation
    std::chrono::hours cert_expiry_warning{168}; // Warn 7 days before expiry
    bool enforce_hostname_verification = true;

    /**
     * Validates TLS configuration for common issues
     * @return Validation result with error messages
     */
    struct ValidationResult {
        bool is_valid;
        std::vector<std::string> errors;
        std::vector<std::string> warnings;
    };

    ValidationResult validate() const;

    /**
     * Creates a secure default configuration
     * Requires certificate and key file paths
     */
    static TlsConfig createDefault(
        const std::string& cert_file,
        const std::string& key_file
    );

    /**
     * Creates a development configuration with self-signed certificates
     * WARNING: Not for production use
     */
    static TlsConfig createDevelopment();
};

/**
 * TLS statistics for monitoring and debugging
 */
struct TlsStats {
    // Handshake statistics
    uint64_t handshakes_started = 0;
    uint64_t handshakes_completed = 0;
    uint64_t handshakes_failed = 0;

    // Connection statistics
    uint64_t tls_1_2_connections = 0;
    uint64_t tls_1_3_connections = 0;
    uint64_t active_sessions = 0;

    // Error statistics
    uint64_t certificate_errors = 0;
    uint64_t protocol_errors = 0;
    uint64_t timeout_errors = 0;

    // Performance metrics
    std::chrono::milliseconds avg_handshake_time{0};
    std::chrono::milliseconds max_handshake_time{0};

    // Certificate information
    std::chrono::system_clock::time_point cert_expiry;
    std::chrono::hours cert_days_remaining{0};

    /**
     * Checks if certificate is expiring soon
     */
    bool isCertificateExpiringSoon(std::chrono::hours warning_period) const {
        return cert_days_remaining <= warning_period;
    }

    /**
     * Calculates handshake success rate
     */
    double getHandshakeSuccessRate() const {
        if (handshakes_started == 0) return 0.0;
        return static_cast<double>(handshakes_completed) / handshakes_started;
    }
};

/**
 * TLS error codes for detailed error reporting
 */
enum class TlsErrorCode {
    SUCCESS = 0,

    // Configuration errors
    INVALID_CONFIG,
    MISSING_CERTIFICATE,
    MISSING_PRIVATE_KEY,
    CERTIFICATE_LOAD_FAILED,
    PRIVATE_KEY_LOAD_FAILED,
    CERTIFICATE_KEY_MISMATCH,

    // Certificate validation errors
    CERTIFICATE_EXPIRED,
    CERTIFICATE_NOT_YET_VALID,
    CERTIFICATE_REVOKED,
    CERTIFICATE_CHAIN_INVALID,
    HOSTNAME_MISMATCH,

    // Protocol errors
    UNSUPPORTED_PROTOCOL,
    HANDSHAKE_FAILED,
    PROTOCOL_VERSION_MISMATCH,
    CIPHER_SUITE_MISMATCH,

    // Runtime errors
    SSL_CONTEXT_INIT_FAILED,
    SESSION_CACHE_FULL,
    TIMEOUT,
    PEER_DISCONNECTED,

    // Security errors
    WEAK_CIPHER_DETECTED,
    COMPRESSION_DISABLED,  // Not an error, informational
    PEER_VERIFICATION_FAILED
};

/**
 * Converts TLS error code to human-readable string
 */
const char* tlsErrorToString(TlsErrorCode error);

/**
 * Result type for TLS operations
 */
template<typename T>
struct TlsResult {
    bool success;
    T value;
    TlsErrorCode error_code;
    std::string error_message;

    static TlsResult<T> Success(T val) {
        return {true, std::move(val), TlsErrorCode::SUCCESS, ""};
    }

    static TlsResult<T> Error(TlsErrorCode code, std::string msg) {
        return {false, T{}, code, std::move(msg)};
    }
};

// Specialization for void operations
template<>
struct TlsResult<void> {
    bool success;
    TlsErrorCode error_code;
    std::string error_message;

    static TlsResult<void> Success() {
        return {true, TlsErrorCode::SUCCESS, ""};
    }

    static TlsResult<void> Error(TlsErrorCode code, std::string msg) {
        return {false, code, std::move(msg)};
    }
};

} // namespace agar

#endif // AGAR_TLS_CONFIG_HPP
