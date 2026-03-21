#include "agar_server/vault_client.hpp"
#include <curl/curl.h>
#include <json/json.h>
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <sstream>
#include <iomanip>

namespace agar_server {

// HTTP response structure for libcurl
struct HttpResponse {
    std::string data;
    long response_code = 0;
    
    static size_t WriteCallback(void* contents, size_t size, size_t nmemb, HttpResponse* response) {
        size_t total_size = size * nmemb;
        response->data.append(static_cast<char*>(contents), total_size);
        return total_size;
    }
};

class VaultClient::Impl {
public:
    VaultConfig config_;
    std::string auth_token_;
    std::chrono::system_clock::time_point token_expiry_;
    std::atomic<bool> authenticated_{false};
    std::atomic<bool> rotation_active_{false};
    std::thread rotation_thread_;
    std::mutex token_mutex_;
    std::condition_variable rotation_cv_;
    std::map<std::string, RotationCallback> rotation_callbacks_;

    explicit Impl(const VaultConfig& config) : config_(config) {
        curl_global_init(CURL_GLOBAL_DEFAULT);
    }

    ~Impl() {
        stop_rotation();
        curl_global_cleanup();
    }

    HttpResponse make_request(const std::string& method, const std::string& path, 
                             const std::string& data = "", 
                             const std::map<std::string, std::string>& headers = {}) {
        CURL* curl = curl_easy_init();
        HttpResponse response;
        
        if (!curl) {
            response.response_code = 0;
            return response;
        }

        std::string url = config_.vault_url + "/v1/" + path;
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, HttpResponse::WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

        // Set HTTP method
        if (method == "POST") {
            curl_easy_setopt(curl, CURLOPT_POST, 1L);
            if (!data.empty()) {
                curl_easy_setopt(curl, CURLOPT_POSTFIELDS, data.c_str());
            }
        } else if (method == "PUT") {
            curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "PUT");
            if (!data.empty()) {
                curl_easy_setopt(curl, CURLOPT_POSTFIELDS, data.c_str());
            }
        } else if (method == "DELETE") {
            curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "DELETE");
        }

        // Set headers
        struct curl_slist* header_list = nullptr;
        
        // Add authentication header
        if (authenticated_ && !auth_token_.empty()) {
            std::string auth_header = "X-Vault-Token: " + auth_token_;
            header_list = curl_slist_append(header_list, auth_header.c_str());
        }
        
        // Add namespace header if configured
        if (!config_.namespace_path.empty()) {
            std::string namespace_header = "X-Vault-Namespace: " + config_.namespace_path;
            header_list = curl_slist_append(header_list, namespace_header.c_str());
        }
        
        // Add content type for POST/PUT requests
        if (method == "POST" || method == "PUT") {
            header_list = curl_slist_append(header_list, "Content-Type: application/json");
        }
        
        // Add custom headers
        for (const auto& [key, value] : headers) {
            std::string header = key + ": " + value;
            header_list = curl_slist_append(header_list, header.c_str());
        }
        
