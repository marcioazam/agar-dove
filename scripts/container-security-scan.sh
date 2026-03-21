#!/bin/bash

# Container Security Scanning Script for Agar Server
# Performs comprehensive security scanning of container images

set -euo pipefail

# Configuration
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="${SCRIPT_DIR}/.."
IMAGE_NAME="${IMAGE_NAME:-agar-server}"
IMAGE_TAG="${IMAGE_TAG:-latest}"
FULL_IMAGE_NAME="${IMAGE_NAME}:${IMAGE_TAG}"

# Security scanning tools
TRIVY_ENABLED="${TRIVY_ENABLED:-true}"
GRYPE_ENABLED="${GRYPE_ENABLED:-true}"
DOCKER_BENCH_ENABLED="${DOCKER_BENCH_ENABLED:-true}"
HADOLINT_ENABLED="${HADOLINT_ENABLED:-true}"

# Output configuration
OUTPUT_DIR="${PROJECT_ROOT}/security-reports"
TIMESTAMP=$(date +"%Y%m%d_%H%M%S")
REPORT_PREFIX="${OUTPUT_DIR}/security_scan_${TIMESTAMP}"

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

# Create output directory
setup_output_directory() {
    log_info "Setting up output directory..."
    mkdir -p "${OUTPUT_DIR}"
    log_success "Output directory created: ${OUTPUT_DIR}"
}

