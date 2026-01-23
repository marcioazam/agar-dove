/**
 * @file test_tls_integration.cpp
 * @brief Comprehensive TLS/SSL integration tests for Agar-lite server
 *
 * Test coverage:
 * - TLS configuration validation
 * - Certificate loading and verification
 * - TLS context initialization
 * - Cipher suite configuration
 * - Protocol version enforcement
 * - Certificate expiry detection
 * - Session management
 * - Security options
 * - Error handling
 * - Statistics tracking
 */

#include "agar_server/tls_config.hpp"
#include "agar_server/tls_context_manager.hpp"
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <thread>

using namespace agar;
using namespace std::chrono_literals;

// ============================================================================
// Test Helpers
// ============================================================================

/**
 * Creates a minimal test certificate file
 */
void createTestCertFile(const std::string& path) {
    std::ofstream file(path);
    file << "-----BEGIN CERTIFICATE-----\n";
    file << "MIICIjANBgkqhkiG9w0BAQEFAAOCAg8AMIICCgKCAgEA0test\n";
    file << "-----END CERTIFICATE-----\n";
    file.close();
}

/**
 * Creates a minimal test private key file
 */
void createTestKeyFile(const std::string& path) {
    std::ofstream file(path);
    file << "-----BEGIN PRIVATE KEY-----\n";
    file << "MIIEvgIBADANBgkqhkiG9w0BAQEFAASCBKgwggSkAgEAAotest\n";
    file << "-----END PRIVATE KEY-----\n";
    file.close();
}

/**
 * Cleans up test certificate files
 */
void cleanupTestFiles(const std::vector<std::string>& paths) {
    for (const auto& path : paths) {
        std::filesystem::remove(path);
    }
}

// ============================================================================
// TLS Configuration Tests
// ============================================================================

TEST_CASE("TLS Config - Default configuration creation", "[tls][config]") {
    auto config = TlsConfig::createDefault("cert.pem", "key.pem");

    SECTION("Default values are secure") {
        REQUIRE(config.min_version == TlsConfig::TlsVersion::TLS_1_2);
        REQUIRE(config.max_version == TlsConfig::TlsVersion::TLS_1_3);
        REQUIRE_FALSE(config.enable_compression);
        REQUIRE(config.enforce_hostname_verification);
    }

    SECTION("Cipher suites include strong algorithms") {
        REQUIRE_FALSE(config.cipher_suites.empty());
        REQUIRE(std::find(config.cipher_suites.begin(), config.cipher_suites.end(),
                         "TLS_AES_256_GCM_SHA384") != config.cipher_suites.end());
    }

    SECTION("Session management enabled") {
        REQUIRE(config.enable_session_cache);
        REQUIRE(config.session_cache_size == 1024);
        REQUIRE(config.session_timeout == std::chrono::seconds(300));
    }
}

TEST_CASE("TLS Config - Development configuration", "[tls][config][dev]") {
    auto config = TlsConfig::createDevelopment();

    SECTION("Uses dev certificate paths") {
        REQUIRE(config.certificate_file == "certs/dev-cert.pem");
        REQUIRE(config.private_key_file == "certs/dev-key.pem");
    }

    SECTION("Relaxed security for development") {
        REQUIRE_FALSE(config.require_client_cert);
        REQUIRE_FALSE(config.verify_peer);
        REQUIRE_FALSE(config.enforce_hostname_verification);
    }
}

TEST_CASE("TLS Config - Validation with missing files", "[tls][config][validation]") {
    TlsConfig config;
    config.certificate_file = "nonexistent_cert.pem";
    config.private_key_file = "nonexistent_key.pem";

    auto result = config.validate();

    SECTION("Validation fails") {
        REQUIRE_FALSE(result.is_valid);
    }

    SECTION("Reports missing certificate") {
        bool found = false;
        for (const auto& err : result.errors) {
            if (err.find("Certificate file does not exist") != std::string::npos) {
                found = true;
            }
        }
        REQUIRE(found);
    }

    SECTION("Reports missing private key") {
        bool found = false;
        for (const auto& err : result.errors) {
            if (err.find("Private key file does not exist") != std::string::npos) {
                found = true;
            }
        }
        REQUIRE(found);
    }
}

TEST_CASE("TLS Config - Validation with existing files", "[tls][config][validation]") {
    std::string cert_file = "test_cert.pem";
    std::string key_file = "test_key.pem";

    createTestCertFile(cert_file);
    createTestKeyFile(key_file);

    TlsConfig config;
    config.certificate_file = cert_file;
    config.private_key_file = key_file;
    config.cipher_suites = {"TLS_AES_256_GCM_SHA384"};

    auto result = config.validate();

    REQUIRE(result.is_valid);

    cleanupTestFiles({cert_file, key_file});
}

