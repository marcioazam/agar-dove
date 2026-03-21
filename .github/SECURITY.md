# Security Policy

## Supported Versions

We actively support security updates for the following versions:

| Version | Supported          |
| ------- | ------------------ |
| 1.0.x   | :white_check_mark: |
| < 1.0   | :x:                |

## Reporting a Vulnerability

We take security vulnerabilities seriously. If you discover a security vulnerability in the Agar-lite game server, please report it responsibly.

### How to Report

1. **DO NOT** create a public GitHub issue for security vulnerabilities
2. Send an email to security@agar-lite.dev with:
   - A clear description of the vulnerability
   - Steps to reproduce the issue
   - Potential impact assessment
   - Any suggested fixes (if available)

### What to Expect

- **Acknowledgment**: We will acknowledge receipt within 24 hours
- **Initial Assessment**: We will provide an initial assessment within 72 hours
- **Regular Updates**: We will provide updates every 7 days until resolution
- **Resolution Timeline**: We aim to resolve critical vulnerabilities within 30 days

### Vulnerability Severity Levels

- **Critical**: Remote code execution, privilege escalation, data breach
- **High**: Authentication bypass, significant data exposure
- **Medium**: Cross-site scripting, information disclosure
- **Low**: Minor information leaks, non-exploitable issues

### Security Measures

Our security practices include:

- **Automated Security Scanning**: Every commit is scanned for vulnerabilities
- **Static Analysis**: Code is analyzed with multiple SAST tools
- **Dependency Scanning**: All dependencies are monitored for known vulnerabilities
- **Container Security**: Docker images are scanned for vulnerabilities
- **Penetration Testing**: Regular security assessments by third parties

### Responsible Disclosure

We follow responsible disclosure practices:

1. We will work with you to understand and validate the vulnerability
2. We will develop and test a fix
3. We will coordinate the disclosure timeline with you
4. We will credit you in our security advisory (if desired)

### Bug Bounty

While we don't currently have a formal bug bounty program, we recognize and appreciate security researchers who help improve our security posture.

## Security Best Practices for Contributors

### Code Security

- Never commit secrets, API keys, or credentials
- Use parameterized queries for all database operations
- Validate all input data (allowlist approach)
- Implement proper error handling without information leakage
- Use secure coding practices for C++

### Infrastructure Security

- All communications must use TLS 1.3+
- Implement proper authentication and authorization
- Use principle of least privilege
- Enable comprehensive logging and monitoring
- Regular security updates and patches

### Development Security

- Use secure development environments
- Enable two-factor authentication on all accounts
- Keep development tools and dependencies updated
- Follow secure coding guidelines
- Participate in security training

## Security Architecture

### Network Security

- TLS 1.3 encryption for all client-server communication
- Network segmentation and firewall rules
- DDoS protection and rate limiting
- Secure WebSocket connections

### Application Security

- Input validation and sanitization
- Output encoding and escaping
- SQL injection prevention
- Cross-site scripting (XSS) protection
- Authentication and session management

### Infrastructure Security

- Container security hardening
- Kubernetes security policies
- Secrets management with HashiCorp Vault
- Regular security scanning and updates
- Incident response procedures

## Compliance

We maintain compliance with:

- OWASP Top 10 2025
- CWE Top 25 Most Dangerous Software Weaknesses
- SOC 2 Type II controls
- ISO 27001 security standards

## Contact

For security-related questions or concerns:
- Email: security@agar-lite.dev
- PGP Key: [Available on request]

For general questions:
- Email: support@agar-lite.dev
- GitHub Issues: For non-security related bugs and features