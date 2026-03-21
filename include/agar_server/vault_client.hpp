#pragma once

#include <string>
#include <map>
#include <memory>
#include <optional>
#include <chrono>
#include <future>
#include <functional>

namespace agar_server {

/**
 * HashiCorp Vault Client for secure secrets management
 * Provides secure storage, retrieval, and rotation of secrets
 */
class VaultClient {
public:
    struct VaultConfig {
        std::string vault_url;
        std::string auth_method;  // "token", "kubernetes", "aws", etc.
        std::string auth_path;
        std::string role_id;      // For AppRole auth
        std::string secret_id;    // For AppRole auth
        std::string token;        // For token auth
        std::string namespace_path; // Vault namespace
        bool tls_verify = true;
        std::string ca_cert_path;
        std::chrono::seconds token_renewal_interval{3600}; // 1 hour
    };

    struct Secret {
        std::string key;
        std::string value;
        std::chrono::system_clock::time_point created_at;
        std::chrono::system_clock::time_point expires_at;
        std::map<std::string, std::string> metadata;
        int version = 1;
    };

    struct SecretResponse {
        bool success;
        std::string error_message;
        std::optional<Secret> secret;
        std::map<std::string, Secret> secrets; // For bulk operations
    };

    explicit VaultClient(const VaultConfig& config);
    ~VaultClient();

    // Authentication
    bool authenticate();
    bool renew_token();
    bool is_authenticated() const;
    std::chrono::system_clock::time_point get_token_expiry() const;

    // Secret operations
    SecretResponse get_secret(const std::string& path, const std::string& key = "");
    SecretResponse put_secret(const std::string& path, const std::string& key, 
                             const std::string& value, 
                             const std::map<std::string, std::string>& metadata = {});
    SecretResponse put_secrets(const std::string& path, 
                              const std::map<std::string, std::string>& secrets,
                              const std::map<std::string, std::string>& metadata = {});
    bool delete_secret(const std::string& path, int version = 0);
    bool delete_secret_versions(const std::string& path, const std::vector<int>& versions);

    // Secret versioning
    std::vector<int> list_secret_versions(const std::string& path);
    SecretResponse get_secret_version(const std::string& path, int version);
    bool undelete_secret_version(const std::string& path, const std::vector<int>& versions);

    // Dynamic secrets (database credentials, etc.)
    SecretResponse generate_database_credentials(const std::string& role_name);
    SecretResponse generate_pki_certificate(const std::string& role_name, 
                                           const std::string& common_name,
                                           const std::vector<std::string>& alt_names = {});
    bool revoke_lease(const std::string& lease_id);

    // Secret rotation
    using RotationCallback = std::function<void(const std::string&, const Secret&, const Secret&)>;
    void register_rotation_callback(const std::string& path, RotationCallback callback);
    void start_automatic_rotation();
    void stop_automatic_rotation();

    // Encryption as a Service
    std::string encrypt_data(const std::string& key_name, const std::string& plaintext);
    std::string decrypt_data(const std::string& key_name, const std::string& ciphertext);
    std::string generate_data_key(const std::string& key_name);
    bool rotate_encryption_key(const std::string& key_name);

    // Health and status
    bool is_vault_healthy() const;
    std::string get_vault_status() const;
    std::map<std::string, std::string> get_vault_metrics() const;

    // Audit and compliance
    std::vector<std::string> get_audit_logs(const std::chrono::system_clock::time_point& start_time,
                                           const std::chrono::system_clock::time_point& end_time);
    bool enable_audit_logging(const std::string& audit_path);

private:
    class Impl;
    std::unique_ptr<Impl> pimpl_;
};

/**
 * Vault Secret Manager - High-level interface for common secret operations
 */
class VaultSecretManager {
public:
    explicit VaultSecretManager(std::shared_ptr<VaultClient> vault_client);

    // Database secrets
    struct DatabaseCredentials {
        std::string username;
        std::string password;
        std::string connection_string;
        std::chrono::system_clock::time_point expires_at;
    };

    std::optional<DatabaseCredentials> get_database_credentials(const std::string& database_name);
    bool rotate_database_credentials(const std::string& database_name);

    // TLS certificates
    struct TLSCertificate {
        std::string certificate;
        std::string private_key;
        std::string ca_certificate;
        std::chrono::system_clock::time_point expires_at;
    };

    std::optional<TLSCertificate> get_tls_certificate(const std::string& domain);
    bool renew_tls_certificate(const std::string& domain);

    // API keys and tokens
    std::optional<std::string> get_api_key(const std::string& service_name);
    bool rotate_api_key(const std::string& service_name);

    // Configuration secrets
    std::optional<std::string> get_config_value(const std::string& config_path, 
                                               const std::string& key);
    bool set_config_value(const std::string& config_path, 
                         const std::string& key, 
                         const std::string& value);

    // Encryption keys
    std::optional<std::string> get_encryption_key(const std::string& key_name);
    std::string encrypt_sensitive_data(const std::string& data);
    std::string decrypt_sensitive_data(const std::string& encrypted_data);

private:
    std::shared_ptr<VaultClient> vault_client_;
    std::map<std::string, std::chrono::system_clock::time_point> credential_cache_;
    std::mutex cache_mutex_;
};

/**
 * Vault Configuration Builder - Fluent interface for building Vault configuration
 */
class VaultConfigBuilder {
public:
    VaultConfigBuilder& vault_url(const std::string& url);
    VaultConfigBuilder& token_auth(const std::string& token);
    VaultConfigBuilder& app_role_auth(const std::string& role_id, const std::string& secret_id);
    VaultConfigBuilder& kubernetes_auth(const std::string& role);
    VaultConfigBuilder& namespace_path(const std::string& namespace_path);
    VaultConfigBuilder& tls_config(bool verify, const std::string& ca_cert_path = "");
    VaultConfigBuilder& token_renewal_interval(std::chrono::seconds interval);

    VaultClient::VaultConfig build() const;

private:
    VaultClient::VaultConfig config_;
};

} // namespace agar_server