        if (header_list) {
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, header_list);
        }

        // TLS configuration
        if (config_.tls_verify) {
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
            if (!config_.ca_cert_path.empty()) {
                curl_easy_setopt(curl, CURLOPT_CAINFO, config_.ca_cert_path.c_str());
            }
        } else {
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
        }

        // Perform request
        CURLcode res = curl_easy_perform(curl);
        
        if (res == CURLE_OK) {
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.response_code);
        } else {
            response.response_code = 0;
            response.data = curl_easy_strerror(res);
        }

        if (header_list) {
            curl_slist_free_all(header_list);
        }
        curl_easy_cleanup(curl);
        
        return response;
    }

    Json::Value parse_json_response(const HttpResponse& response) {
        Json::Value root;
        Json::CharReaderBuilder builder;
        std::string errors;
        
        std::istringstream stream(response.data);
        if (!Json::parseFromStream(builder, stream, &root, &errors)) {
            root["parse_error"] = errors;
        }
        
        return root;
    }

    void start_rotation() {
        rotation_active_ = true;
        rotation_thread_ = std::thread([this]() {
            while (rotation_active_) {
                std::unique_lock<std::mutex> lock(token_mutex_);
                
                // Wait for renewal interval or stop signal
                if (rotation_cv_.wait_for(lock, config_.token_renewal_interval, 
                                        [this]() { return !rotation_active_; })) {
                    break; // Stop signal received
                }
                
                // Renew token if needed
                auto now = std::chrono::system_clock::now();
                if (now >= token_expiry_ - std::chrono::minutes(5)) { // Renew 5 minutes before expiry
                    renew_token_impl();
                }
                
                // Process rotation callbacks
                for (const auto& [path, callback] : rotation_callbacks_) {
                    // Check if secret needs rotation (implementation would check actual secret age)
                    // For now, we'll simulate rotation check
                }
            }
        });
    }

    void stop_rotation() {
        rotation_active_ = false;
        rotation_cv_.notify_all();
        if (rotation_thread_.joinable()) {
            rotation_thread_.join();
        }
    }

    bool authenticate_impl() {
        if (config_.auth_method == "token") {
            return authenticate_token();
        } else if (config_.auth_method == "approle") {
            return authenticate_approle();
        } else if (config_.auth_method == "kubernetes") {
            return authenticate_kubernetes();
        }
        return false;
    }

    bool authenticate_token() {
        if (config_.token.empty()) {
            return false;
        }
        
        auth_token_ = config_.token;
        
        // Verify token by looking up self
        auto response = make_request("GET", "auth/token/lookup-self");
        if (response.response_code == 200) {
            auto json_response = parse_json_response(response);
            if (json_response.isMember("data") && json_response["data"].isMember("ttl")) {
                int ttl = json_response["data"]["ttl"].asInt();
                token_expiry_ = std::chrono::system_clock::now() + std::chrono::seconds(ttl);
                authenticated_ = true;
                return true;
            }
        }
        
        return false;
    }

    bool authenticate_approle() {
        if (config_.role_id.empty() || config_.secret_id.empty()) {
            return false;
        }
        
        Json::Value auth_data;
        auth_data["role_id"] = config_.role_id;
        auth_data["secret_id"] = config_.secret_id;
        
        Json::StreamWriterBuilder builder;
        std::string json_string = Json::writeString(builder, auth_data);
        
        auto response = make_request("POST", "auth/" + config_.auth_path + "/login", json_string);
        if (response.response_code == 200) {
            auto json_response = parse_json_response(response);
            if (json_response.isMember("auth") && json_response["auth"].isMember("client_token")) {
                auth_token_ = json_response["auth"]["client_token"].asString();
                int lease_duration = json_response["auth"]["lease_duration"].asInt();
                token_expiry_ = std::chrono::system_clock::now() + std::chrono::seconds(lease_duration);
                authenticated_ = true;
                return true;
            }
        }
        
        return false;
    }

    bool authenticate_kubernetes() {
        // Read Kubernetes service account token
        std::ifstream token_file("/var/run/secrets/kubernetes.io/serviceaccount/token");
        if (!token_file.is_open()) {
            return false;
        }
        
        std::string k8s_token;
        std::getline(token_file, k8s_token);
        token_file.close();
        
        Json::Value auth_data;
        auth_data["jwt"] = k8s_token;
        auth_data["role"] = config_.role_id; // In k8s auth, role_id contains the role name
        
        Json::StreamWriterBuilder builder;
        std::string json_string = Json::writeString(builder, auth_data);
        
        auto response = make_request("POST", "auth/" + config_.auth_path + "/login", json_string);
        if (response.response_code == 200) {
            auto json_response = parse_json_response(response);
            if (json_response.isMember("auth") && json_response["auth"].isMember("client_token")) {
                auth_token_ = json_response["auth"]["client_token"].asString();
                int lease_duration = json_response["auth"]["lease_duration"].asInt();
                token_expiry_ = std::chrono::system_clock::now() + std::chrono::seconds(lease_duration);
                authenticated_ = true;
                return true;
            }
        }
        
        return false;
    }

    bool renew_token_impl() {
        if (!authenticated_ || auth_token_.empty()) {
            return false;
        }
        
        auto response = make_request("POST", "auth/token/renew-self");
        if (response.response_code == 200) {
            auto json_response = parse_json_response(response);
            if (json_response.isMember("auth") && json_response["auth"].isMember("lease_duration")) {
                int lease_duration = json_response["auth"]["lease_duration"].asInt();
                token_expiry_ = std::chrono::system_clock::now() + std::chrono::seconds(lease_duration);
                return true;
            }
        }
        
        return false;
    }
};

// VaultClient implementation
VaultClient::VaultClient(const VaultConfig& config) 
    : pimpl_(std::make_unique<Impl>(config)) {
}

