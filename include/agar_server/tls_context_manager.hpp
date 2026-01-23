#ifndef AGAR_TLS_CONTEXT_MANAGER_HPP
#define AGAR_TLS_CONTEXT_MANAGER_HPP

#include "agar_server/tls_config.hpp"
#include <memory>
#include <mutex>
#include <atomic>
#include <boost/asio/ssl.hpp>
#include <boost/asio/ip/tcp.hpp>

namespace agar {

/**
 * TLS Context Manager
 *
 * Manages SSL/TLS contexts for secure network communication.
 * Handles certificate loading, cipher configuration, and session management.
 *
 * Thread-safe: Can be safely accessed from multiple threads.
 *
 * Usage:
 *   TlsConfig config = TlsConfig::createDefault("cert.pem", "key.pem");
 *   TlsContextManager manager(config);
 *   auto result = manager.initialize();
 *   if (result.success) {
 *       auto& context = manager.getContext();
 *       // Use context for SSL connections
 *   }
 */
class TlsContextManager {
public:
    using SslContext = boost::asio::ssl::context;
    using SslStream = boost::asio::ssl::stream<boost::asio::ip::tcp::socket>;

    /**
     * Constructs TLS context manager with configuration
     * @param config TLS configuration
     */
    explicit TlsContextManager(TlsConfig config);

    /**
     * Destructor - ensures resources are cleaned up
     */
    ~TlsContextManager();

    // Non-copyable
    TlsContextManager(const TlsContextManager&) = delete;
    TlsContextManager& operator=(const TlsContextManager&) = delete;

    // Movable
    TlsContextManager(TlsContextManager&&) noexcept = default;
    TlsContextManager& operator=(TlsContextManager&&) noexcept = default;

    /**
     * Initializes the SSL context
     *
     * Steps:
     * 1. Validate configuration
     * 2. Create SSL context with appropriate method
     * 3. Load certificates and private key
     * 4. Configure cipher suites
     * 5. Set up session cache
     * 6. Apply security options
     *
     * @return Result indicating success or failure with error details
     */
    TlsResult<void> initialize();

    /**
     * Reloads certificates without restarting the server
     * Useful for certificate rotation
     *
     * @return Result indicating success or failure
     */
    TlsResult<void> reloadCertificates();

    /**
     * Gets the SSL context (must be initialized first)
     * @return Reference to SSL context
     * @throws std::runtime_error if not initialized
     */
    SslContext& getContext();

    /**
     * Checks if the context is initialized
     */
    bool isInitialized() const {
        return initialized_.load(std::memory_order_acquire);
    }

    /**
     * Gets current TLS statistics
     */
    TlsStats getStats() const;

    /**
     * Records a successful handshake
     * @param handshake_time Duration of handshake
     * @param tls_version TLS version used (1.2 or 1.3)
     */
    void recordHandshakeSuccess(
        std::chrono::milliseconds handshake_time,
        TlsConfig::TlsVersion tls_version
    );

    /**
     * Records a failed handshake
     * @param error_code TLS error code
     */
    void recordHandshakeFailure(TlsErrorCode error_code);

    /**
     * Gets the current configuration
     */
    const TlsConfig& getConfig() const {
        return config_;
    }

    /**
     * Updates configuration and reinitializes context
     * @param new_config New TLS configuration
     * @return Result indicating success or failure
     */
    TlsResult<void> updateConfig(TlsConfig new_config);

    /**
     * Validates certificate expiry and returns days remaining
     * @return Days until certificate expires (negative if expired)
     */
    std::chrono::hours getCertificateTimeRemaining() const;

    /**
     * Checks if certificate is expiring soon based on config warning period
     */
    bool isCertificateExpiringSoon() const;

    /**
     * Creates an SSL stream for a new connection
     * @param socket TCP socket to wrap with SSL
     * @return SSL stream
     */
    std::unique_ptr<SslStream> createSslStream(
        boost::asio::ip::tcp::socket socket
    );

private:
    /**
     * Loads server certificate from file
     */
    TlsResult<void> loadCertificate();

    /**
     * Loads private key from file
     */
    TlsResult<void> loadPrivateKey();

