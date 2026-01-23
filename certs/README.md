# TLS Certificates for Agar-lite Server

This directory contains TLS/SSL certificates for secure server communication.

## Development Certificates

For local development, you can generate self-signed certificates using the provided scripts:

### Linux/macOS

```bash
cd scripts
./generate-dev-certs.sh
```

### Windows (PowerShell)

```powershell
cd scripts
.\generate-dev-certs.ps1
```

This will create:
- `dev-cert.pem` - Self-signed certificate
- `dev-key.pem` - Private key (RSA 2048-bit)

**⚠️ WARNING**: Self-signed certificates are for **DEVELOPMENT ONLY**. Do NOT use in production!

## Production Certificates

For production deployments, obtain certificates from a trusted Certificate Authority (CA):

### Option 1: Let's Encrypt (Recommended - Free)

Let's Encrypt provides free TLS certificates with automatic renewal:

```bash
# Install certbot
sudo apt-get install certbot

# Obtain certificate (standalone mode)
sudo certbot certonly --standalone -d yourdomain.com

# Certificates will be in /etc/letsencrypt/live/yourdomain.com/
# Copy them to this directory:
sudo cp /etc/letsencrypt/live/yourdomain.com/fullchain.pem ./prod-cert.pem
sudo cp /etc/letsencrypt/live/yourdomain.com/privkey.pem ./prod-key.pem
sudo chmod 644 prod-cert.pem
sudo chmod 600 prod-key.pem
```

### Option 2: Commercial CA

Purchase certificates from commercial CAs like:
- DigiCert
- GlobalSign
- Comodo
- GoDaddy

Follow the CA's instructions to generate a Certificate Signing Request (CSR) and obtain certificates.

## Certificate Validation

Validate your certificates before using them:

```bash
cd scripts
./validate-certs.sh ../certs/dev-cert.pem ../certs/dev-key.pem
```

This checks:
- File existence and format
- Certificate and key match
- Expiry date (warns if < 30 days)
- Key strength (minimum 2048 bits)
- File permissions (Unix/Linux)
- Certificate purpose

## Certificate Configuration

Update `config/server.json` with your certificate paths:

```json
{
  "security": {
    "tls": {
      "enabled": true,
      "certificate_file": "certs/prod-cert.pem",
      "private_key_file": "certs/prod-key.pem",
      "min_version": "TLS_1_2",
      "cipher_suites": [
        "TLS_AES_256_GCM_SHA384",
        "TLS_CHACHA20_POLY1305_SHA256",
        "ECDHE-RSA-AES256-GCM-SHA384"
      ]
    }
  }
}
```

## File Organization

```
certs/
├── README.md                 # This file
├── dev-cert.pem             # Development certificate (self-signed)
├── dev-key.pem              # Development private key
├── prod-cert.pem            # Production certificate (from CA)
├── prod-key.pem             # Production private key
└── ca-bundle.pem            # CA certificate chain (optional)
```

## Security Best Practices

### File Permissions

Private keys must have restrictive permissions:

```bash
# Linux/macOS
chmod 600 *.pem

# Windows
icacls prod-key.pem /inheritance:r /grant:r "%USERNAME%:R"
```

### Certificate Renewal

Production certificates expire (typically 90 days for Let's Encrypt, 1-2 years for commercial CAs).

Set up automatic renewal:

```bash
# Let's Encrypt automatic renewal
sudo certbot renew --dry-run  # Test renewal
sudo crontab -e  # Add renewal cron job

# Add this line to renew twice daily:
0 0,12 * * * certbot renew --post-hook "systemctl restart agar-server"
```

### Certificate Monitoring

Monitor certificate expiry:

```bash
# Check expiry
openssl x509 -in prod-cert.pem -noout -enddate

# Check days remaining
openssl x509 -in prod-cert.pem -noout -checkend 604800  # 7 days
```

The server will log warnings when certificates are expiring soon (default: 7 days).

## Troubleshooting

### Certificate and Key Don't Match

```bash
# Verify certificate
openssl x509 -in cert.pem -noout -modulus | openssl md5

# Verify key
openssl rsa -in key.pem -noout -modulus | openssl md5

# These hashes should match
```

### Permission Denied Errors

```bash
# Fix file ownership
sudo chown agar-server:agar-server *.pem

# Fix permissions
sudo chmod 600 *-key.pem
sudo chmod 644 *-cert.pem
```

### Client Certificate Verification Errors

```bash
# Test TLS connection
openssl s_client -connect localhost:8080 -showcerts

# Check cipher suites
openssl s_client -connect localhost:8080 -cipher HIGH
```

## Additional Resources

- [Let's Encrypt Documentation](https://letsencrypt.org/docs/)
- [OpenSSL Documentation](https://www.openssl.org/docs/)
- [Mozilla SSL Configuration Generator](https://ssl-config.mozilla.org/)
- [SSL Labs Server Test](https://www.ssllabs.com/ssltest/)