VaultClient::~VaultClient() = default;

bool VaultClient::authenticate() {
    return pimpl_->authenticate_impl();
}

bool VaultClient::renew_token() {
    std::lock_guard<std::mutex> lock(pimpl_->token_mutex_);
    return pimpl_->renew_token_impl();
}

bool VaultClient::is_authenticated() const {
    return pimpl_->authenticated_;
}

std::chrono::system_clock::time_point VaultClient::get_token_expiry() const {
    return pimpl_->token_expiry_;
}

VaultClient::SecretResponse VaultClient::get_secret(const std::string& path, const std::string& key) {
    SecretResponse result;
    
    if (!is_authenticated()) {
        result.success = false;
        result.error_message = "Not authenticated";
        return result;
    }
    
    auto response = pimpl_->make_request("GET", path);
    if (response.response_code == 200) {
        auto json_response = pimpl_->parse_json_response(response);
        if (json_response.isMember("data") && json_response["data"].isMember("data")) {
            auto data = json_response["data"]["data"];
            
            if (key.empty()) {
                // Return all secrets
                for (const auto& member_name : data.getMemberNames()) {
                    Secret secret;
                    secret.key = member_name;
                    secret.value = data[member_name].asString();
                    secret.created_at = std::chrono::system_clock::now(); // Would parse from metadata
                    result.secrets[member_name] = secret;
                }
            } else {
                // Return specific secret
                if (data.isMember(key)) {
                    Secret secret;
                    secret.key = key;
                    secret.value = data[key].asString();
                    secret.created_at = std::chrono::system_clock::now();
                    result.secret = secret;
                }
            }
            result.success = true;
        }
    } else {
        result.success = false;
        result.error_message = "HTTP " + std::to_string(response.response_code) + ": " + response.data;
    }
    
    return result;
}

VaultClient::SecretResponse VaultClient::put_secret(const std::string& path, 
                                                   const std::string& key, 
                                                   const std::string& value,
                                                   const std::map<std::string, std::string>& metadata) {
    SecretResponse result;
    
    if (!is_authenticated()) {
        result.success = false;
        result.error_message = "Not authenticated";
        return result;
    }
    
    Json::Value request_data;
    request_data["data"][key] = value;
    
    if (!metadata.empty()) {
        for (const auto& [meta_key, meta_value] : metadata) {
            request_data["metadata"][meta_key] = meta_value;
        }
    }
    
    Json::StreamWriterBuilder builder;
    std::string json_string = Json::writeString(builder, request_data);
    
    auto response = pimpl_->make_request("POST", path, json_string);
    result.success = (response.response_code == 200 || response.response_code == 204);
    
    if (!result.success) {
        result.error_message = "HTTP " + std::to_string(response.response_code) + ": " + response.data;
    }
    
    return result;
}

void VaultClient::start_automatic_rotation() {
    pimpl_->start_rotation();
}

void VaultClient::stop_automatic_rotation() {
    pimpl_->stop_rotation();
}

// VaultSecretManager implementation
VaultSecretManager::VaultSecretManager(std::shared_ptr<VaultClient> vault_client)
    : vault_client_(vault_client) {
}

std::optional<VaultSecretManager::DatabaseCredentials> 
VaultSecretManager::get_database_credentials(const std::string& database_name) {
    auto response = vault_client_->get_secret("database/creds/" + database_name);
    if (response.success && response.secret) {
        DatabaseCredentials creds;
        creds.username = response.secret->value; // Simplified - would parse JSON response
        // Would extract password, connection string, etc. from the response
        return creds;
    }
    return std::nullopt;
}

// VaultConfigBuilder implementation
VaultConfigBuilder& VaultConfigBuilder::vault_url(const std::string& url) {
    config_.vault_url = url;
    return *this;
}

VaultConfigBuilder& VaultConfigBuilder::token_auth(const std::string& token) {
    config_.auth_method = "token";
    config_.token = token;
    return *this;
}

VaultConfigBuilder& VaultConfigBuilder::app_role_auth(const std::string& role_id, 
                                                     const std::string& secret_id) {
    config_.auth_method = "approle";
    config_.role_id = role_id;
    config_.secret_id = secret_id;
    config_.auth_path = "approle";
    return *this;
}

VaultClient::VaultConfig VaultConfigBuilder::build() const {
    return config_;
}

} // namespace agar_server