# Production environment configuration for Agar-lite Game Server

# General configuration
environment    = "production"
project_name   = "agar-lite"
aws_region     = "us-west-2"
domain_name    = "agar.example.com"

# Terraform state
terraform_state_bucket = "agar-lite-terraform-state-prod"
terraform_lock_table   = "agar-lite-terraform-locks-prod"

# Kubernetes
cluster_name           = "agar-lite-production"
kubernetes_namespace   = "agar-lite"

# Application
image_tag = "1.0.0"

# Vault
vault_address = "https://vault.example.com:8200"

# Database
database_enabled  = true
database_username = "agar_prod"
database_password = "production_ultra_secure_password_xyz789"
database_name     = "agar_production"

# Cache
cache_enabled  = true
redis_password = "production_redis_ultra_secure_abc123"

# Monitoring (full stack for production)
monitoring_enabled = true
tracing_enabled    = true
logging_enabled    = true

# Security (maximum for production)
enable_network_policies      = true
enable_pod_security_policies = true
enable_ssl                   = true
ssl_certificate_issuer       = "letsencrypt-prod"

# Scaling (full production capacity)
min_replicas = 5
max_replicas = 20

# Resources (full production resources)
cpu_request    = "500m"
memory_request = "512Mi"
cpu_limit      = "2000m"
memory_limit   = "2Gi"

# Storage (production capacity)
storage_size = "50Gi"

# Deployment
deployment_strategy           = "BlueGreen"
blue_green_auto_promotion     = false
blue_green_scale_down_delay   = 120

# Features (full feature set for production)
enable_feature_flags = true
enable_ab_testing    = true

# Compliance (full compliance for production)
enable_audit_logging        = true
compliance_scanning_enabled = true

# Backup (full disaster recovery for production)
enable_cross_region_backup = true
backup_retention_days      = 30
backup_schedule           = "0 2 * * *"  # Daily at 2 AM

# Performance monitoring (comprehensive for production)
enable_performance_monitoring     = true
performance_alert_threshold_cpu    = 80
performance_alert_threshold_memory = 85
performance_alert_threshold_latency = 100