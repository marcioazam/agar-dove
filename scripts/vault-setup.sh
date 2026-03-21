#!/bin/bash

# HashiCorp Vault Setup Script for Agar Server
# This script initializes and configures Vault for production use

set -euo pipefail

# Configuration
VAULT_ADDR="${VAULT_ADDR:-https://vault:8200}"
VAULT_NAMESPACE="${VAULT_NAMESPACE:-}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CONFIG_DIR="${SCRIPT_DIR}/../config"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Logging functions
log_info() {
    echo -e "${BLUE}[INFO]${NC} $1"
}

log_success() {
    echo -e "${GREEN}[SUCCESS]${NC} $1"
}

log_warning() {
    echo -e "${YELLOW}[WARNING]${NC} $1"
}

log_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

# Check if Vault is available
check_vault_availability() {
    log_info "Checking Vault availability..."
    
    if ! command -v vault &> /dev/null; then
        log_error "Vault CLI not found. Please install HashiCorp Vault."
        exit 1
    fi
    
    # Set Vault address
    export VAULT_ADDR
    
    # Check if Vault is reachable
    if ! vault status &> /dev/null; then
        log_error "Cannot connect to Vault at ${VAULT_ADDR}"
        exit 1
    fi
    
    log_success "Vault is available at ${VAULT_ADDR}"
}

# Initialize Vault (if not already initialized)
initialize_vault() {
    log_info "Checking Vault initialization status..."
    
    if vault status | grep -q "Initialized.*true"; then
        log_info "Vault is already initialized"
        return 0
    fi
    
    log_info "Initializing Vault..."
    
    # Initialize with 5 key shares and threshold of 3
    vault operator init \
        -key-shares=5 \
        -key-threshold=3 \
        -format=json > vault-init.json
    
    if [[ $? -eq 0 ]]; then
        log_success "Vault initialized successfully"
        log_warning "IMPORTANT: Save the vault-init.json file securely!"
        log_warning "Unseal keys and root token are stored in vault-init.json"
    else
        log_error "Failed to initialize Vault"
        exit 1
    fi
}

# Unseal Vault
unseal_vault() {
    log_info "Checking Vault seal status..."
    
    if vault status | grep -q "Sealed.*false"; then
        log_info "Vault is already unsealed"
        return 0
    fi
    
    if [[ ! -f vault-init.json ]]; then
        log_error "vault-init.json not found. Cannot unseal Vault."
        exit 1
    fi
    
    log_info "Unsealing Vault..."
    
    # Extract unseal keys from init file
    UNSEAL_KEY_1=$(jq -r '.unseal_keys_b64[0]' vault-init.json)
    UNSEAL_KEY_2=$(jq -r '.unseal_keys_b64[1]' vault-init.json)
    UNSEAL_KEY_3=$(jq -r '.unseal_keys_b64[2]' vault-init.json)
    
    # Unseal with threshold keys
    vault operator unseal "$UNSEAL_KEY_1"
    vault operator unseal "$UNSEAL_KEY_2"
    vault operator unseal "$UNSEAL_KEY_3"
    
    if vault status | grep -q "Sealed.*false"; then
        log_success "Vault unsealed successfully"
    else
        log_error "Failed to unseal Vault"
        exit 1
    fi
}

# Authenticate with root token
authenticate_vault() {
    log_info "Authenticating with Vault..."
    
    if [[ ! -f vault-init.json ]]; then
        log_error "vault-init.json not found. Cannot authenticate."
        exit 1
    fi
    
    # Extract root token
    ROOT_TOKEN=$(jq -r '.root_token' vault-init.json)
    
    # Login with root token
    vault auth "$ROOT_TOKEN"
    
    if [[ $? -eq 0 ]]; then
        log_success "Authenticated with Vault"
    else
        log_error "Failed to authenticate with Vault"
        exit 1
    fi
}

