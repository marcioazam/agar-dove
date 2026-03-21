# Development environment configuration for Agar-lite Game Server

# General configuration
environment    = "development"
project_name   = "agar-lite"
aws_region     = "us-west-2"
domain_name    = "agar-dev.local"

# Terraform state
terraform_state_bucket = "agar-lite-terraform-state-dev"
terraform_lock_table   = "agar-lite-terraform-locks-dev"

# Kubernetes
cluster_name           = "agar-lite-dev"
kubernetes_namespace   = "agar-lite-dev"

# Application
image_tag = "dev"

# Vault
vault_address = "https://vault-dev.example.com:8200"

# Database
database_enabled  = false  # Use embedded database for development
database_username = "agar_dev"
database_password = "dev_password_123"
database_name     = "agar_dev"

# Cache
cache_enabled = false  # Disable Redis for development
redis_password = "dev_redis_123"

# Monitoring (disabled for development)
monitoring_enabled = false
tracing_enabled    = false
logging_enabled    = false

# Security (relaxed for development)
enable_network_policies      = false
enable_pod_security_policies = false
enable_ssl                   = false

# Scaling (minimal for development)
min_replicas = 1
max_replicas = 2

# Resources (reduced for development)
cpu_request    = "250m"
memory_request = "256Mi"
cpu_limit      = "1000m"
memory_limit   = "1Gi"

# Storage (smaller for development)
storage_size = "5Gi"

# Deployment
deployment_strategy = "RollingUpdate"

# Features (disabled for development)
enable_feature_flags = false
enable_ab_testing    = false

# Compliance (disabled for development)
enable_audit_logging        = false
compliance_scanning_enabled = false

# Backup (disabled for development)
enable_cross_region_backup = false
backup_retention_days      = 7

# Performance monitoring (disabled for development)
enable_performance_monitoring = false