# TLS/SSL Encryption Implementation Plan

**Status**: 🔴 CRITICAL BLOCKER for production deployment
**Priority**: P0 - Must implement before production
**Estimated Effort**: 2-3 days
**OWASP**: A04 - Cryptographic Failures

---

## Executive Summary

**Current State**: All network traffic is transmitted in **PLAIN TEXT**
- Player credentials sent unencrypted
- Game data visible to network sniffers
- Vulnerable to man-in-the-middle attacks
- Non-compliant with security standards

**Target State**: TLS 1.3 encryption for all network traffic
- End-to-end encryption
- Perfect forward secrecy
- Certificate-based authentication
- OWASP A04 compliance

**Impact of Delay**:
- ❌ Cannot deploy to production
- ❌ Data breach risk
- ❌ Compliance violations (GDPR, LGPD)
- ❌ Reputational damage if exploited

---

## Table of Contents

1. [Requirements](#requirements)
2. [Architecture](#architecture)
3. [Implementation Tasks](#implementation-tasks)
4. [Testing Strategy](#testing-strategy)
5. [Configuration](#configuration)
6. [Deployment Steps](#deployment-steps)
7. [Rollback Plan](#rollback-plan)
8. [Security Considerations](#security-considerations)

---

## Requirements

### Functional Requirements

1. **TLS 1.3 Support** (minimum TLS 1.2)
2. **Certificate Management**
   - Load certificates from files
   - Support for certificate chains
   - Certificate rotation without downtime
3. **Cipher Suite Control**
   - Modern cipher suites only
   - Disable weak ciphers (RC4, DES, MD5)
   - Prioritize AEAD ciphers (AES-GCM, ChaCha20-Poly1305)
4. **Performance**
   - Session resumption (reduce handshake overhead)
   - OCSP stapling (reduce client latency)
   - Hardware acceleration (AES-NI)

### Non-Functional Requirements

1. **Backward Compatibility**
   - Support gradual migration (TLS + plain text simultaneously)
   - Feature flag to enable/disable encryption
2. **Observability**
   - Log TLS handshake failures
   - Monitor cipher suite usage
   - Track certificate expiration
3. **Operability**
   - Configuration via config.json
   - Environment variable overrides
   - Hot reload of certificates (future)

---

## Architecture

### Current Architecture (Plain Text)

```
┌──────────┐                    ┌──────────┐
│  Client  │ ── TCP (8080) ──→  │  Server  │
└──────────┘    PLAIN TEXT       └──────────┘
```

### Target Architecture (TLS)

```
┌──────────┐                    ┌──────────┐
│  Client  │ ── TLS 1.3 (8080)→ │  Server  │
└──────────┘    ENCRYPTED        └──────────┘
     │                                │
     │  1. TCP Handshake              │
     │  2. TLS Handshake              │
     │     - ClientHello              │
     │     - ServerHello              │
     │     - Certificate              │
     │     - Finished                 │
     │  3. Encrypted Data             │
```

### Component Integration

```
NetworkServer
    ↓
ConnectionManager
    ↓
TcpSocket → TlsSocket (NEW)
    ↓
Boost.Asio SSL Stream
```

---

## Implementation Tasks

### Phase 1: Infrastructure (Day 1, 4 hours)

#### 1.1 Add Boost.Asio SSL Dependency

**File**: `CMakeLists.txt`

```cmake
# Find Boost with SSL component
find_package(Boost REQUIRED COMPONENTS system thread ssl)

# Link SSL libraries
target_link_libraries(agar-server PRIVATE
    Boost::system
    Boost::thread
    Boost::ssl
    OpenSSL::SSL
    OpenSSL::Crypto
)
```

**File**: `README.md`

Add installation instructions:
```bash
# Ubuntu/Debian
sudo apt-get install libssl-dev

# Windows (vcpkg)
vcpkg install openssl:x64-windows
```

#### 1.2 Create TLS Configuration Structure

**File**: `include/agar_server/tls_config.hpp` (NEW)

```cpp
#pragma once

#include <string>
#include <vector>

namespace agar {

struct TlsConfig {
    bool enabled = false;

    // Certificate paths
    std::string cert_file;
    std::string key_file;
    std::string ca_file;  // For client authentication
    std::string dh_file;  // Diffie-Hellman parameters

    // TLS version
    enum class Version {
        TLS_1_2,
        TLS_1_3
    };
    Version min_version = Version::TLS_1_2;
    Version max_version = Version::TLS_1_3;

    // Cipher suites (TLS 1.2)
    std::vector<std::string> cipher_list = {
        "ECDHE-RSA-AES256-GCM-SHA384",
        "ECDHE-RSA-AES128-GCM-SHA256",
        "ECDHE-RSA-CHACHA20-POLY1305"
    };

    // Cipher suites (TLS 1.3)
    std::vector<std::string> ciphersuites = {
        "TLS_AES_256_GCM_SHA384",
        "TLS_AES_128_GCM_SHA256",
        "TLS_CHACHA20_POLY1305_SHA256"
    };

    // Options
    bool verify_peer = false;  // Client certificate verification
    bool session_resumption = true;
    bool ocsp_stapling = false;  // Future enhancement

    // Performance
    bool use_session_cache = true;
    size_t session_cache_size = 1024;
};

} // namespace agar
```

#### 1.3 Update Server Config

**File**: `src/config/server_config.hpp`

Add TLS section:
```cpp
struct ServerConfig {
    // ... existing sections ...

    struct Tls {
        bool enabled = false;
        std::string certFile;
        std::string keyFile;
        std::string caFile;
        std::string dhFile;
        std::string minVersion = "TLS1.2";
        std::vector<std::string> cipherSuites;
        bool verifyPeer = false;
    } tls;
};
```

### Phase 2: Core Implementation (Day 1-2, 8 hours)

#### 2.1 Create TLS Context Manager

**File**: `src/network/tls/tls_context_manager.hpp` (NEW)

```cpp
#pragma once

#include "../../include/agar_server/tls_config.hpp"
#include "../../include/agar_server/result.hpp"
#include <boost/asio/ssl.hpp>
#include <memory>

namespace agar {

class TlsContextManager {
public:
    using SslContext = boost::asio::ssl::context;

    explicit TlsContextManager(const TlsConfig& config);

    Result<void> initialize();
    std::shared_ptr<SslContext> getContext() const { return context_; }

    // Certificate management
    Result<void> reloadCertificates();
    Result<void> validateCertificates() const;

    // Monitoring
    struct Stats {
        uint64_t handshakes_completed = 0;
        uint64_t handshakes_failed = 0;
        uint64_t session_reused = 0;
        std::chrono::system_clock::time_point cert_expiry;
    };

    Stats getStats() const;

private:
    TlsConfig config_;
    std::shared_ptr<SslContext> context_;
    mutable std::mutex stats_mutex_;
    Stats stats_;

    Result<void> loadCertificates();
    Result<void> configureCipherSuites();
    Result<void> configureOptions();
    std::chrono::system_clock::time_point getCertificateExpiry() const;
};

} // namespace agar
```

**File**: `src/network/tls/tls_context_manager.cpp` (NEW)

```cpp
#include "tls_context_manager.hpp"
#include <boost/asio/ssl/context.hpp>
#include <fstream>
#include <iostream>

namespace agar {

TlsContextManager::TlsContextManager(const TlsConfig& config)
    : config_(config)
    , context_(nullptr)
{}

Result<void> TlsContextManager::initialize() {
    try {
        // Create SSL context with TLS method
        context_ = std::make_shared<SslContext>(
            boost::asio::ssl::context::tlsv13_server  // or tlsv12_server
        );

        // Load certificates
        auto load_result = loadCertificates();
        if (load_result.is_error()) {
            return load_result;
        }

        // Configure cipher suites
        auto cipher_result = configureCipherSuites();
        if (cipher_result.is_error()) {
            return cipher_result;
        }

        // Configure options
        auto options_result = configureOptions();
        if (options_result.is_error()) {
            return options_result;
        }

        std::cout << "TLS context initialized successfully" << std::endl;
        return Result<void>::ok();
    }
    catch (const std::exception& e) {
        return Result<void>::error(
            "Failed to initialize TLS context: " + std::string(e.what())
        );
    }
}

Result<void> TlsContextManager::loadCertificates() {
    try {
        // Validate files exist
        std::ifstream cert_file(config_.cert_file);
        if (!cert_file.good()) {
            return Result<void>::error("Certificate file not found: " + config_.cert_file);
        }

        std::ifstream key_file(config_.key_file);
        if (!key_file.good()) {
            return Result<void>::error("Private key file not found: " + config_.key_file);
        }

        // Load certificate chain
        context_->use_certificate_chain_file(config_.cert_file);

        // Load private key
        context_->use_private_key_file(
            config_.key_file,
            boost::asio::ssl::context::pem
        );

        // Load CA file if specified
        if (!config_.ca_file.empty()) {
            context_->load_verify_file(config_.ca_file);
        }

        // Load DH parameters if specified
        if (!config_.dh_file.empty()) {
            context_->use_tmp_dh_file(config_.dh_file);
        }

        // Get certificate expiry
        stats_.cert_expiry = getCertificateExpiry();

        return Result<void>::ok();
    }
    catch (const std::exception& e) {
        return Result<void>::error(
            "Failed to load certificates: " + std::string(e.what())
        );
    }
}

Result<void> TlsContextManager::configureCipherSuites() {
    try {
        // TLS 1.2 cipher list
        if (!config_.cipher_list.empty()) {
            std::string cipher_string;
            for (const auto& cipher : config_.cipher_list) {
                if (!cipher_string.empty()) cipher_string += ":";
                cipher_string += cipher;
            }
            SSL_CTX_set_cipher_list(context_->native_handle(), cipher_string.c_str());
        }

        // TLS 1.3 ciphersuites
        if (!config_.ciphersuites.empty()) {
            std::string cipher_string;
            for (const auto& cipher : config_.ciphersuites) {
                if (!cipher_string.empty()) cipher_string += ":";
                cipher_string += cipher;
            }
            SSL_CTX_set_ciphersuites(context_->native_handle(), cipher_string.c_str());
        }

        return Result<void>::ok();
    }
    catch (const std::exception& e) {
        return Result<void>::error(
            "Failed to configure cipher suites: " + std::string(e.what())
        );
    }
}

Result<void> TlsContextManager::configureOptions() {
    try {
        // Set options
        context_->set_options(
            boost::asio::ssl::context::default_workarounds |
            boost::asio::ssl::context::no_sslv2 |
            boost::asio::ssl::context::no_sslv3 |
            boost::asio::ssl::context::no_tlsv1 |
            boost::asio::ssl::context::no_tlsv1_1 |
            boost::asio::ssl::context::single_dh_use
        );

        // Configure session cache
        if (config_.use_session_cache) {
            SSL_CTX_set_session_cache_mode(
                context_->native_handle(),
                SSL_SESS_CACHE_SERVER
            );
            SSL_CTX_sess_set_cache_size(
                context_->native_handle(),
                config_.session_cache_size
            );
        }

        // Configure peer verification
        if (config_.verify_peer) {
            context_->set_verify_mode(boost::asio::ssl::verify_peer);
        } else {
            context_->set_verify_mode(boost::asio::ssl::verify_none);
        }

        return Result<void>::ok();
    }
    catch (const std::exception& e) {
        return Result<void>::error(
            "Failed to configure TLS options: " + std::string(e.what())
        );
    }
}

std::chrono::system_clock::time_point TlsContextManager::getCertificateExpiry() const {
    // TODO: Parse certificate and extract expiry date
    // This requires OpenSSL X509 certificate parsing
    return std::chrono::system_clock::now() + std::chrono::hours(24 * 365);
}

} // namespace agar
```

#### 2.2 Integrate TLS into Connection

**File**: `src/network/connection/tls_connection.hpp` (NEW)

```cpp
#pragma once

#include "../../include/agar_server/result.hpp"
#include "../../include/agar_server/data_types.hpp"
#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>
#include <memory>
#include <vector>

namespace agar {

class TlsConnection {
public:
    using SslSocket = boost::asio::ssl::stream<boost::asio::ip::tcp::socket>;
    using SslContext = boost::asio::ssl::context;

    TlsConnection(
        boost::asio::io_context& io_context,
        std::shared_ptr<SslContext> ssl_context,
        ClientId client_id
    );

    ~TlsConnection();

    Result<void> startHandshake();
    Result<void> asyncRead();
    Result<void> asyncWrite(const std::vector<uint8_t>& data);
    void disconnect();

    bool isConnected() const;
    SslSocket& socket() { return *socket_; }

private:
    std::shared_ptr<SslSocket> socket_;
    ClientId client_id_;
    bool handshake_complete_;

    void handleHandshake(const boost::system::error_code& error);
    void handleRead(const boost::system::error_code& error, size_t bytes_transferred);
    void handleWrite(const boost::system::error_code& error);
};

} // namespace agar
```

### Phase 3: Testing (Day 2, 4 hours)

Create test files:
- `tests/test_tls_context.cpp`
- `tests/test_tls_handshake.cpp`
- `tests/test_tls_encryption.cpp`

### Phase 4: Configuration & Documentation (Day 3, 4 hours)

Update configuration files, README, deployment guides.

---

## Testing Strategy

### Unit Tests

```cpp
TEST_CASE("TLS - Context initialization", "[tls]") {
    TlsConfig config;
    config.enabled = true;
    config.cert_file = "test/fixtures/cert.pem";
    config.key_file = "test/fixtures/key.pem";

    TlsContextManager manager(config);
    auto result = manager.initialize();

    REQUIRE(result.is_ok());
}

TEST_CASE("TLS - Certificate validation", "[tls]") {
    // Test with invalid certificate
    // Test with expired certificate
    // Test with missing private key
}

TEST_CASE("TLS - Cipher suite configuration", "[tls]") {
    // Test TLS 1.2 ciphers
    // Test TLS 1.3 ciphersuites
    // Test weak cipher rejection
}
```

### Integration Tests

```bash
# Test TLS handshake
openssl s_client -connect localhost:8080 -tls1_3

# Verify certificate
openssl s_client -showcerts -connect localhost:8080 < /dev/null

# Test cipher suites
nmap --script ssl-enum-ciphers -p 8080 localhost
```

### Load Testing

```bash
# Test TLS performance
ab -n 10000 -c 100 -f TLS1.3 https://localhost:8080/
```

---

## Configuration

### config.json

```json
{
  "network": {
    "enableEncryption": true
  },
  "tls": {
    "enabled": true,
    "certFile": "/etc/agar-server/tls/server.crt",
    "keyFile": "/etc/agar-server/tls/server.key",
    "caFile": "/etc/agar-server/tls/ca.crt",
    "dhFile": "/etc/agar-server/tls/dhparam.pem",
    "minVersion": "TLS1.2",
    "cipherSuites": [
      "ECDHE-RSA-AES256-GCM-SHA384",
      "ECDHE-RSA-AES128-GCM-SHA256"
    ],
    "verifyPeer": false
  }
}
```

### Generate Test Certificates

```bash
# Generate private key
openssl genrsa -out server.key 2048

# Generate self-signed certificate
openssl req -new -x509 -key server.key -out server.crt -days 365

# Generate DH parameters
openssl dhparam -out dhparam.pem 2048
```

---

## Deployment Steps

### Step 1: Install OpenSSL

```bash
sudo apt-get install -y libssl-dev
```

### Step 2: Generate Production Certificates

```bash
# Use Let's Encrypt
certbot certonly --standalone -d game.example.com
```

### Step 3: Update Configuration

```bash
vim /etc/agar-server/config.json
# Set enableEncryption: true
# Set certificate paths
```

### Step 4: Test

```bash
# Start server
systemctl start agar-server

# Test connection
openssl s_client -connect localhost:8080

# Verify cipher
openssl s_client -cipher TLS_AES_256_GCM_SHA384 -connect localhost:8080
```

### Step 5: Monitor

```bash
# Check logs
journalctl -u agar-server -f

# Monitor handshakes
curl http://localhost:8081/health | jq '.components.tls'
```

---

## Rollback Plan

If TLS causes issues:

1. **Disable TLS** in config.json:
   ```json
   {
     "network": {
       "enableEncryption": false
     }
   }
   ```

2. **Restart server**:
   ```bash
   systemctl restart agar-server
   ```

3. **Verify plain text mode**:
   ```bash
   telnet localhost 8080
   ```

---

## Security Considerations

### 1. Certificate Management

- Use Let's Encrypt for production
- Rotate certificates every 90 days
- Monitor expiration dates
- Store private keys securely (600 permissions)

### 2. Cipher Suite Selection

Modern ciphers only:
- ✅ AES-256-GCM (AEAD)
- ✅ AES-128-GCM (AEAD)
- ✅ ChaCha20-Poly1305 (AEAD)
- ❌ RC4, DES, 3DES (weak)
- ❌ MD5, SHA1 (broken)

### 3. Performance Impact

Expected overhead:
- Handshake: +2-5ms
- Encryption/Decryption: +1-2ms per message
- Session resumption: <1ms

Mitigation:
- Enable session cache
- Use hardware acceleration (AES-NI)
- Consider TLS 1.3 (faster handshake)

---

## Implementation Timeline

| Day | Hours | Tasks |
|-----|-------|-------|
| 1 | 4 | Infrastructure setup |
| 1-2 | 8 | Core TLS implementation |
| 2 | 4 | Testing |
| 3 | 4 | Documentation & deployment |
| **Total** | **20** | **2.5 days** |

---

## Success Criteria

- ✅ TLS 1.2+ working
- ✅ All tests passing (unit, integration, load)
- ✅ Certificate validation working
- ✅ Performance overhead <5%
- ✅ Health check endpoint reports TLS status
- ✅ Documentation complete
- ✅ Production deployment guide updated
- ✅ OWASP A04 compliance achieved

---

## Risk Assessment

| Risk | Likelihood | Impact | Mitigation |
|------|-----------|--------|------------|
| Certificate expiry | Medium | High | Automated monitoring + alerts |
| Performance degradation | Low | Medium | Load testing + optimization |
| Compatibility issues | Low | High | Gradual rollout + rollback plan |
| Configuration errors | Medium | High | Validation + dry-run mode |

---

## Post-Implementation

### Monitoring

Add Prometheus metrics:
```cpp
// TLS metrics
tls_handshakes_total{status="success"}
tls_handshakes_total{status="failed"}
tls_session_reused_total
tls_certificate_expiry_seconds
```

### Alerts

```yaml
# Prometheus alert rules
- alert: TlsCertificateExpiringSoon
  expr: tls_certificate_expiry_seconds < 7 * 24 * 3600
  annotations:
    summary: "TLS certificate expires in < 7 days"

- alert: HighTlsHandshakeFailureRate
  expr: rate(tls_handshakes_total{status="failed"}[5m]) > 0.1
  annotations:
    summary: "High TLS handshake failure rate"
```

---

**Priority**: 🔴 P0 - CRITICAL
**Status**: 📋 PLANNED
**Estimate**: 2-3 days
**Blocker**: YES - Cannot deploy without this

---

**Last Updated**: 2026-01-22
**Author**: Security Team
