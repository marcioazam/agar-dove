#!/bin/bash

# Agar-lite Game Server Deployment Script
# Supports multiple environments and deployment strategies

set -euo pipefail

# Default values
ENVIRONMENT="development"
NAMESPACE=""
IMAGE_TAG=""
DRY_RUN=false
UPGRADE=false
ROLLBACK=false
TERRAFORM_APPLY=false
HELM_TIMEOUT="10m"
DEPLOYMENT_STRATEGY=""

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

# Help function
show_help() {
    cat << EOF
Agar-lite Game Server Deployment Script

Usage: $0 [OPTIONS]

OPTIONS:
    -e, --environment ENV       Environment to deploy (development, staging, production)
    -n, --namespace NAMESPACE   Kubernetes namespace (auto-detected if not provided)
    -t, --tag TAG              Docker image tag
    -s, --strategy STRATEGY    Deployment strategy (BlueGreen, Canary, RollingUpdate)
    --dry-run                  Perform a dry run without making changes
    --upgrade                  Upgrade existing deployment
    --rollback                 Rollback to previous version
    --terraform                Apply Terraform configuration first
    --timeout TIMEOUT          Helm operation timeout (default: 10m)
    -h, --help                 Show this help message

EXAMPLES:
    # Deploy to development
    $0 -e development -t dev-latest

    # Deploy to staging with Blue-Green strategy
    $0 -e staging -t v1.2.0 -s BlueGreen --terraform

    # Deploy to production
    $0 -e production -t v1.2.0 --upgrade

    # Rollback production deployment
    $0 -e production --rollback

    # Dry run for production
    $0 -e production -t v1.2.0 --dry-run
EOF
}

# Parse command line arguments
parse_args() {
    while [[ $# -gt 0 ]]; do
        case $1 in
            -e|--environment)
                ENVIRONMENT="$2"
                shift 2
                ;;
            -n|--namespace)
                NAMESPACE="$2"
                shift 2
                ;;
            -t|--tag)
                IMAGE_TAG="$2"
                shift 2
                ;;
            -s|--strategy)
                DEPLOYMENT_STRATEGY="$2"
                shift 2
                ;;
            --dry-run)
                DRY_RUN=true
                shift
                ;;
            --upgrade)
                UPGRADE=true
                shift
                ;;
            --rollback)
                ROLLBACK=true
                shift
                ;;
            --terraform)
                TERRAFORM_APPLY=true
                shift
                ;;
            --timeout)
                HELM_TIMEOUT="$2"
                shift 2
                ;;
            -h|--help)
                show_help
                exit 0
                ;;
            *)
                log_error "Unknown option: $1"
                show_help
                exit 1
                ;;
        esac
    done
}

# Validate environment
validate_environment() {
    case $ENVIRONMENT in
        development|staging|production)
            log_info "Deploying to $ENVIRONMENT environment"
            ;;
        *)
            log_error "Invalid environment: $ENVIRONMENT"
            log_error "Valid environments: development, staging, production"
            exit 1
            ;;
    esac
}

# Set default namespace based on environment
set_default_namespace() {
    if [[ -z "$NAMESPACE" ]]; then
        case $ENVIRONMENT in
            development)
                NAMESPACE="agar-lite-dev"
                ;;
            staging)
                NAMESPACE="agar-lite-staging"
                ;;
            production)
                NAMESPACE="agar-lite"
                ;;
        esac
    fi
    log_info "Using namespace: $NAMESPACE"
}

# Validate prerequisites
validate_prerequisites() {
    log_info "Validating prerequisites..."
    
    # Check if kubectl is available
    if ! command -v kubectl &> /dev/null; then
        log_error "kubectl is not installed or not in PATH"
        exit 1
    fi
    
    # Check if helm is available
    if ! command -v helm &> /dev/null; then
        log_error "helm is not installed or not in PATH"
        exit 1
    fi
    
    # Check if terraform is available (if needed)
    if [[ "$TERRAFORM_APPLY" == true ]] && ! command -v terraform &> /dev/null; then
        log_error "terraform is not installed or not in PATH"
        exit 1
    fi
    
    # Check kubectl connectivity
    if ! kubectl cluster-info &> /dev/null; then
        log_error "Cannot connect to Kubernetes cluster"
        exit 1
    fi
    
    log_success "Prerequisites validated"
}

# Apply Terraform configuration
apply_terraform() {
    if [[ "$TERRAFORM_APPLY" == true ]]; then
        log_info "Applying Terraform configuration for $ENVIRONMENT..."
        
        cd terraform
        
        # Initialize Terraform
        terraform init
        
        # Plan the changes
        terraform plan -var-file="environments/${ENVIRONMENT}.tfvars" -out=tfplan
        
        if [[ "$DRY_RUN" == false ]]; then
            # Apply the changes
            terraform apply tfplan
            log_success "Terraform configuration applied"
        else
            log_info "Dry run: Terraform plan completed"
        fi
        
        cd ..
    fi
}

# Create namespace if it doesn't exist
create_namespace() {
    if ! kubectl get namespace "$NAMESPACE" &> /dev/null; then
        log_info "Creating namespace: $NAMESPACE"
        if [[ "$DRY_RUN" == false ]]; then
            kubectl create namespace "$NAMESPACE"
        fi
    fi
}

