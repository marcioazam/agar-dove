#!/bin/bash

# Certificate Validation Script
# Validates TLS certificates for the Agar-lite server
# Checks: existence, validity, expiry, key pair matching

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Default paths
CERT_FILE="${1:-certs/dev-cert.pem}"
KEY_FILE="${2:-certs/dev-key.pem}"

echo "=========================================="
echo "Agar-lite Certificate Validator"
echo "=========================================="
echo ""
echo "Validating certificates:"
echo "  Certificate: ${CERT_FILE}"
echo "  Private Key: ${KEY_FILE}"
echo ""

# Color codes
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

ERRORS=0
WARNINGS=0

# Function to print error
print_error() {
    echo -e "${RED}✗ ERROR: $1${NC}"
    ((ERRORS++))
}

# Function to print warning
print_warning() {
    echo -e "${YELLOW}⚠ WARNING: $1${NC}"
    ((WARNINGS++))
}

# Function to print success
print_success() {
    echo -e "${GREEN}✓ $1${NC}"
}

echo "Running validation checks..."
echo ""

# Check 1: Certificate file exists
echo "1. Checking certificate file existence..."
if [ ! -f "${CERT_FILE}" ]; then
    print_error "Certificate file not found: ${CERT_FILE}"
else
    print_success "Certificate file exists"
fi

# Check 2: Private key file exists
echo ""
echo "2. Checking private key file existence..."
if [ ! -f "${KEY_FILE}" ]; then
    print_error "Private key file not found: ${KEY_FILE}"
else
    print_success "Private key file exists"
fi

# Exit early if files don't exist
if [ $ERRORS -gt 0 ]; then
    echo ""
    echo -e "${RED}Cannot continue validation - required files missing${NC}"
    exit 1
fi

# Check 3: Certificate format
echo ""
echo "3. Validating certificate format..."
if openssl x509 -in "${CERT_FILE}" -noout -text &>/dev/null; then
    print_success "Certificate format is valid (PEM)"
else
    print_error "Certificate format is invalid or corrupted"
fi

# Check 4: Private key format
echo ""
echo "4. Validating private key format..."
if openssl rsa -in "${KEY_FILE}" -check -noout &>/dev/null; then
    print_success "Private key format is valid (RSA PEM)"
elif openssl ec -in "${KEY_FILE}" -check -noout &>/dev/null; then
    print_success "Private key format is valid (EC PEM)"
else
    print_error "Private key format is invalid or corrupted"
fi

# Check 5: Certificate and key match
echo ""
echo "5. Verifying certificate and key pair match..."
CERT_MODULUS=$(openssl x509 -in "${CERT_FILE}" -noout -modulus 2>/dev/null | openssl md5)
KEY_MODULUS=$(openssl rsa -in "${KEY_FILE}" -noout -modulus 2>/dev/null | openssl md5)

if [ "${CERT_MODULUS}" == "${KEY_MODULUS}" ]; then
    print_success "Certificate and private key match"
else
    print_error "Certificate and private key DO NOT match"
fi

# Check 6: Certificate expiry
echo ""
echo "6. Checking certificate expiry..."
EXPIRY_DATE=$(openssl x509 -in "${CERT_FILE}" -noout -enddate | cut -d= -f2)
EXPIRY_EPOCH=$(date -d "${EXPIRY_DATE}" +%s 2>/dev/null || date -j -f "%b %d %T %Y %Z" "${EXPIRY_DATE}" +%s 2>/dev/null)
NOW_EPOCH=$(date +%s)
DAYS_REMAINING=$(( (EXPIRY_EPOCH - NOW_EPOCH) / 86400 ))

if [ $DAYS_REMAINING -lt 0 ]; then
    print_error "Certificate has EXPIRED ${DAYS_REMAINING#-} days ago"
elif [ $DAYS_REMAINING -lt 7 ]; then
    print_warning "Certificate expires in ${DAYS_REMAINING} days (${EXPIRY_DATE})"
elif [ $DAYS_REMAINING -lt 30 ]; then
    print_warning "Certificate expires in ${DAYS_REMAINING} days (${EXPIRY_DATE})"
else
    print_success "Certificate is valid for ${DAYS_REMAINING} days (expires: ${EXPIRY_DATE})"
fi

# Check 7: Certificate subject and issuer
echo ""
echo "7. Extracting certificate information..."
SUBJECT=$(openssl x509 -in "${CERT_FILE}" -noout -subject | sed 's/subject=//')
ISSUER=$(openssl x509 -in "${CERT_FILE}" -noout -issuer | sed 's/issuer=//')

echo "  Subject: ${SUBJECT}"
echo "  Issuer:  ${ISSUER}"

if [ "${SUBJECT}" == "${ISSUER}" ]; then
    print_warning "Certificate is self-signed (OK for development, NOT for production)"
else
    print_success "Certificate is signed by a CA"
fi

# Check 8: Key strength
echo ""
echo "8. Checking key strength..."
KEY_BITS=$(openssl rsa -in "${KEY_FILE}" -text -noout 2>/dev/null | grep "Private-Key:" | grep -oP '\d+' || echo "0")

if [ "${KEY_BITS}" -lt 2048 ]; then
    print_error "Private key is too weak (${KEY_BITS} bits). Minimum: 2048 bits"
elif [ "${KEY_BITS}" -eq 2048 ]; then
    print_warning "Private key is 2048 bits (minimum secure). Consider 4096 bits for production"
else
    print_success "Private key is ${KEY_BITS} bits (strong)"
fi

# Check 9: File permissions (Unix only)
echo ""
echo "9. Checking file permissions..."
if [[ "$OSTYPE" != "msys"* ]] && [[ "$OSTYPE" != "win32"* ]]; then
    KEY_PERMS=$(stat -c %a "${KEY_FILE}" 2>/dev/null || stat -f %A "${KEY_FILE}" 2>/dev/null)

    if [ "${KEY_PERMS}" == "600" ] || [ "${KEY_PERMS}" == "400" ]; then
        print_success "Private key permissions are secure (${KEY_PERMS})"
    else
        print_warning "Private key permissions are too open (${KEY_PERMS}). Should be 600 or 400"
        echo "  Fix with: chmod 600 ${KEY_FILE}"
    fi
else
    echo "  Skipping permission check (Windows)"
fi

# Check 10: Certificate purpose
echo ""
echo "10. Checking certificate purpose..."
if openssl x509 -in "${CERT_FILE}" -noout -text | grep -q "TLS Web Server Authentication"; then
    print_success "Certificate is valid for TLS server authentication"
else
    print_warning "Certificate may not be configured for TLS server authentication"
fi

# Summary
echo ""
echo "=========================================="
echo "Validation Summary"
echo "=========================================="

if [ $ERRORS -eq 0 ] && [ $WARNINGS -eq 0 ]; then
    echo -e "${GREEN}✓ All checks passed!${NC}"
    echo "The certificate is ready for use."
    exit 0
elif [ $ERRORS -eq 0 ]; then
    echo -e "${YELLOW}⚠ ${WARNINGS} warning(s) found${NC}"
    echo "The certificate may work but has potential issues."
    exit 0
else
    echo -e "${RED}✗ ${ERRORS} error(s) found, ${WARNINGS} warning(s)${NC}"
    echo "The certificate has critical issues and may not work."
    exit 1
fi
