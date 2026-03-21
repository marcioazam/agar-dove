# Staging environment configuration for Agar-lite Game Server

# General configuration
environment    = "staging"
project_name   = "agar-lite"
aws_region     = "us-west-2"
domain_name    = "agar-staging.example.com"

# Terraform state
terraform_state_bucket = "agar-lite-terraform-state-staging"
terraform_lock_table   = "agar-lite-terraform-locks-staging"

# Kubernetes
cluster_name           = "agar-lite-staging"
kubernetes_namespace   = "agar-lite-staging"

# Application
image_tag = "staging"

# Vault
vault_address = "https://vault-staging.example.com:8200"

# Database
database_enabled  = true
database_username = "agar_staging"
database_password = "staging_secure_password_456"
database_name     = "agar_staging"

# Cache
cache_enabled  = true
redis_password = "staging_redis_secure_789"

# Monitoring (enabled for staging)
monitoring_enabled = true
tracing_enabled    = true
logging_enabled    = true

# Security (moderate for staging)
enable_network_policies      = true
enable_pod_security_policies = true
enable_ssl                   = true
ssl_certificate_issuer       = "letsencrypt-staging"

# Scaling (moderate for staging)
min_replicas = 2
max_replicas = 5

# Resources (moderate for staging)
cpu_request    = "400m"
memory_request = "384Mi"
cpu_limit      = "1500m"
memory_limit   = "1.5Gi"

# Storage (moderate for staging)
storage_size = "10Gi"

# Deployment
deployment_strategy           = "BlueGreen"
blue_green_auto_promotion     = false
blue_green_scale_down_delay   = 60

# Features (enabled for staging testing)
enable_feature_flags = true
enable_ab_testing    = true

# Compliance (basic for staging)
enable_audit_logging        = true
compliance_scanning_enabled = true

# Backup (basic for staging)
enable_cross_region_backup = false
backup_retention_days      = 14
backup_schedule           = "0 3 * * *"  # Daily at 3 AM

# Performance monitoring (enabled for staging)
enable_performance_monitoring     = true
performance_alert_threshold_cpu    = 75
performance_alert_threshold_memory = 80
performance_alert_threshold_latency = 150