# Check if required tools are installed
check_dependencies() {
    log_info "Checking security scanning dependencies..."
    
    local missing_tools=()
    
    if [[ "${TRIVY_ENABLED}" == "true" ]] && ! command -v trivy &> /dev/null; then
        missing_tools+=("trivy")
    fi
    
    if [[ "${GRYPE_ENABLED}" == "true" ]] && ! command -v grype &> /dev/null; then
        missing_tools+=("grype")
    fi
    
    if [[ "${HADOLINT_ENABLED}" == "true" ]] && ! command -v hadolint &> /dev/null; then
        missing_tools+=("hadolint")
    fi
    
    if [[ "${DOCKER_BENCH_ENABLED}" == "true" ]] && ! command -v docker &> /dev/null; then
        missing_tools+=("docker")
    fi
    
    if [[ ${#missing_tools[@]} -gt 0 ]]; then
        log_error "Missing required tools: ${missing_tools[*]}"
        log_info "Please install missing tools or disable them in configuration"
        exit 1
    fi
    
    log_success "All required security tools are available"
}

# Scan with Trivy
run_trivy_scan() {
    if [[ "${TRIVY_ENABLED}" != "true" ]]; then
        log_info "Trivy scanning disabled"
        return 0
    fi
    
    log_info "Running Trivy vulnerability scan..."
    
    local trivy_report="${REPORT_PREFIX}_trivy.json"
    local trivy_summary="${REPORT_PREFIX}_trivy_summary.txt"
    
    # Comprehensive Trivy scan
    trivy image \
        --format json \
        --output "${trivy_report}" \
        --severity HIGH,CRITICAL \
        --ignore-unfixed \
        "${FULL_IMAGE_NAME}"
    
    # Generate human-readable summary
    trivy image \
        --format table \
        --output "${trivy_summary}" \
        --severity HIGH,CRITICAL \
        --ignore-unfixed \
        "${FULL_IMAGE_NAME}"
    
    # Check for critical vulnerabilities
    local critical_count=$(jq '[.Results[]?.Vulnerabilities[]? | select(.Severity == "CRITICAL")] | length' "${trivy_report}")
    local high_count=$(jq '[.Results[]?.Vulnerabilities[]? | select(.Severity == "HIGH")] | length' "${trivy_report}")
    
    log_info "Trivy scan results:"
    log_info "  Critical vulnerabilities: ${critical_count}"
    log_info "  High vulnerabilities: ${high_count}"
    
    if [[ ${critical_count} -gt 0 ]]; then
        log_error "Critical vulnerabilities found! Review ${trivy_report}"
        return 1
    elif [[ ${high_count} -gt 5 ]]; then
        log_warning "High number of high-severity vulnerabilities found"
        return 1
    fi
    
    log_success "Trivy scan completed successfully"
    return 0
}

# Scan with Grype
run_grype_scan() {
    if [[ "${GRYPE_ENABLED}" != "true" ]]; then
        log_info "Grype scanning disabled"
        return 0
    fi
    
    log_info "Running Grype vulnerability scan..."
    
    local grype_report="${REPORT_PREFIX}_grype.json"
    local grype_summary="${REPORT_PREFIX}_grype_summary.txt"
    
    # Run Grype scan
    grype "${FULL_IMAGE_NAME}" \
        -o json \
        --file "${grype_report}"
    
    # Generate summary
    grype "${FULL_IMAGE_NAME}" \
        -o table \
        --file "${grype_summary}"
    
    # Check results
    local critical_count=$(jq '[.matches[] | select(.vulnerability.severity == "Critical")] | length' "${grype_report}")
    local high_count=$(jq '[.matches[] | select(.vulnerability.severity == "High")] | length' "${grype_report}")
    
    log_info "Grype scan results:"
    log_info "  Critical vulnerabilities: ${critical_count}"
    log_info "  High vulnerabilities: ${high_count}"
    
    if [[ ${critical_count} -gt 0 ]]; then
        log_error "Critical vulnerabilities found! Review ${grype_report}"
        return 1
    fi
    
    log_success "Grype scan completed successfully"
    return 0
}

# Dockerfile security analysis with Hadolint
run_hadolint_scan() {
    if [[ "${HADOLINT_ENABLED}" != "true" ]]; then
        log_info "Hadolint scanning disabled"
        return 0
    fi
    
    log_info "Running Hadolint Dockerfile analysis..."
    
    local dockerfile_path="${PROJECT_ROOT}/Dockerfile"
    local hadolint_report="${REPORT_PREFIX}_hadolint.json"
    
    if [[ ! -f "${dockerfile_path}" ]]; then
        log_warning "Dockerfile not found at ${dockerfile_path}"
        return 0
    fi
    
    # Run Hadolint
    hadolint "${dockerfile_path}" \
        --format json \
        --no-fail > "${hadolint_report}" || true
    
    # Check for errors and warnings
    local error_count=$(jq '[.[] | select(.level == "error")] | length' "${hadolint_report}")
    local warning_count=$(jq '[.[] | select(.level == "warning")] | length' "${hadolint_report}")
    
    log_info "Hadolint analysis results:"
    log_info "  Errors: ${error_count}"
    log_info "  Warnings: ${warning_count}"
    
    if [[ ${error_count} -gt 0 ]]; then
        log_error "Dockerfile security errors found! Review ${hadolint_report}"
        return 1
    fi
    
    log_success "Hadolint analysis completed successfully"
    return 0
}

# Docker Bench Security
run_docker_bench() {
    if [[ "${DOCKER_BENCH_ENABLED}" != "true" ]]; then
        log_info "Docker Bench Security disabled"
        return 0
    fi
    
    log_info "Running Docker Bench Security..."
    
    local bench_report="${REPORT_PREFIX}_docker_bench.log"
    
    # Clone Docker Bench Security if not exists
    local bench_dir="/tmp/docker-bench-security"
    if [[ ! -d "${bench_dir}" ]]; then
        git clone https://github.com/docker/docker-bench-security.git "${bench_dir}"
    fi
    
    # Run Docker Bench Security
    cd "${bench_dir}"
    ./docker-bench-security.sh > "${bench_report}" 2>&1 || true
    
    # Parse results
    local warnings=$(grep -c "WARN" "${bench_report}" || echo "0")
    local info=$(grep -c "INFO" "${bench_report}" || echo "0")
    local pass=$(grep -c "PASS" "${bench_report}" || echo "0")
    
    log_info "Docker Bench Security results:"
    log_info "  Warnings: ${warnings}"
    log_info "  Info: ${info}"
    log_info "  Pass: ${pass}"
    
    if [[ ${warnings} -gt 10 ]]; then
        log_warning "High number of Docker security warnings found"
    fi
    
    log_success "Docker Bench Security completed"
    return 0
}

# Container runtime security check
check_container_runtime_security() {
    log_info "Checking container runtime security..."
    
    local runtime_report="${REPORT_PREFIX}_runtime_security.txt"
    
    {
        echo "=== Container Runtime Security Check ==="
        echo "Timestamp: $(date)"
        echo ""
        
        # Check if container runs as non-root
        echo "=== User Security ==="
        docker run --rm "${FULL_IMAGE_NAME}" id || echo "Failed to check user"
        echo ""
        
        # Check filesystem permissions
        echo "=== Filesystem Security ==="
        docker run --rm "${FULL_IMAGE_NAME}" ls -la / || echo "Failed to check filesystem"
        echo ""
        
        # Check for sensitive files
        echo "=== Sensitive Files Check ==="
        docker run --rm "${FULL_IMAGE_NAME}" find / -name "*.key" -o -name "*.pem" -o -name "*.crt" 2>/dev/null || echo "No sensitive files found"
        echo ""
        
        # Check network configuration
        echo "=== Network Configuration ==="
        docker run --rm "${FULL_IMAGE_NAME}" netstat -tuln 2>/dev/null || echo "Failed to check network"
        echo ""
        
        # Check environment variables
        echo "=== Environment Variables ==="
        docker run --rm "${FULL_IMAGE_NAME}" env | grep -v -E "(PASSWORD|SECRET|KEY|TOKEN)" || echo "No sensitive env vars exposed"
        
    } > "${runtime_report}"
    
    log_success "Container runtime security check completed"
}

# Generate comprehensive security report
generate_security_report() {
    log_info "Generating comprehensive security report..."
    
    local final_report="${REPORT_PREFIX}_comprehensive_report.md"
    
    {
        echo "# Container Security Scan Report"
        echo ""
        echo "**Image:** ${FULL_IMAGE_NAME}"
        echo "**Scan Date:** $(date)"
        echo "**Generated by:** Agar Server Security Scanner"
        echo ""
        
        echo "## Executive Summary"
        echo ""
        
        # Trivy summary
        if [[ -f "${REPORT_PREFIX}_trivy.json" ]]; then
            local trivy_critical=$(jq '[.Results[]?.Vulnerabilities[]? | select(.Severity == "CRITICAL")] | length' "${REPORT_PREFIX}_trivy.json")
            local trivy_high=$(jq '[.Results[]?.Vulnerabilities[]? | select(.Severity == "HIGH")] | length' "${REPORT_PREFIX}_trivy.json")
            echo "- **Trivy Scan:** ${trivy_critical} Critical, ${trivy_high} High vulnerabilities"
        fi
        
        # Grype summary
        if [[ -f "${REPORT_PREFIX}_grype.json" ]]; then
            local grype_critical=$(jq '[.matches[] | select(.vulnerability.severity == "Critical")] | length' "${REPORT_PREFIX}_grype.json")
            local grype_high=$(jq '[.matches[] | select(.vulnerability.severity == "High")] | length' "${REPORT_PREFIX}_grype.json")
            echo "- **Grype Scan:** ${grype_critical} Critical, ${grype_high} High vulnerabilities"
        fi
        
        # Hadolint summary
        if [[ -f "${REPORT_PREFIX}_hadolint.json" ]]; then
            local hadolint_errors=$(jq '[.[] | select(.level == "error")] | length' "${REPORT_PREFIX}_hadolint.json")
            local hadolint_warnings=$(jq '[.[] | select(.level == "warning")] | length' "${REPORT_PREFIX}_hadolint.json")
            echo "- **Hadolint Analysis:** ${hadolint_errors} Errors, ${hadolint_warnings} Warnings"
        fi
        
        echo ""
        echo "## Detailed Reports"
        echo ""
        echo "Individual scan reports are available in the following files:"
        echo ""
        
        for report_file in "${REPORT_PREFIX}"_*; do
            if [[ -f "${report_file}" ]]; then
                echo "- $(basename "${report_file}")"
            fi
        done
        
        echo ""
        echo "## Recommendations"
        echo ""
        echo "1. Review and remediate all critical and high-severity vulnerabilities"
        echo "2. Update base images to latest secure versions"
        echo "3. Implement container runtime security policies"
        echo "4. Enable container image signing and verification"
        echo "5. Regular security scanning in CI/CD pipeline"
        echo "6. Monitor container runtime for anomalous behavior"
        
    } > "${final_report}"
    
    log_success "Comprehensive security report generated: ${final_report}"
}

# Main execution function
main() {
    log_info "Starting container security scan for ${FULL_IMAGE_NAME}..."
    
    setup_output_directory
    check_dependencies
    
    local scan_results=0
    
    # Run all enabled scans
    run_trivy_scan || ((scan_results++))
    run_grype_scan || ((scan_results++))
    run_hadolint_scan || ((scan_results++))
    run_docker_bench || ((scan_results++))
    check_container_runtime_security
    
    # Generate final report
    generate_security_report
    
    # Summary
    if [[ ${scan_results} -eq 0 ]]; then
        log_success "All security scans passed successfully!"
        log_info "Security reports available in: ${OUTPUT_DIR}"
        exit 0
    else
        log_error "${scan_results} security scan(s) found issues"
        log_info "Review detailed reports in: ${OUTPUT_DIR}"
        exit 1
    fi
}

# Run main function
main "$@"