    /**
     * Verifies certificate and key match
     */
    TlsResult<void> verifyCertificateKeyPair();

    /**
     * Loads CA certificate if configured
     */
    TlsResult<void> loadCACertificate();

    /**
     * Loads DH parameters if configured
     */
    TlsResult<void> loadDHParameters();

    /**
     * Configures cipher suites
     */
    TlsResult<void> configureCipherSuites();

    /**
     * Configures TLS protocol versions
     */
    TlsResult<void> configureProtocolVersions();

    /**
     * Configures session cache settings
     */
    TlsResult<void> configureSessionCache();

    /**
     * Applies security options (disable compression, etc.)
     */
    TlsResult<void> applySecurityOptions();

    /**
     * Configures client certificate verification if required
     */
    TlsResult<void> configureClientVerification();

    /**
     * Extracts certificate expiry date
     */
    void extractCertificateExpiry();

    /**
     * Password callback for encrypted private keys
     */
    std::string passwordCallback(
        std::size_t max_length,
        boost::asio::ssl::context::password_purpose purpose
    );

    // Configuration
    TlsConfig config_;

    // SSL context
    std::unique_ptr<SslContext> context_;
    std::atomic<bool> initialized_{false};

    // Statistics
    mutable std::mutex stats_mutex_;
    TlsStats stats_;

    // Thread safety
    mutable std::mutex context_mutex_;
};

/**
 * TLS Session Manager
 *
 * Manages TLS session state for connected clients.
 * Tracks active sessions and enforces session limits.
 */
class TlsSessionManager {
public:
    struct SessionInfo {
        uint64_t session_id;
        std::chrono::system_clock::time_point created_at;
        std::chrono::system_clock::time_point last_activity;
        TlsConfig::TlsVersion tls_version;
        std::string cipher_suite;
        bool client_cert_verified;
    };

    /**
     * Registers a new TLS session
     */
    void registerSession(uint64_t session_id, const SessionInfo& info);

    /**
     * Updates session activity timestamp
     */
    void updateActivity(uint64_t session_id);

    /**
     * Removes a session
     */
    void removeSession(uint64_t session_id);

    /**
     * Cleans up expired sessions
     * @param timeout Session timeout duration
     * @return Number of sessions removed
     */
    size_t cleanupExpiredSessions(std::chrono::seconds timeout);

    /**
     * Gets session information
     */
    std::optional<SessionInfo> getSession(uint64_t session_id) const;

    /**
     * Gets count of active sessions
     */
    size_t getActiveSessionCount() const;

    /**
     * Gets all active sessions
     */
    std::vector<SessionInfo> getAllSessions() const;

private:
    mutable std::mutex sessions_mutex_;
    std::unordered_map<uint64_t, SessionInfo> sessions_;
};

/**
 * Certificate utilities for validation and information extraction
 */
namespace CertificateUtils {

    /**
     * Validates certificate file format and content
     */
    TlsResult<void> validateCertificateFile(const std::string& cert_file);

    /**
     * Validates private key file format and content
     */
    TlsResult<void> validatePrivateKeyFile(const std::string& key_file);

    /**
     * Extracts certificate subject name
     */
    std::optional<std::string> extractSubjectName(const std::string& cert_file);

    /**
     * Extracts certificate issuer name
     */
    std::optional<std::string> extractIssuerName(const std::string& cert_file);

    /**
     * Extracts certificate expiry date
     */
    std::optional<std::chrono::system_clock::time_point> extractExpiryDate(
        const std::string& cert_file
    );

    /**
     * Checks if certificate is self-signed
     */
    bool isSelfSigned(const std::string& cert_file);

    /**
     * Generates self-signed certificate for development (OpenSSL required)
     * @param cert_file Output certificate file path
     * @param key_file Output private key file path
     * @param days_valid Certificate validity in days
     */
    TlsResult<void> generateSelfSignedCertificate(
        const std::string& cert_file,
        const std::string& key_file,
        int days_valid = 365
    );

} // namespace CertificateUtils

} // namespace agar

#endif // AGAR_TLS_CONTEXT_MANAGER_HPP
