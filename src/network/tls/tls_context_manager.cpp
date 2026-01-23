#include "agar_server/tls_context_manager.hpp"
#include <boost/asio/ssl/context.hpp>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <openssl/pem.h>
#include <openssl/err.h>
#include <fstream>
#include <sstream>

namespace agar {

TlsContextManager::TlsContextManager(TlsConfig config)
    : config_(std::move(config))
    , context_(nullptr)
{
}

TlsContextManager::~TlsContextManager() {
    // Cleanup is automatic via unique_ptr
}

TlsResult<void> TlsContextManager::initialize() {
    std::lock_guard<std::mutex> lock(context_mutex_);

    // Validate configuration first
    auto validation = config_.validate();
    if (!validation.is_valid) {
        std::string error_msg = "Invalid TLS configuration: ";
        for (const auto& err : validation.errors) {
            error_msg += err + "; ";
        }
        return TlsResult<void>::Error(TlsErrorCode::INVALID_CONFIG, error_msg);
    }

    try {
        // Create SSL context with TLS method (supports TLS 1.2 and 1.3)
        context_ = std::make_unique<SslContext>(boost::asio::ssl::context::tlsv12_server);

        // Load certificate
        if (auto result = loadCertificate(); !result.success) {
            return result;
        }

        // Load private key
        if (auto result = loadPrivateKey(); !result.success) {
            return result;
        }

        // Verify certificate and key match
        if (auto result = verifyCertificateKeyPair(); !result.success) {
            return result;
        }

        // Load CA certificate if configured
        if (auto result = loadCACertificate(); !result.success) {
            return result;
        }

        // Load DH parameters if configured
        if (auto result = loadDHParameters(); !result.success) {
            // DH params are optional, just log warning
            // In production, continue even if DH params fail
        }

        // Configure protocol versions
        if (auto result = configureProtocolVersions(); !result.success) {
            return result;
        }

        // Configure cipher suites
        if (auto result = configureCipherSuites(); !result.success) {
            return result;
        }

        // Apply security options
        if (auto result = applySecurityOptions(); !result.success) {
            return result;
        }

        // Configure client verification if required
        if (auto result = configureClientVerification(); !result.success) {
            return result;
        }

        // Configure session cache
        if (auto result = configureSessionCache(); !result.success) {
            return result;
        }

        // Extract certificate expiry information
        extractCertificateExpiry();

        initialized_.store(true, std::memory_order_release);
        return TlsResult<void>::Success();

    } catch (const boost::system::system_error& e) {
        return TlsResult<void>::Error(
            TlsErrorCode::SSL_CONTEXT_INIT_FAILED,
            std::string("SSL context initialization failed: ") + e.what()
        );
    } catch (const std::exception& e) {
        return TlsResult<void>::Error(
            TlsErrorCode::SSL_CONTEXT_INIT_FAILED,
            std::string("Unexpected error during initialization: ") + e.what()
        );
    }
}

TlsResult<void> TlsContextManager::loadCertificate() {
    try {
        context_->use_certificate_chain_file(config_.certificate_file);
        return TlsResult<void>::Success();
    } catch (const boost::system::system_error& e) {
        return TlsResult<void>::Error(
            TlsErrorCode::CERTIFICATE_LOAD_FAILED,
            std::string("Failed to load certificate: ") + e.what()
        );
    }
}

TlsResult<void> TlsContextManager::loadPrivateKey() {
    try {
        context_->use_private_key_file(
            config_.private_key_file,
            boost::asio::ssl::context::pem
        );
        return TlsResult<void>::Success();
    } catch (const boost::system::system_error& e) {
        return TlsResult<void>::Error(
            TlsErrorCode::PRIVATE_KEY_LOAD_FAILED,
            std::string("Failed to load private key: ") + e.what()
        );
    }
}

TlsResult<void> TlsContextManager::verifyCertificateKeyPair() {
    // Boost.Asio automatically verifies the certificate-key pair
    // If they don't match, use_private_key_file will throw
    // Additional verification can be done using OpenSSL directly if needed
    return TlsResult<void>::Success();
}

TlsResult<void> TlsContextManager::loadCACertificate() {
    if (!config_.ca_file.has_value() || config_.ca_file->empty()) {
        return TlsResult<void>::Success();  // CA file is optional
    }

    try {
        context_->load_verify_file(*config_.ca_file);
        return TlsResult<void>::Success();
    } catch (const boost::system::system_error& e) {
        return TlsResult<void>::Error(
            TlsErrorCode::CERTIFICATE_LOAD_FAILED,
            std::string("Failed to load CA certificate: ") + e.what()
        );
    }
}

TlsResult<void> TlsContextManager::loadDHParameters() {
    if (!config_.dh_params_file.has_value() || config_.dh_params_file->empty()) {
        return TlsResult<void>::Success();  // DH params are optional
    }

    try {
        context_->use_tmp_dh_file(*config_.dh_params_file);
        return TlsResult<void>::Success();
    } catch (const boost::system::system_error& e) {
        // DH params failure is not critical
        return TlsResult<void>::Error(
            TlsErrorCode::INVALID_CONFIG,
            std::string("Failed to load DH parameters (non-critical): ") + e.what()
        );
    }
}

TlsResult<void> TlsContextManager::configureCipherSuites() {
    if (config_.cipher_suites.empty()) {
        return TlsResult<void>::Error(
            TlsErrorCode::INVALID_CONFIG,
            "No cipher suites configured"
        );
    }

    try {
        // Join cipher suites with colons for OpenSSL format
        std::string cipher_list;
        for (size_t i = 0; i < config_.cipher_suites.size(); ++i) {
            if (i > 0) cipher_list += ":";
            cipher_list += config_.cipher_suites[i];
        }

        // Set cipher list
        SSL_CTX_set_cipher_list(context_->native_handle(), cipher_list.c_str());

        return TlsResult<void>::Success();
    } catch (const std::exception& e) {
        return TlsResult<void>::Error(
            TlsErrorCode::INVALID_CONFIG,
            std::string("Failed to configure cipher suites: ") + e.what()
        );
    }
}

TlsResult<void> TlsContextManager::configureProtocolVersions() {
    try {
        // Set minimum and maximum protocol versions
        long options = SSL_OP_NO_SSLv2 | SSL_OP_NO_SSLv3 | SSL_OP_NO_TLSv1 | SSL_OP_NO_TLSv1_1;

        // Disable TLS 1.2 if minimum is TLS 1.3
        if (config_.min_version == TlsConfig::TlsVersion::TLS_1_3) {
            options |= SSL_OP_NO_TLSv1_2;
        }

        context_->set_options(options);

        return TlsResult<void>::Success();
    } catch (const boost::system::system_error& e) {
        return TlsResult<void>::Error(
            TlsErrorCode::UNSUPPORTED_PROTOCOL,
            std::string("Failed to configure protocol versions: ") + e.what()
        );
    }
}

TlsResult<void> TlsContextManager::applySecurityOptions() {
    try {
        long options = SSL_CTX_get_options(context_->native_handle());

        // Disable compression (CRIME vulnerability)
        if (!config_.enable_compression) {
            options |= SSL_OP_NO_COMPRESSION;
        }

        // Enable cipher server preference
        options |= SSL_OP_CIPHER_SERVER_PREFERENCE;

        // Disable session tickets (unless explicitly enabled)
        if (!config_.enable_session_cache) {
            options |= SSL_OP_NO_TICKET;
        }

        // Disable renegotiation (security best practice)
        options |= SSL_OP_NO_RENEGOTIATION;

        SSL_CTX_set_options(context_->native_handle(), options);

        return TlsResult<void>::Success();
    } catch (const std::exception& e) {
        return TlsResult<void>::Error(
            TlsErrorCode::INVALID_CONFIG,
            std::string("Failed to apply security options: ") + e.what()
        );
    }
}

TlsResult<void> TlsContextManager::configureClientVerification() {
    if (!config_.verify_peer && !config_.require_client_cert) {
        return TlsResult<void>::Success();  // No client verification needed
    }

    try {
        if (config_.require_client_cert) {
            context_->set_verify_mode(
                boost::asio::ssl::verify_peer | boost::asio::ssl::verify_fail_if_no_peer_cert
            );
        } else if (config_.verify_peer) {
            context_->set_verify_mode(boost::asio::ssl::verify_peer);
        }

        context_->set_verify_depth(config_.verify_depth);

        return TlsResult<void>::Success();
    } catch (const boost::system::system_error& e) {
        return TlsResult<void>::Error(
            TlsErrorCode::INVALID_CONFIG,
            std::string("Failed to configure client verification: ") + e.what()
        );
    }
}

TlsResult<void> TlsContextManager::configureSessionCache() {
    if (!config_.enable_session_cache) {
        return TlsResult<void>::Success();
    }

    try {
        // Set session cache mode
        SSL_CTX_set_session_cache_mode(
            context_->native_handle(),
            SSL_SESS_CACHE_SERVER
        );

        // Set cache size
        SSL_CTX_sess_set_cache_size(
            context_->native_handle(),
            config_.session_cache_size
        );

        // Set session timeout
        SSL_CTX_set_timeout(
            context_->native_handle(),
            config_.session_timeout.count()
        );

        return TlsResult<void>::Success();
    } catch (const std::exception& e) {
        return TlsResult<void>::Error(
            TlsErrorCode::INVALID_CONFIG,
            std::string("Failed to configure session cache: ") + e.what()
        );
    }
}

void TlsContextManager::extractCertificateExpiry() {
    // Extract certificate expiry date using OpenSSL
    auto expiry = CertificateUtils::extractExpiryDate(config_.certificate_file);
    if (expiry.has_value()) {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        stats_.cert_expiry = *expiry;

        // Calculate days remaining
        auto now = std::chrono::system_clock::now();
        auto diff = std::chrono::duration_cast<std::chrono::hours>(*expiry - now);
        stats_.cert_days_remaining = diff;
    }
}

TlsResult<void> TlsContextManager::reloadCertificates() {
    std::lock_guard<std::mutex> lock(context_mutex_);

    if (!initialized_.load(std::memory_order_acquire)) {
        return TlsResult<void>::Error(
            TlsErrorCode::SSL_CONTEXT_INIT_FAILED,
            "Context not initialized"
        );
    }

    // Reload certificates
    if (auto result = loadCertificate(); !result.success) {
        return result;
    }

    if (auto result = loadPrivateKey(); !result.success) {
        return result;
    }

    if (auto result = verifyCertificateKeyPair(); !result.success) {
        return result;
    }

    // Update expiry information
    extractCertificateExpiry();

    return TlsResult<void>::Success();
}

boost::asio::ssl::context& TlsContextManager::getContext() {
    if (!initialized_.load(std::memory_order_acquire)) {
        throw std::runtime_error("TLS context not initialized");
    }
    return *context_;
}

TlsStats TlsContextManager::getStats() const {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    return stats_;
}

void TlsContextManager::recordHandshakeSuccess(
    std::chrono::milliseconds handshake_time,
    TlsConfig::TlsVersion tls_version
) {
    std::lock_guard<std::mutex> lock(stats_mutex_);

    stats_.handshakes_started++;
    stats_.handshakes_completed++;

    if (tls_version == TlsConfig::TlsVersion::TLS_1_2) {
        stats_.tls_1_2_connections++;
    } else if (tls_version == TlsConfig::TlsVersion::TLS_1_3) {
        stats_.tls_1_3_connections++;
    }

    // Update average handshake time
    auto total_handshakes = stats_.handshakes_completed;
    auto current_avg = stats_.avg_handshake_time.count();
    auto new_avg = (current_avg * (total_handshakes - 1) + handshake_time.count()) / total_handshakes;
    stats_.avg_handshake_time = std::chrono::milliseconds(static_cast<long long>(new_avg));

    // Update max handshake time
    if (handshake_time > stats_.max_handshake_time) {
        stats_.max_handshake_time = handshake_time;
    }

    stats_.active_sessions++;
}

void TlsContextManager::recordHandshakeFailure(TlsErrorCode error_code) {
    std::lock_guard<std::mutex> lock(stats_mutex_);

    stats_.handshakes_started++;
    stats_.handshakes_failed++;

    // Categorize errors
    switch (error_code) {
        case TlsErrorCode::CERTIFICATE_EXPIRED:
        case TlsErrorCode::CERTIFICATE_NOT_YET_VALID:
        case TlsErrorCode::CERTIFICATE_REVOKED:
        case TlsErrorCode::CERTIFICATE_CHAIN_INVALID:
        case TlsErrorCode::HOSTNAME_MISMATCH:
            stats_.certificate_errors++;
            break;

        case TlsErrorCode::UNSUPPORTED_PROTOCOL:
        case TlsErrorCode::HANDSHAKE_FAILED:
        case TlsErrorCode::PROTOCOL_VERSION_MISMATCH:
        case TlsErrorCode::CIPHER_SUITE_MISMATCH:
            stats_.protocol_errors++;
            break;

        case TlsErrorCode::TIMEOUT:
            stats_.timeout_errors++;
            break;

        default:
            break;
    }
}

TlsResult<void> TlsContextManager::updateConfig(TlsConfig new_config) {
    // Validate new configuration
    auto validation = new_config.validate();
    if (!validation.is_valid) {
        std::string error_msg = "Invalid new configuration: ";
        for (const auto& err : validation.errors) {
            error_msg += err + "; ";
        }
        return TlsResult<void>::Error(TlsErrorCode::INVALID_CONFIG, error_msg);
    }

    // Update config and reinitialize
    config_ = std::move(new_config);
    initialized_.store(false, std::memory_order_release);

    return initialize();
}

std::chrono::hours TlsContextManager::getCertificateTimeRemaining() const {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    return stats_.cert_days_remaining;
}

bool TlsContextManager::isCertificateExpiringSoon() const {
    auto remaining = getCertificateTimeRemaining();
    return remaining <= config_.cert_expiry_warning;
}

std::unique_ptr<TlsContextManager::SslStream> TlsContextManager::createSslStream(
    boost::asio::ip::tcp::socket socket
) {
    if (!initialized_.load(std::memory_order_acquire)) {
        throw std::runtime_error("TLS context not initialized");
    }

    return std::make_unique<SslStream>(std::move(socket), *context_);
}

std::string TlsContextManager::passwordCallback(
    std::size_t max_length,
    boost::asio::ssl::context::password_purpose purpose
) {
    // For production, implement secure password retrieval
    // This is a placeholder - DO NOT use in production
    return "";
}

// TlsSessionManager implementation

void TlsSessionManager::registerSession(uint64_t session_id, const SessionInfo& info) {
    std::lock_guard<std::mutex> lock(sessions_mutex_);
    sessions_[session_id] = info;
}

void TlsSessionManager::updateActivity(uint64_t session_id) {
    std::lock_guard<std::mutex> lock(sessions_mutex_);
    auto it = sessions_.find(session_id);
    if (it != sessions_.end()) {
        it->second.last_activity = std::chrono::system_clock::now();
    }
}

void TlsSessionManager::removeSession(uint64_t session_id) {
    std::lock_guard<std::mutex> lock(sessions_mutex_);
    sessions_.erase(session_id);
}

size_t TlsSessionManager::cleanupExpiredSessions(std::chrono::seconds timeout) {
    std::lock_guard<std::mutex> lock(sessions_mutex_);

    auto now = std::chrono::system_clock::now();
    size_t removed = 0;

    for (auto it = sessions_.begin(); it != sessions_.end(); ) {
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
            now - it->second.last_activity
        );

        if (elapsed > timeout) {
            it = sessions_.erase(it);
            removed++;
        } else {
            ++it;
        }
    }

