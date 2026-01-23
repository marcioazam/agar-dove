# Development Certificate Generation Script (PowerShell)
# Generates self-signed certificates for local development
# WARNING: DO NOT use these certificates in production!

param(
    [int]$DaysValid = 365,
    [string]$CommonName = "localhost"
)

$ErrorActionPreference = "Stop"

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$CertsDir = Join-Path $ScriptDir "..\certs"

Write-Host "==========================================" -ForegroundColor Cyan
Write-Host "Agar-lite Development Certificate Generator" -ForegroundColor Cyan
Write-Host "==========================================" -ForegroundColor Cyan
Write-Host ""

# Create certs directory if it doesn't exist
if (-not (Test-Path $CertsDir)) {
    New-Item -ItemType Directory -Path $CertsDir | Out-Null
}

# Configuration
$CertFile = Join-Path $CertsDir "dev-cert.pem"
$KeyFile = Join-Path $CertsDir "dev-key.pem"
$PfxFile = Join-Path $CertsDir "dev-cert.pfx"

Write-Host "Certificate configuration:"
Write-Host "  Output directory: $CertsDir"
Write-Host "  Certificate file: $CertFile"
Write-Host "  Private key file: $KeyFile"
Write-Host "  Validity: $DaysValid days"
Write-Host "  Common Name: $CommonName"
Write-Host ""

# Check if files already exist
if ((Test-Path $CertFile) -or (Test-Path $KeyFile)) {
    Write-Host "WARNING: Certificate files already exist!" -ForegroundColor Yellow
    Write-Host "  $CertFile"
    Write-Host "  $KeyFile"
    Write-Host ""
    $response = Read-Host "Do you want to overwrite them? (yes/no)"
    if ($response -ne "yes") {
        Write-Host "Aborted." -ForegroundColor Yellow
        exit 0
    }
    Write-Host "Overwriting existing certificates..."
}

# Check if OpenSSL is available
$opensslPath = Get-Command openssl -ErrorAction SilentlyContinue

if ($opensslPath) {
    Write-Host "Using OpenSSL to generate certificates..." -ForegroundColor Green

    # Generate private key (2048-bit RSA)
    Write-Host "Generating private key (2048-bit RSA)..."
    & openssl genrsa -out $KeyFile 2048

    # Generate self-signed certificate
    Write-Host "Generating self-signed certificate..."
    & openssl req -new -x509 `
        -key $KeyFile `
        -out $CertFile `
        -days $DaysValid `
        -subj "/C=US/ST=Development/L=Local/O=Agar-lite Dev/OU=Game Server/CN=$CommonName"

    Write-Host ""
    Write-Host "Certificates generated successfully!" -ForegroundColor Green

} else {
    Write-Host "OpenSSL not found. Using .NET certificate generation..." -ForegroundColor Yellow

    # Create self-signed certificate using .NET
    $cert = New-SelfSignedCertificate `
        -DnsName $CommonName `
        -CertStoreLocation "Cert:\CurrentUser\My" `
        -NotAfter (Get-Date).AddDays($DaysValid) `
        -KeyAlgorithm RSA `
        -KeyLength 2048 `
        -HashAlgorithm SHA256 `
        -KeyExportPolicy Exportable `
        -KeyUsage DigitalSignature, KeyEncipherment `
        -TextExtension @("2.5.29.37={text}1.3.6.1.5.5.7.3.1")

    # Export to PFX
    $password = ConvertTo-SecureString -String "development" -Force -AsPlainText
    Export-PfxCertificate -Cert $cert -FilePath $PfxFile -Password $password | Out-Null

    # Convert PFX to PEM using .NET (if OpenSSL not available)
    # Note: This requires manual conversion or OpenSSL
    Write-Host ""
    Write-Host "Certificate created in Windows Certificate Store and exported to PFX." -ForegroundColor Yellow
    Write-Host "PFX file: $PfxFile"
    Write-Host ""
    Write-Host "To convert to PEM format (required for server), install OpenSSL and run:" -ForegroundColor Yellow
    Write-Host "  openssl pkcs12 -in $PfxFile -out $CertFile -nokeys -clcerts -passin pass:development"
    Write-Host "  openssl pkcs12 -in $PfxFile -out $KeyFile -nocerts -nodes -passin pass:development"
    Write-Host ""

    # Remove certificate from store (cleanup)
    Remove-Item -Path "Cert:\CurrentUser\My\$($cert.Thumbprint)" -Force
}

Write-Host ""
Write-Host "==========================================" -ForegroundColor Cyan
Write-Host "Setup Complete" -ForegroundColor Cyan
Write-Host "==========================================" -ForegroundColor Cyan
Write-Host ""

if (Test-Path $CertFile) {
    Write-Host "Files created:" -ForegroundColor Green
    Write-Host "  Certificate: $CertFile"
    Write-Host "  Private Key: $KeyFile"
    Write-Host ""

    Write-Host "To use these certificates:"
    Write-Host "1. Update config/server.json:"
    Write-Host "   `"certificate_file`": `"$CertFile`""
    Write-Host "   `"private_key_file`": `"$KeyFile`""
    Write-Host ""
    Write-Host "2. Start the server:"
    Write-Host "   .\agar-server.exe --config config\server.json"
    Write-Host ""
}

Write-Host "WARNING: These are self-signed certificates for DEVELOPMENT ONLY!" -ForegroundColor Red
Write-Host "         Do NOT use in production. Get certificates from a CA like Let's Encrypt." -ForegroundColor Red
Write-Host ""
