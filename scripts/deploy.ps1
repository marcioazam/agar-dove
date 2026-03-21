# Agar-lite Game Server Deployment Script (PowerShell)
# Supports multiple environments and deployment strategies

param(
    [Parameter(Mandatory=$false)]
    [ValidateSet("development", "staging", "production")]
    [string]$Environment = "development",
    
    [Parameter(Mandatory=$false)]
    [string]$Namespace = "",
    
    [Parameter(Mandatory=$false)]
    [string]$ImageTag = "",
    
    [Parameter(Mandatory=$false)]
    [ValidateSet("BlueGreen", "Canary", "RollingUpdate")]
    [string]$Strategy = "",
    
    [Parameter(Mandatory=$false)]
    [switch]$DryRun,
    
    [Parameter(Mandatory=$false)]
    [switch]$Upgrade,
    
    [Parameter(Mandatory=$false)]
    [switch]$Rollback,
    
    [Parameter(Mandatory=$false)]
    [switch]$Terraform,
    
    [Parameter(Mandatory=$false)]
    [string]$Timeout = "10m",
    
    [Parameter(Mandatory=$false)]
    [switch]$Help
)

# Show help
if ($Help) {
    Write-Host @"
Agar-lite Game Server Deployment Script

Usage: .\scripts\deploy.ps1 [OPTIONS]

OPTIONS:
    -Environment ENV        Environment to deploy (development, staging, production)
    -Namespace NAMESPACE    Kubernetes namespace (auto-detected if not provided)
    -ImageTag TAG          Docker image tag
    -Strategy STRATEGY     Deployment strategy (BlueGreen, Canary, RollingUpdate)
    -DryRun                Perform a dry run without making changes
    -Upgrade               Upgrade existing deployment
    -Rollback              Rollback to previous version
    -Terraform             Apply Terraform configuration first
    -Timeout TIMEOUT       Helm operation timeout (default: 10m)
    -Help                  Show this help message

EXAMPLES:
    # Deploy to development
    .\scripts\deploy.ps1 -Environment development -ImageTag dev-latest

    # Deploy to staging with Blue-Green strategy
    .\scripts\deploy.ps1 -Environment staging -ImageTag v1.2.0 -Strategy BlueGreen -Terraform

    # Deploy to production
    .\scripts\deploy.ps1 -Environment production -ImageTag v1.2.0 -Upgrade

    # Rollback production deployment
    .\scripts\deploy.ps1 -Environment production -Rollback

    # Dry run for production
    .\scripts\deploy.ps1 -Environment production -ImageTag v1.2.0 -DryRun
"@
    exit 0
}

# Logging functions
function Write-Info {
    param([string]$Message)
    Write-Host "[INFO] $Message" -ForegroundColor Blue
}

function Write-Success {
    param([string]$Message)
    Write-Host "[SUCCESS] $Message" -ForegroundColor Green
}

function Write-Warning {
    param([string]$Message)
    Write-Host "[WARNING] $Message" -ForegroundColor Yellow
}

function Write-Error {
    param([string]$Message)
    Write-Host "[ERROR] $Message" -ForegroundColor Red
}

# Set default namespace based on environment
if ([string]::IsNullOrEmpty($Namespace)) {
    switch ($Environment) {
        "development" { $Namespace = "agar-lite-dev" }
        "staging" { $Namespace = "agar-lite-staging" }
        "production" { $Namespace = "agar-lite" }
    }
}

Write-Info "Deploying to $Environment environment"
Write-Info "Using namespace: $Namespace"

# Validate prerequisites
function Test-Prerequisites {
    Write-Info "Validating prerequisites..."
    
    # Check if kubectl is available
    try {
        kubectl version --client --short | Out-Null
    }
    catch {
        Write-Error "kubectl is not installed or not in PATH"
        exit 1
    }
    
    # Check if helm is available
    try {
        helm version --short | Out-Null
    }
    catch {
        Write-Error "helm is not installed or not in PATH"
        exit 1
    }
    
    # Check if terraform is available (if needed)
    if ($Terraform) {
        try {
            terraform version | Out-Null
        }
        catch {
            Write-Error "terraform is not installed or not in PATH"
            exit 1
        }
    }
    
    # Check kubectl connectivity
    try {
        kubectl cluster-info | Out-Null
    }
    catch {
        Write-Error "Cannot connect to Kubernetes cluster"
        exit 1
    }
    
    Write-Success "Prerequisites validated"
}

# Apply Terraform configuration
function Invoke-Terraform {
    if ($Terraform) {
        Write-Info "Applying Terraform configuration for $Environment..."
        
        Push-Location terraform
        
        try {
            # Initialize Terraform
            terraform init
            
            # Plan the changes
            terraform plan -var-file="environments\$Environment.tfvars" -out=tfplan
            
            if (-not $DryRun) {
                # Apply the changes
                terraform apply tfplan
                Write-Success "Terraform configuration applied"
            }
            else {
                Write-Info "Dry run: Terraform plan completed"
            }
        }
        finally {
            Pop-Location
        }
    }
}

# Create namespace if it doesn't exist
function New-NamespaceIfNotExists {
    try {
        kubectl get namespace $Namespace | Out-Null
    }
    catch {
        Write-Info "Creating namespace: $Namespace"
        if (-not $DryRun) {
            kubectl create namespace $Namespace
        }
    }
}