# Deploy with Helm
deploy_helm() {
    log_info "Deploying Agar Server with Helm..."
    
    local helm_command="helm"
    local values_file="helm/agar-server/values-${ENVIRONMENT}.yaml"
    local chart_path="helm/agar-server"
    
    # Build Helm command
    if [[ "$UPGRADE" == true ]] || kubectl get release agar-server -n "$NAMESPACE" &> /dev/null; then
        helm_command="$helm_command upgrade agar-server"
    else
        helm_command="$helm_command install agar-server"
    fi
    
    helm_command="$helm_command $chart_path"
    helm_command="$helm_command --namespace $NAMESPACE"
    helm_command="$helm_command --create-namespace"
    helm_command="$helm_command --values $values_file"
    helm_command="$helm_command --timeout $HELM_TIMEOUT"
    
    # Add image tag if provided
    if [[ -n "$IMAGE_TAG" ]]; then
        helm_command="$helm_command --set image.tag=$IMAGE_TAG"
    fi
    
    # Add deployment strategy if provided
    if [[ -n "$DEPLOYMENT_STRATEGY" ]]; then
        helm_command="$helm_command --set deployment.strategy=$DEPLOYMENT_STRATEGY"
    fi
    
    # Add dry-run flag if needed
    if [[ "$DRY_RUN" == true ]]; then
        helm_command="$helm_command --dry-run"
    fi
    
    log_info "Executing: $helm_command"
    eval "$helm_command"
    
    if [[ "$DRY_RUN" == false ]]; then
        log_success "Helm deployment completed"
    else
        log_info "Dry run: Helm deployment validated"
    fi
}

# Rollback deployment
rollback_deployment() {
    log_info "Rolling back deployment..."
    
    if [[ "$DRY_RUN" == false ]]; then
        helm rollback agar-server -n "$NAMESPACE"
        log_success "Deployment rolled back"
    else
        log_info "Dry run: Would rollback deployment"
    fi
}

# Wait for deployment to be ready
wait_for_deployment() {
    if [[ "$DRY_RUN" == false ]]; then
        log_info "Waiting for deployment to be ready..."
        
        # Wait for pods to be ready
        kubectl wait --for=condition=ready pod -l app.kubernetes.io/name=agar-server -n "$NAMESPACE" --timeout=300s
        
        # Check rollout status if using Argo Rollouts
        if kubectl get rollout agar-server -n "$NAMESPACE" &> /dev/null; then
            kubectl argo rollouts get rollout agar-server -n "$NAMESPACE" --watch --timeout=300s
        fi
        
        log_success "Deployment is ready"
    fi
}

# Verify deployment
verify_deployment() {
    log_info "Verifying deployment..."
    
    # Check pod status
    kubectl get pods -n "$NAMESPACE" -l app.kubernetes.io/name=agar-server
    
    # Check service status
    kubectl get svc -n "$NAMESPACE" -l app.kubernetes.io/name=agar-server
    
    # Check ingress status (if enabled)
    if kubectl get ingress -n "$NAMESPACE" agar-server &> /dev/null; then
        kubectl get ingress -n "$NAMESPACE" agar-server
    fi
    
    # Run health check
    local service_ip
    service_ip=$(kubectl get svc agar-server -n "$NAMESPACE" -o jsonpath='{.spec.clusterIP}')
    
    if [[ -n "$service_ip" ]]; then
        log_info "Running health check..."
        kubectl run health-check --image=curlimages/curl --rm -it --restart=Never -- \
            curl -f "http://$service_ip:8081/health" || log_warning "Health check failed"
    fi
    
    log_success "Deployment verification completed"
}

# Cleanup function
cleanup() {
    log_info "Cleaning up temporary resources..."
    kubectl delete pod health-check -n "$NAMESPACE" --ignore-not-found=true
}

# Main function
main() {
    log_info "Starting Agar-lite Game Server deployment..."
    
    parse_args "$@"
    validate_environment
    set_default_namespace
    validate_prerequisites
    
    # Set trap for cleanup
    trap cleanup EXIT
    
    if [[ "$ROLLBACK" == true ]]; then
        rollback_deployment
    else
        apply_terraform
        create_namespace
        deploy_helm
        wait_for_deployment
        verify_deployment
    fi
    
    log_success "Deployment completed successfully!"
    
    # Show access information
    if [[ "$DRY_RUN" == false ]]; then
        echo
        log_info "Access Information:"
        echo "  Namespace: $NAMESPACE"
        echo "  Environment: $ENVIRONMENT"
        
        if [[ -n "$IMAGE_TAG" ]]; then
            echo "  Image Tag: $IMAGE_TAG"
        fi
        
        # Show ingress URL if available
        local ingress_host
        ingress_host=$(kubectl get ingress agar-server -n "$NAMESPACE" -o jsonpath='{.spec.rules[0].host}' 2>/dev/null || echo "")
        if [[ -n "$ingress_host" ]]; then
            echo "  Application URL: https://$ingress_host"
        fi
        
        echo "  Monitoring:"
        echo "    kubectl port-forward svc/agar-server 8081:8081 -n $NAMESPACE"
        echo "    curl http://localhost:8081/metrics"
    fi
}

# Run main function
main "$@"