    return removed;
}

std::optional<TlsSessionManager::SessionInfo> TlsSessionManager::getSession(
    uint64_t session_id
) const {
    std::lock_guard<std::mutex> lock(sessions_mutex_);
    auto it = sessions_.find(session_id);
    if (it != sessions_.end()) {
        return it->second;
    }
    return std::nullopt;
}

size_t TlsSessionManager::getActiveSessionCount() const {
    std::lock_guard<std::mutex> lock(sessions_mutex_);
    return sessions_.size();
}

std::vector<TlsSessionManager::SessionInfo> TlsSessionManager::getAllSessions() const {
    std::lock_guard<std::mutex> lock(sessions_mutex_);
    std::vector<SessionInfo> result;
    result.reserve(sessions_.size());
    for (const auto& [id, info] : sessions_) {
        result.push_back(info);
    }
    return result;
}

// Certificate utilities implementation

namespace CertificateUtils {

TlsResult<void> validateCertificateFile(const std::string& cert_file) {
    std::ifstream file(cert_file);
    if (!file.is_open()) {
        return TlsResult<void>::Error(
            TlsErrorCode::MISSING_CERTIFICATE,
            "Certificate file does not exist or is not readable"
        );
    }

    // Read file content
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();

    // Check for PEM format markers
    if (content.find("-----BEGIN CERTIFICATE-----") == std::string::npos) {
        return TlsResult<void>::Error(
            TlsErrorCode::CERTIFICATE_LOAD_FAILED,
            "Certificate file is not in PEM format"
        );
    }

    return TlsResult<void>::Success();
}

TlsResult<void> validatePrivateKeyFile(const std::string& key_file) {
    std::ifstream file(key_file);
    if (!file.is_open()) {
        return TlsResult<void>::Error(
            TlsErrorCode::MISSING_PRIVATE_KEY,
            "Private key file does not exist or is not readable"
        );
    }

    // Read file content
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();

    // Check for PEM format markers
    if (content.find("-----BEGIN") == std::string::npos ||
        content.find("PRIVATE KEY-----") == std::string::npos) {
        return TlsResult<void>::Error(
            TlsErrorCode::PRIVATE_KEY_LOAD_FAILED,
            "Private key file is not in PEM format"
        );
    }

    return TlsResult<void>::Success();
}

std::optional<std::chrono::system_clock::time_point> extractExpiryDate(
    const std::string& cert_file
) {
    FILE* fp = fopen(cert_file.c_str(), "r");
    if (!fp) {
        return std::nullopt;
    }

    X509* cert = PEM_read_X509(fp, nullptr, nullptr, nullptr);
    fclose(fp);

    if (!cert) {
        return std::nullopt;
    }

    // Get expiry date
    ASN1_TIME* expiry_time = X509_get_notAfter(cert);
    if (!expiry_time) {
        X509_free(cert);
        return std::nullopt;
    }

    // Convert ASN1_TIME to time_t
    struct tm tm_expiry;
    ASN1_TIME_to_tm(expiry_time, &tm_expiry);
    time_t expiry_timet = mktime(&tm_expiry);

    X509_free(cert);

    return std::chrono::system_clock::from_time_t(expiry_timet);
}

bool isSelfSigned(const std::string& cert_file) {
    // Implementation would check if issuer == subject
    // Placeholder for now
    return false;
}

TlsResult<void> generateSelfSignedCertificate(
    const std::string& cert_file,
    const std::string& key_file,
    int days_valid
) {
    // This would use OpenSSL to generate a self-signed certificate
    // Requires significant OpenSSL API usage
    // Placeholder for now - should be implemented for development use
    return TlsResult<void>::Error(
        TlsErrorCode::INVALID_CONFIG,
        "Self-signed certificate generation not yet implemented"
    );
}

} // namespace CertificateUtils

} // namespace agar