# Deploy with Helm
function Invoke-HelmDeploy {
    Write-Info "Deploying Agar Server with Helm..."
    
    $valuesFile = "helm\agar-server\values-$Environment.yaml"
    $chartPath = "helm\agar-server"
    
    # Build Helm command arguments
    $helmArgs = @()
    
    # Check if release exists
    $releaseExists = $false
    try {
        kubectl get release agar-server -n $Namespace | Out-Null
        $releaseExists = $true
    }
    catch {
        # Release doesn't exist
    }
    
    if ($Upgrade -or $releaseExists) {
        $helmArgs += "upgrade", "agar-server"
    }
    else {
        $helmArgs += "install", "agar-server"
    }
    
    $helmArgs += $chartPath
    $helmArgs += "--namespace", $Namespace
    $helmArgs += "--create-namespace"
    $helmArgs += "--values", $valuesFile
    $helmArgs += "--timeout", $Timeout
    
    # Add image tag if provided
    if (-not [string]::IsNullOrEmpty($ImageTag)) {
        $helmArgs += "--set", "image.tag=$ImageTag"
    }
    
    # Add deployment strategy if provided
    if (-not [string]::IsNullOrEmpty($Strategy)) {
        $helmArgs += "--set", "deployment.strategy=$Strategy"
    }
    
    # Add dry-run flag if needed
    if ($DryRun) {
        $helmArgs += "--dry-run"
    }
    
    Write-Info "Executing: helm $($helmArgs -join ' ')"
    
    try {
        & helm @helmArgs
        
        if (-not $DryRun) {
            Write-Success "Helm deployment completed"
        }
        else {
            Write-Info "Dry run: Helm deployment validated"
        }
    }
    catch {
        Write-Error "Helm deployment failed: $_"
        exit 1
    }
}

# Rollback deployment
function Invoke-Rollback {
    Write-Info "Rolling back deployment..."
    
    if (-not $DryRun) {
        try {
            helm rollback agar-server -n $Namespace
            Write-Success "Deployment rolled back"
        }
        catch {
            Write-Error "Rollback failed: $_"
            exit 1
        }
    }
    else {
        Write-Info "Dry run: Would rollback deployment"
    }
}

# Wait for deployment to be ready
function Wait-ForDeployment {
    if (-not $DryRun) {
        Write-Info "Waiting for deployment to be ready..."
        
        try {
            # Wait for pods to be ready
            kubectl wait --for=condition=ready pod -l app.kubernetes.io/name=agar-server -n $Namespace --timeout=300s
            
            # Check rollout status if using Argo Rollouts
            try {
                kubectl get rollout agar-server -n $Namespace | Out-Null
                kubectl argo rollouts get rollout agar-server -n $Namespace --watch --timeout=300s
            }
            catch {
                # Argo Rollouts not available or not used
            }
            
            Write-Success "Deployment is ready"
        }
        catch {
            Write-Warning "Deployment may not be fully ready: $_"
        }
    }
}

# Verify deployment
function Test-Deployment {
    Write-Info "Verifying deployment..."
    
    # Check pod status
    Write-Host "Pods:"
    kubectl get pods -n $Namespace -l app.kubernetes.io/name=agar-server
    
    # Check service status
    Write-Host "`nServices:"
    kubectl get svc -n $Namespace -l app.kubernetes.io/name=agar-server
    
    # Check ingress status (if enabled)
    try {
        kubectl get ingress -n $Namespace agar-server | Out-Null
        Write-Host "`nIngress:"
        kubectl get ingress -n $Namespace agar-server
    }
    catch {
        # Ingress not available
    }
    
    # Run health check
    try {
        $serviceIp = kubectl get svc agar-server -n $Namespace -o jsonpath='{.spec.clusterIP}'
        
        if (-not [string]::IsNullOrEmpty($serviceIp)) {
            Write-Info "Running health check..."
            kubectl run health-check --image=curlimages/curl --rm -it --restart=Never -- curl -f "http://$serviceIp:8081/health"
        }
    }
    catch {
        Write-Warning "Health check failed: $_"
    }
    
    Write-Success "Deployment verification completed"
}

# Cleanup function
function Remove-TempResources {
    Write-Info "Cleaning up temporary resources..."
    try {
        kubectl delete pod health-check -n $Namespace --ignore-not-found=true | Out-Null
    }
    catch {
        # Ignore cleanup errors
    }
}

# Main execution
try {
    Write-Info "Starting Agar-lite Game Server deployment..."
    
    Test-Prerequisites
    
    if ($Rollback) {
        Invoke-Rollback
    }
    else {
        Invoke-Terraform
        New-NamespaceIfNotExists
        Invoke-HelmDeploy
        Wait-ForDeployment
        Test-Deployment
    }
    
    Write-Success "Deployment completed successfully!"
    
    # Show access information
    if (-not $DryRun) {
        Write-Host ""
        Write-Info "Access Information:"
        Write-Host "  Namespace: $Namespace"
        Write-Host "  Environment: $Environment"
        
        if (-not [string]::IsNullOrEmpty($ImageTag)) {
            Write-Host "  Image Tag: $ImageTag"
        }
        
        # Show ingress URL if available
        try {
            $ingressHost = kubectl get ingress agar-server -n $Namespace -o jsonpath='{.spec.rules[0].host}' 2>$null
            if (-not [string]::IsNullOrEmpty($ingressHost)) {
                Write-Host "  Application URL: https://$ingressHost"
            }
        }
        catch {
            # Ingress not available
        }
        
        Write-Host "  Monitoring:"
        Write-Host "    kubectl port-forward svc/agar-server 8081:8081 -n $Namespace"
        Write-Host "    curl http://localhost:8081/metrics"
    }
}
catch {
    Write-Error "Deployment failed: $_"
    exit 1
}
finally {
    Remove-TempResources
}