# Enable secret engines
enable_secret_engines() {
    log_info "Enabling secret engines..."
    
    # Enable KV v2 secret engine
    if ! vault secrets list | grep -q "secret/"; then
        vault secrets enable -path=secret kv-v2
        log_success "Enabled KV v2 secret engine at secret/"
    else
        log_info "KV v2 secret engine already enabled"
    fi
    
    # Enable database secret engine
    if ! vault secrets list | grep -q "database/"; then
        vault secrets enable database
        log_success "Enabled database secret engine"
    else
        log_info "Database secret engine already enabled"
    fi
    
    # Enable PKI secret engine
    if ! vault secrets list | grep -q "pki/"; then
        vault secrets enable pki
        vault secrets tune -max-lease-ttl=8760h pki
        log_success "Enabled PKI secret engine"
    else
        log_info "PKI secret engine already enabled"
    fi
    
    # Enable transit secret engine
    if ! vault secrets list | grep -q "transit/"; then
        vault secrets enable transit
        log_success "Enabled transit secret engine"
    else
        log_info "Transit secret engine already enabled"
    fi
}

# Configure PKI
configure_pki() {
    log_info "Configuring PKI..."
    
    # Generate root CA
    vault write pki/root/generate/internal \
        common_name="Agar Server Root CA" \
        ttl=8760h
    
    # Configure CA and CRL URLs
    vault write pki/config/urls \
        issuing_certificates="${VAULT_ADDR}/v1/pki/ca" \
        crl_distribution_points="${VAULT_ADDR}/v1/pki/crl"
    
    # Create role for server certificates
    vault write pki/roles/agar-server-tls \
        allowed_domains="agar-server.local,localhost" \
        allow_subdomains=true \
        allow_localhost=true \
        allow_ip_sans=true \
        max_ttl="720h" \
        key_bits=2048
    
    log_success "PKI configured successfully"
}

# Configure database secrets
configure_database() {
    log_info "Configuring database secrets..."
    
    # Configure PostgreSQL connection
    vault write database/config/postgres \
        plugin_name=postgresql-database-plugin \
        connection_url="postgresql://{{username}}:{{password}}@postgres:5432/agar_server?sslmode=require" \
        allowed_roles="agar-server-read,agar-server-write" \
        username="${DB_ADMIN_USERNAME:-postgres}" \
        password="${DB_ADMIN_PASSWORD:-password}"
    
    # Create read-only role
    vault write database/roles/agar-server-read \
        db_name=postgres \
        creation_statements="CREATE ROLE \"{{name}}\" WITH LOGIN PASSWORD '{{password}}' VALID UNTIL '{{expiration}}'; GRANT SELECT ON ALL TABLES IN SCHEMA public TO \"{{name}}\";" \
        default_ttl="1h" \
        max_ttl="24h"
    
    # Create read-write role
    vault write database/roles/agar-server-write \
        db_name=postgres \
        creation_statements="CREATE ROLE \"{{name}}\" WITH LOGIN PASSWORD '{{password}}' VALID UNTIL '{{expiration}}'; GRANT SELECT, INSERT, UPDATE, DELETE ON ALL TABLES IN SCHEMA public TO \"{{name}}\";" \
        default_ttl="1h" \
        max_ttl="24h"
    
    log_success "Database secrets configured successfully"
}

# Configure transit encryption
configure_transit() {
    log_info "Configuring transit encryption..."
    
    # Create encryption key
    vault write -f transit/keys/agar-server-encryption
    
    # Create signing key
    vault write transit/keys/agar-server-signing type=ecdsa-p256
    
    log_success "Transit encryption configured successfully"
}

# Enable auth methods
enable_auth_methods() {
    log_info "Enabling authentication methods..."
    
    # Enable AppRole auth method
    if ! vault auth list | grep -q "approle/"; then
        vault auth enable approle
        log_success "Enabled AppRole auth method"
    else
        log_info "AppRole auth method already enabled"
    fi
    
    # Enable Kubernetes auth method (if in Kubernetes)
    if [[ -f /var/run/secrets/kubernetes.io/serviceaccount/token ]]; then
        if ! vault auth list | grep -q "kubernetes/"; then
            vault auth enable kubernetes
            
            # Configure Kubernetes auth
            vault write auth/kubernetes/config \
                token_reviewer_jwt="$(cat /var/run/secrets/kubernetes.io/serviceaccount/token)" \
                kubernetes_host="https://${KUBERNETES_SERVICE_HOST}:${KUBERNETES_SERVICE_PORT}" \
                kubernetes_ca_cert=@/var/run/secrets/kubernetes.io/serviceaccount/ca.crt
            
            log_success "Enabled and configured Kubernetes auth method"
        else
            log_info "Kubernetes auth method already enabled"
        fi
    fi
}