TEST_CASE("TLS Config - Weak cipher detection", "[tls][config][security]") {
    TlsConfig config;
    config.certificate_file = "cert.pem";
    config.private_key_file = "key.pem";
    config.cipher_suites = {
        "TLS_AES_256_GCM_SHA384",  // Strong
        "NULL-MD5",                 // Weak - should warn
        "EXPORT-RC4"                // Weak - should warn
    };

    createTestCertFile(config.certificate_file);
    createTestKeyFile(config.private_key_file);

    auto result = config.validate();

    SECTION("Validation succeeds but warns") {
        REQUIRE(result.is_valid);
        REQUIRE(result.warnings.size() >= 2);
    }

    SECTION("Warns about weak ciphers") {
        int weak_cipher_warnings = 0;
        for (const auto& warning : result.warnings) {
            if (warning.find("weak cipher") != std::string::npos) {
                weak_cipher_warnings++;
            }
        }
        REQUIRE(weak_cipher_warnings >= 2);
    }

    cleanupTestFiles({config.certificate_file, config.private_key_file});
}

TEST_CASE("TLS Config - Compression vulnerability warning", "[tls][config][security]") {
    TlsConfig config;
    config.certificate_file = "cert.pem";
    config.private_key_file = "key.pem";
    config.cipher_suites = {"TLS_AES_256_GCM_SHA384"};
    config.enable_compression = true;  // CRIME vulnerability

    createTestCertFile(config.certificate_file);
    createTestKeyFile(config.private_key_file);

    auto result = config.validate();

    SECTION("Validation warns about compression") {
        bool found = false;
        for (const auto& warning : result.warnings) {
            if (warning.find("compression") != std::string::npos &&
                warning.find("CRIME") != std::string::npos) {
                found = true;
            }
        }
        REQUIRE(found);
    }

    cleanupTestFiles({config.certificate_file, config.private_key_file});
}

TEST_CASE("TLS Config - Version range validation", "[tls][config][validation]") {
    TlsConfig config;
    config.certificate_file = "cert.pem";
    config.private_key_file = "key.pem";
    config.cipher_suites = {"TLS_AES_256_GCM_SHA384"};

    createTestCertFile(config.certificate_file);
    createTestKeyFile(config.private_key_file);

    SECTION("Valid version range") {
        config.min_version = TlsConfig::TlsVersion::TLS_1_2;
        config.max_version = TlsConfig::TlsVersion::TLS_1_3;

        auto result = config.validate();
        REQUIRE(result.is_valid);
    }

    SECTION("Invalid version range (min > max)") {
        config.min_version = TlsConfig::TlsVersion::TLS_1_3;
        config.max_version = TlsConfig::TlsVersion::TLS_1_2;

        auto result = config.validate();
        REQUIRE_FALSE(result.is_valid);

        bool found = false;
        for (const auto& err : result.errors) {
            if (err.find("Min TLS version is greater than max") != std::string::npos) {
                found = true;
            }
        }
        REQUIRE(found);
    }

    cleanupTestFiles({config.certificate_file, config.private_key_file});
}

TEST_CASE("TLS Config - Mutual TLS validation", "[tls][config][mtls]") {
    TlsConfig config;
    config.certificate_file = "cert.pem";
    config.private_key_file = "key.pem";
    config.cipher_suites = {"TLS_AES_256_GCM_SHA384"};

    createTestCertFile(config.certificate_file);
    createTestKeyFile(config.private_key_file);

    SECTION("mTLS requires peer verification") {
        config.require_client_cert = true;
        config.verify_peer = false;  // Invalid combination

        auto result = config.validate();
        REQUIRE_FALSE(result.is_valid);

        bool found = false;
        for (const auto& err : result.errors) {
            if (err.find("Client certificate required but peer verification is disabled") != std::string::npos) {
                found = true;
            }
        }
        REQUIRE(found);
    }

    SECTION("mTLS with peer verification is valid") {
        config.require_client_cert = true;
        config.verify_peer = true;

        auto result = config.validate();
        REQUIRE(result.is_valid);
    }

    cleanupTestFiles({config.certificate_file, config.private_key_file});
}

// ============================================================================
// TLS Error Code Tests
// ============================================================================

