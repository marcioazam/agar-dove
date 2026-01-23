#!/bin/bash

# Development Certificate Generation Script
# Generates self-signed certificates for local development
# WARNING: DO NOT use these certificates in production!

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CERTS_DIR="${SCRIPT_DIR}/../certs"

echo "=========================================="
echo "Agar-lite Development Certificate Generator"
echo "=========================================="
echo ""

# Create certs directory if it doesn't exist
mkdir -p "${CERTS_DIR}"

# Configuration
CERT_FILE="${CERTS_DIR}/dev-cert.pem"
KEY_FILE="${CERTS_DIR}/dev-key.pem"
DAYS_VALID=365
COUNTRY="US"
STATE="Development"
LOCALITY="Local"
ORGANIZATION="Agar-lite Dev"
ORGANIZATIONAL_UNIT="Game Server"
COMMON_NAME="localhost"

echo "Certificate configuration:"
echo "  Output directory: ${CERTS_DIR}"
echo "  Certificate file: ${CERT_FILE}"
echo "  Private key file: ${KEY_FILE}"
echo "  Validity: ${DAYS_VALID} days"
echo "  Common Name: ${COMMON_NAME}"
echo ""

# Check if files already exist
if [ -f "${CERT_FILE}" ] || [ -f "${KEY_FILE}" ]; then
    echo "WARNING: Certificate files already exist!"
    echo "  ${CERT_FILE}"
    echo "  ${KEY_FILE}"
    echo ""
    read -p "Do you want to overwrite them? (yes/no): " -r
    echo ""
    if [[ ! $REPLY =~ ^[Yy]es$ ]]; then
        echo "Aborted."
        exit 0
    fi
    echo "Overwriting existing certificates..."
fi

# Generate private key (2048-bit RSA)
echo "Generating private key (2048-bit RSA)..."
openssl genrsa -out "${KEY_FILE}" 2048

# Set restrictive permissions on private key
chmod 600 "${KEY_FILE}"

# Generate self-signed certificate
echo "Generating self-signed certificate..."
openssl req -new -x509 \
    -key "${KEY_FILE}" \
    -out "${CERT_FILE}" \
    -days ${DAYS_VALID} \
    -subj "/C=${COUNTRY}/ST=${STATE}/L=${LOCALITY}/O=${ORGANIZATION}/OU=${ORGANIZATIONAL_UNIT}/CN=${COMMON_NAME}"

# Set permissions on certificate
chmod 644 "${CERT_FILE}"

echo ""
echo "=========================================="
echo "Certificates generated successfully!"
echo "=========================================="
echo ""
echo "Certificate information:"
openssl x509 -in "${CERT_FILE}" -noout -text | grep -A 2 "Validity"
echo ""
openssl x509 -in "${CERT_FILE}" -noout -text | grep "Subject:"
echo ""

echo "Files created:"
echo "  Certificate: ${CERT_FILE}"
echo "  Private Key: ${KEY_FILE} (permissions: 600)"
echo ""

echo "To use these certificates:"
echo "1. Update config/server.json:"
echo "   \"certificate_file\": \"${CERT_FILE}\""
echo "   \"private_key_file\": \"${KEY_FILE}\""
echo ""
echo "2. Start the server:"
echo "   ./agar-server --config config/server.json"
echo ""

echo "WARNING: These are self-signed certificates for DEVELOPMENT ONLY!"
echo "         Do NOT use in production. Get certificates from a CA like Let's Encrypt."
echo ""