# Create policies
create_policies() {
    log_info "Creating policies..."
    
    # Create agar-server policy
    cat > agar-server-policy.hcl << EOF
# KV secrets access
path "secret/data/agar-server/*" {
  capabilities = ["create", "read", "update", "delete", "list"]
}

path "secret/metadata/agar-server/*" {
  capabilities = ["list", "read", "delete"]
}

# Database credentials
path "database/creds/agar-server-read" {
  capabilities = ["read"]
}

path "database/creds/agar-server-write" {
  capabilities = ["read"]
}

# PKI certificates
path "pki/issue/agar-server-tls" {
  capabilities = ["create", "update"]
}

# Transit encryption
path "transit/encrypt/agar-server-encryption" {
  capabilities = ["update"]
}

path "transit/decrypt/agar-server-encryption" {
  capabilities = ["update"]
}

path "transit/sign/agar-server-signing" {
  capabilities = ["update"]
}

path "transit/verify/agar-server-signing" {
  capabilities = ["update"]
}

# Token renewal
path "auth/token/renew-self" {
  capabilities = ["update"]
}
EOF

    vault policy write agar-server-policy agar-server-policy.hcl
    log_success "Created agar-server-policy"
    
    # Clean up policy file
    rm agar-server-policy.hcl
}

# Configure AppRole
configure_approle() {
    log_info "Configuring AppRole..."
    
    # Create AppRole
    vault write auth/approle/role/agar-server \
        token_policies="agar-server-policy" \
        token_ttl=1h \
        token_max_ttl=4h \
        bind_secret_id=true
    
    # Get role ID
    ROLE_ID=$(vault read -field=role_id auth/approle/role/agar-server/role-id)
    
    # Generate secret ID
    SECRET_ID=$(vault write -field=secret_id -f auth/approle/role/agar-server/secret-id)
    
    # Save credentials
    cat > vault-approle.json << EOF
{
  "role_id": "$ROLE_ID",
  "secret_id": "$SECRET_ID"
}
EOF
    
    log_success "AppRole configured successfully"
    log_warning "AppRole credentials saved to vault-approle.json"
}

# Configure Kubernetes auth role
configure_kubernetes_auth() {
    if [[ ! -f /var/run/secrets/kubernetes.io/serviceaccount/token ]]; then
        log_info "Not running in Kubernetes, skipping Kubernetes auth configuration"
        return 0
    fi
    
    log_info "Configuring Kubernetes auth role..."
    
    # Create Kubernetes auth role
    vault write auth/kubernetes/role/agar-server \
        bound_service_account_names=agar-server \
        bound_service_account_namespaces=agar-server \
        policies=agar-server-policy \
        ttl=1h
    
    log_success "Kubernetes auth role configured successfully"
}

# Enable audit logging
enable_audit_logging() {
    log_info "Enabling audit logging..."
    
    # Enable file audit backend
    if ! vault audit list | grep -q "file/"; then
        vault audit enable file file_path=/vault/logs/audit.log
        log_success "Enabled file audit logging"
    else
        log_info "File audit logging already enabled"
    fi
}

# Store initial secrets
store_initial_secrets() {
    log_info "Storing initial secrets..."
    
    # Store database configuration
    vault kv put secret/agar-server/database \
        host="postgres" \
        port="5432" \
        database="agar_server" \
        ssl_mode="require"
    
    # Store Redis configuration
    vault kv put secret/agar-server/redis \
        host="redis" \
        port="6379" \
        database="0"
    
    # Store monitoring configuration
    vault kv put secret/agar-server/monitoring \
        prometheus_url="http://prometheus:9090" \
        grafana_url="http://grafana:3000"
    
    log_success "Initial secrets stored successfully"
}

# Main setup function
main() {
    log_info "Starting Vault setup for Agar Server..."
    
    check_vault_availability
    initialize_vault
    unseal_vault
    authenticate_vault
    enable_secret_engines
    configure_pki
    configure_database
    configure_transit
    enable_auth_methods
    create_policies
    configure_approle
    configure_kubernetes_auth
    enable_audit_logging
    store_initial_secrets
    
    log_success "Vault setup completed successfully!"
    log_info "Next steps:"
    log_info "1. Securely store vault-init.json (contains unseal keys and root token)"
    log_info "2. Securely store vault-approle.json (contains AppRole credentials)"
    log_info "3. Configure your application to use Vault for secrets"
    log_info "4. Set up secret rotation schedules"
    log_info "5. Configure monitoring and alerting for Vault"
}

# Run main function
main "$@"