TEST_CASE("TLS Error Codes - String conversion", "[tls][errors]") {
    SECTION("Success") {
        REQUIRE(std::string(tlsErrorToString(TlsErrorCode::SUCCESS)) == "Success");
    }

    SECTION("Certificate errors") {
        REQUIRE(std::string(tlsErrorToString(TlsErrorCode::CERTIFICATE_EXPIRED)).find("expired") != std::string::npos);
        REQUIRE(std::string(tlsErrorToString(TlsErrorCode::CERTIFICATE_LOAD_FAILED)).find("load") != std::string::npos);
    }

    SECTION("Protocol errors") {
        REQUIRE(std::string(tlsErrorToString(TlsErrorCode::HANDSHAKE_FAILED)).find("handshake") != std::string::npos);
        REQUIRE(std::string(tlsErrorToString(TlsErrorCode::UNSUPPORTED_PROTOCOL)).find("Unsupported") != std::string::npos);
    }

    SECTION("Security errors") {
        REQUIRE(std::string(tlsErrorToString(TlsErrorCode::WEAK_CIPHER_DETECTED)).find("Weak cipher") != std::string::npos);
    }
}

// ============================================================================
// TLS Result Tests
// ============================================================================

TEST_CASE("TLS Result - Success result", "[tls][result]") {
    auto result = TlsResult<int>::Success(42);

    REQUIRE(result.success);
    REQUIRE(result.value == 42);
    REQUIRE(result.error_code == TlsErrorCode::SUCCESS);
    REQUIRE(result.error_message.empty());
}

TEST_CASE("TLS Result - Error result", "[tls][result]") {
    auto result = TlsResult<int>::Error(
        TlsErrorCode::CERTIFICATE_LOAD_FAILED,
        "Failed to load certificate"
    );

    REQUIRE_FALSE(result.success);
    REQUIRE(result.error_code == TlsErrorCode::CERTIFICATE_LOAD_FAILED);
    REQUIRE(result.error_message == "Failed to load certificate");
}

TEST_CASE("TLS Result - Void result success", "[tls][result]") {
    auto result = TlsResult<void>::Success();

    REQUIRE(result.success);
    REQUIRE(result.error_code == TlsErrorCode::SUCCESS);
}

TEST_CASE("TLS Result - Void result error", "[tls][result]") {
    auto result = TlsResult<void>::Error(
        TlsErrorCode::HANDSHAKE_FAILED,
        "TLS handshake failed"
    );

    REQUIRE_FALSE(result.success);
    REQUIRE(result.error_code == TlsErrorCode::HANDSHAKE_FAILED);
    REQUIRE(result.error_message == "TLS handshake failed");
}

// ============================================================================
// TLS Statistics Tests
// ============================================================================

TEST_CASE("TLS Stats - Handshake success rate calculation", "[tls][stats]") {
    TlsStats stats;

    SECTION("No handshakes") {
        REQUIRE(stats.getHandshakeSuccessRate() == 0.0);
    }

    SECTION("100% success rate") {
        stats.handshakes_started = 100;
        stats.handshakes_completed = 100;

        REQUIRE(stats.getHandshakeSuccessRate() == 1.0);
    }

    SECTION("50% success rate") {
        stats.handshakes_started = 100;
        stats.handshakes_completed = 50;

        REQUIRE(stats.getHandshakeSuccessRate() == 0.5);
    }

    SECTION("0% success rate") {
        stats.handshakes_started = 100;
        stats.handshakes_completed = 0;

        REQUIRE(stats.getHandshakeSuccessRate() == 0.0);
    }
}

TEST_CASE("TLS Stats - Certificate expiry detection", "[tls][stats]") {
    TlsStats stats;

    SECTION("Certificate not expiring soon") {
        stats.cert_days_remaining = std::chrono::hours(30 * 24);  // 30 days

        REQUIRE_FALSE(stats.isCertificateExpiringSoon(std::chrono::hours(7 * 24)));
    }

    SECTION("Certificate expiring soon") {
        stats.cert_days_remaining = std::chrono::hours(5 * 24);  // 5 days

        REQUIRE(stats.isCertificateExpiringSoon(std::chrono::hours(7 * 24)));
    }

    SECTION("Certificate expired") {
        stats.cert_days_remaining = std::chrono::hours(-1 * 24);  // -1 day

        REQUIRE(stats.isCertificateExpiringSoon(std::chrono::hours(7 * 24)));
    }
}

// ============================================================================
// Certificate Utilities Tests
// ============================================================================

TEST_CASE("Certificate Utils - Validate certificate file format", "[tls][cert][utils]") {
    SECTION("Valid PEM certificate") {
        std::string cert_file = "test_valid_cert.pem";
        createTestCertFile(cert_file);

        auto result = CertificateUtils::validateCertificateFile(cert_file);
        REQUIRE(result.success);

        cleanupTestFiles({cert_file});
    }

    SECTION("Missing certificate file") {
        auto result = CertificateUtils::validateCertificateFile("nonexistent.pem");
        REQUIRE_FALSE(result.success);
        REQUIRE(result.error_code == TlsErrorCode::MISSING_CERTIFICATE);
    }

    SECTION("Invalid certificate format") {
        std::string cert_file = "test_invalid_cert.pem";
        std::ofstream file(cert_file);
        file << "This is not a valid PEM certificate\n";
        file.close();

        auto result = CertificateUtils::validateCertificateFile(cert_file);
        REQUIRE_FALSE(result.success);

        cleanupTestFiles({cert_file});
    }
}

