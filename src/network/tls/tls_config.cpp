#include "agar_server/tls_config.hpp"
#include <filesystem>
#include <fstream>

namespace agar {

TlsConfig::ValidationResult TlsConfig::validate() const {
    ValidationResult result;
    result.is_valid = true;

    // Check certificate file exists
    if (certificate_file.empty()) {
        result.errors.push_back("Certificate file path is empty");
        result.is_valid = false;
    } else if (!std::filesystem::exists(certificate_file)) {
        result.errors.push_back("Certificate file does not exist: " + certificate_file);
        result.is_valid = false;
    } else {
        // Check file is readable
        std::ifstream cert_test(certificate_file);
        if (!cert_test.is_open()) {
            result.errors.push_back("Certificate file is not readable: " + certificate_file);
            result.is_valid = false;
        }
    }

    // Check private key file exists
    if (private_key_file.empty()) {
        result.errors.push_back("Private key file path is empty");
        result.is_valid = false;
    } else if (!std::filesystem::exists(private_key_file)) {
        result.errors.push_back("Private key file does not exist: " + private_key_file);
        result.is_valid = false;
    } else {
        // Check file is readable
        std::ifstream key_test(private_key_file);
        if (!key_test.is_open()) {
            result.errors.push_back("Private key file is not readable: " + private_key_file);
            result.is_valid = false;
        }

        // Check file permissions (should be restricted on Unix systems)
        #ifndef _WIN32
        auto perms = std::filesystem::status(private_key_file).permissions();
        auto owner_read = (perms & std::filesystem::perms::owner_read) != std::filesystem::perms::none;
        auto others_read = (perms & std::filesystem::perms::others_read) != std::filesystem::perms::none;

        if (others_read) {
            result.warnings.push_back("Private key file has overly permissive permissions (readable by others)");
        }
        #endif
    }

    // Check CA file if specified
    if (ca_file.has_value() && !ca_file->empty()) {
        if (!std::filesystem::exists(*ca_file)) {
            result.errors.push_back("CA file does not exist: " + *ca_file);
            result.is_valid = false;
        }
    }

    // Check DH params file if specified
    if (dh_params_file.has_value() && !dh_params_file->empty()) {
        if (!std::filesystem::exists(*dh_params_file)) {
            result.warnings.push_back("DH params file does not exist: " + *dh_params_file);
        }
    }

    // Validate cipher suites
    if (cipher_suites.empty()) {
        result.errors.push_back("No cipher suites configured");
        result.is_valid = false;
    }

    // Check for weak ciphers (common patterns to avoid)
    std::vector<std::string> weak_patterns = {
        "NULL", "EXPORT", "DES", "RC4", "MD5", "anon", "aDSS"
    };

    for (const auto& cipher : cipher_suites) {
        for (const auto& weak : weak_patterns) {
            if (cipher.find(weak) != std::string::npos) {
                result.warnings.push_back("Potentially weak cipher suite: " + cipher);
            }
        }
    }

    // Validate version range
    if (static_cast<int>(min_version) > static_cast<int>(max_version)) {
        result.errors.push_back("Min TLS version is greater than max version");
        result.is_valid = false;
    }

    // Warn about compression
    if (enable_compression) {
        result.warnings.push_back("TLS compression is enabled - vulnerable to CRIME attack");
    }

    // Validate session settings
    if (enable_session_cache && session_cache_size == 0) {
        result.warnings.push_back("Session cache enabled but size is zero");
    }

    if (session_timeout.count() < 60) {
        result.warnings.push_back("Session timeout is very short (< 60 seconds)");
    }

    // Validate mutual TLS settings
    if (require_client_cert && !verify_peer) {
        result.errors.push_back("Client certificate required but peer verification is disabled");
        result.is_valid = false;
    }

    if (verify_peer && !ca_file.has_value()) {
        result.warnings.push_back("Peer verification enabled but no CA file specified");
    }

    return result;
}

TlsConfig TlsConfig::createDefault(
    const std::string& cert_file,
    const std::string& key_file
) {
    TlsConfig config;

    config.certificate_file = cert_file;
    config.private_key_file = key_file;

    // Secure defaults
    config.min_version = TlsVersion::TLS_1_2;
    config.max_version = TlsVersion::TLS_1_3;

    // Strong cipher suites only (AEAD, forward secrecy)
    config.cipher_suites = {
        // TLS 1.3
        "TLS_AES_256_GCM_SHA384",
        "TLS_CHACHA20_POLY1305_SHA256",
        "TLS_AES_128_GCM_SHA256",

        // TLS 1.2
        "ECDHE-RSA-AES256-GCM-SHA384",
        "ECDHE-RSA-AES128-GCM-SHA256",
        "ECDHE-RSA-CHACHA20-POLY1305"
    };

    // Security settings
    config.require_client_cert = false;
    config.verify_peer = false;
    config.enable_compression = false;  // CRIME vulnerability
    config.enforce_hostname_verification = true;

    // Session settings
    config.session_timeout = std::chrono::seconds(300);  // 5 minutes
    config.enable_session_cache = true;
    config.session_cache_size = 1024;

    // Performance
    config.ssl_buffer_size = 16384;  // 16KB

    // Certificate warnings
    config.cert_expiry_warning = std::chrono::hours(168);  // 7 days

    return config;
}

TlsConfig TlsConfig::createDevelopment() {
    TlsConfig config;

    // Development uses self-signed certificates
    config.certificate_file = "certs/dev-cert.pem";
    config.private_key_file = "certs/dev-key.pem";

    // Relaxed security for development
    config.min_version = TlsVersion::TLS_1_2;
    config.max_version = TlsVersion::TLS_1_3;
    config.require_client_cert = false;
    config.verify_peer = false;
    config.enforce_hostname_verification = false;  // Allow self-signed

    // Basic cipher suites
    config.cipher_suites = {
        "TLS_AES_256_GCM_SHA384",
        "TLS_AES_128_GCM_SHA256",
        "ECDHE-RSA-AES256-GCM-SHA384",
        "ECDHE-RSA-AES128-GCM-SHA256"
    };

    config.enable_compression = false;
    config.session_timeout = std::chrono::seconds(600);  // 10 minutes
    config.enable_session_cache = true;
    config.session_cache_size = 256;

    return config;
}

const char* tlsErrorToString(TlsErrorCode error) {
    switch (error) {
        case TlsErrorCode::SUCCESS:
            return "Success";

        // Configuration errors
        case TlsErrorCode::INVALID_CONFIG:
            return "Invalid TLS configuration";
        case TlsErrorCode::MISSING_CERTIFICATE:
            return "Certificate file is missing";
        case TlsErrorCode::MISSING_PRIVATE_KEY:
            return "Private key file is missing";
        case TlsErrorCode::CERTIFICATE_LOAD_FAILED:
            return "Failed to load certificate";
        case TlsErrorCode::PRIVATE_KEY_LOAD_FAILED:
            return "Failed to load private key";
        case TlsErrorCode::CERTIFICATE_KEY_MISMATCH:
            return "Certificate and private key do not match";

        // Certificate validation errors
        case TlsErrorCode::CERTIFICATE_EXPIRED:
            return "Certificate has expired";
        case TlsErrorCode::CERTIFICATE_NOT_YET_VALID:
            return "Certificate is not yet valid";
        case TlsErrorCode::CERTIFICATE_REVOKED:
            return "Certificate has been revoked";
        case TlsErrorCode::CERTIFICATE_CHAIN_INVALID:
            return "Certificate chain validation failed";
        case TlsErrorCode::HOSTNAME_MISMATCH:
            return "Certificate hostname does not match";

        // Protocol errors
        case TlsErrorCode::UNSUPPORTED_PROTOCOL:
            return "Unsupported TLS protocol version";
        case TlsErrorCode::HANDSHAKE_FAILED:
            return "TLS handshake failed";
        case TlsErrorCode::PROTOCOL_VERSION_MISMATCH:
            return "TLS protocol version mismatch";
        case TlsErrorCode::CIPHER_SUITE_MISMATCH:
            return "No common cipher suite found";

        // Runtime errors
        case TlsErrorCode::SSL_CONTEXT_INIT_FAILED:
            return "Failed to initialize SSL context";
        case TlsErrorCode::SESSION_CACHE_FULL:
            return "TLS session cache is full";
        case TlsErrorCode::TIMEOUT:
            return "TLS operation timed out";
        case TlsErrorCode::PEER_DISCONNECTED:
            return "Peer disconnected during TLS handshake";

        // Security errors
        case TlsErrorCode::WEAK_CIPHER_DETECTED:
            return "Weak cipher suite detected";
        case TlsErrorCode::COMPRESSION_DISABLED:
            return "TLS compression is disabled (CRIME protection)";
        case TlsErrorCode::PEER_VERIFICATION_FAILED:
            return "Peer certificate verification failed";

        default:
            return "Unknown TLS error";
    }
}

} // namespace agar