TEST_CASE("Certificate Utils - Validate private key file format", "[tls][cert][utils]") {
    SECTION("Valid PEM private key") {
        std::string key_file = "test_valid_key.pem";
        createTestKeyFile(key_file);

        auto result = CertificateUtils::validatePrivateKeyFile(key_file);
        REQUIRE(result.success);

        cleanupTestFiles({key_file});
    }

    SECTION("Missing private key file") {
        auto result = CertificateUtils::validatePrivateKeyFile("nonexistent.pem");
        REQUIRE_FALSE(result.success);
        REQUIRE(result.error_code == TlsErrorCode::MISSING_PRIVATE_KEY);
    }

    SECTION("Invalid private key format") {
        std::string key_file = "test_invalid_key.pem";
        std::ofstream file(key_file);
        file << "This is not a valid PEM private key\n";
        file.close();

        auto result = CertificateUtils::validatePrivateKeyFile(key_file);
        REQUIRE_FALSE(result.success);

        cleanupTestFiles({key_file});
    }
}

// ============================================================================
// TLS Context Manager Tests (Note: These would require real certificates)
// ============================================================================

TEST_CASE("TLS Context Manager - Construction", "[tls][context]") {
    auto config = TlsConfig::createDevelopment();
    TlsContextManager manager(config);

    SECTION("Manager not initialized by default") {
        REQUIRE_FALSE(manager.isInitialized());
    }

    SECTION("Configuration is stored") {
        REQUIRE(manager.getConfig().certificate_file == config.certificate_file);
    }
}

// Note: Full TLS context manager tests would require:
// - Real certificate and key files (or test fixtures)
// - Boost.Asio SSL dependencies linked
// - Integration test environment

// ============================================================================
// Edge Cases and Error Handling
// ============================================================================

TEST_CASE("TLS Config - Empty cipher suite list", "[tls][config][edge]") {
    TlsConfig config;
    config.certificate_file = "cert.pem";
    config.private_key_file = "key.pem";
    config.cipher_suites.clear();  // Empty

    createTestCertFile(config.certificate_file);
    createTestKeyFile(config.private_key_file);

    auto result = config.validate();
    REQUIRE_FALSE(result.is_valid);

    bool found = false;
    for (const auto& err : result.errors) {
        if (err.find("No cipher suites configured") != std::string::npos) {
            found = true;
        }
    }
    REQUIRE(found);

    cleanupTestFiles({config.certificate_file, config.private_key_file});
}

TEST_CASE("TLS Config - Very short session timeout", "[tls][config][edge]") {
    TlsConfig config;
    config.certificate_file = "cert.pem";
    config.private_key_file = "key.pem";
    config.cipher_suites = {"TLS_AES_256_GCM_SHA384"};
    config.session_timeout = std::chrono::seconds(30);  // Very short

    createTestCertFile(config.certificate_file);
    createTestKeyFile(config.private_key_file);

    auto result = config.validate();

    // Should warn about short timeout
    bool found = false;
    for (const auto& warning : result.warnings) {
        if (warning.find("Session timeout is very short") != std::string::npos) {
            found = true;
        }
    }
    REQUIRE(found);

    cleanupTestFiles({config.certificate_file, config.private_key_file});
}

// ============================================================================
// Summary
// ============================================================================

/*
 * Test Coverage Summary:
 *
 * TLS Configuration:
 * - Default and development configurations ✓
 * - File existence validation ✓
 * - Cipher suite validation ✓
 * - Version range validation ✓
 * - Mutual TLS configuration ✓
 * - Security option validation ✓
 * - Edge cases (empty ciphers, short timeouts) ✓
 *
 * Error Handling:
 * - Error code to string conversion ✓
 * - TlsResult success and error cases ✓
 * - Void result specialization ✓
 *
 * Statistics:
 * - Handshake success rate calculation ✓
 * - Certificate expiry detection ✓
 *
 * Certificate Utilities:
 * - Certificate file format validation ✓
 * - Private key file format validation ✓
 * - Missing file detection ✓
 *
 * Note: Full integration tests with real TLS handshakes
 * require certificate fixtures and Boost.Asio SSL setup.
 * These tests validate the configuration and utilities layer.
 */
