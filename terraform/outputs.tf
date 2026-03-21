# Terraform outputs for Agar-lite Game Server Infrastructure

# Application endpoints
output "application_url" {
  description = "URL of the deployed application"
  value       = var.enable_ssl ? "https://${var.domain_name}" : "http://${var.domain_name}"
}

output "metrics_endpoint" {
  description = "Prometheus metrics endpoint"
  value       = var.monitoring_enabled ? "https://${var.domain_name}/metrics" : null
}

# Kubernetes information
output "kubernetes_namespace" {
  description = "Kubernetes namespace where the application is deployed"
  value       = kubernetes_namespace.agar_server.metadata[0].name
}

output "cluster_name" {
  description = "Name of the EKS cluster"
  value       = var.cluster_name
}

# Database information
output "database_endpoint" {
  description = "Database endpoint"
  value       = var.database_enabled ? "${var.database_host}:${var.database_port}" : null
  sensitive   = true
}

output "database_name" {
  description = "Database name"
  value       = var.database_enabled ? var.database_name : null
}

# Cache information
output "redis_endpoint" {
  description = "Redis cache endpoint"
  value       = var.cache_enabled ? "${var.redis_host}:${var.redis_port}" : null
  sensitive   = true
}

# Monitoring endpoints
output "prometheus_url" {
  description = "Prometheus server URL"
  value       = var.monitoring_enabled ? "https://prometheus.${var.domain_name}" : null
}

output "grafana_url" {
  description = "Grafana dashboard URL"
  value       = var.monitoring_enabled ? "https://grafana.${var.domain_name}" : null
}

output "jaeger_url" {
  description = "Jaeger tracing UI URL"
  value       = var.tracing_enabled ? "https://jaeger.${var.domain_name}" : null
}

output "kibana_url" {
  description = "Kibana logging UI URL"
  value       = var.logging_enabled ? "https://kibana.${var.domain_name}" : null
}

# Vault information
output "vault_address" {
  description = "Vault server address"
  value       = var.vault_address
}

output "vault_secret_path" {
  description = "Vault secret path for the application"
  value       = "secret/${var.environment}/agar-server"
}

# Storage information
output "storage_class_game_data" {
  description = "Storage class for game data"
  value       = kubernetes_storage_class.game_data.metadata[0].name
}

output "storage_class_fast_ssd" {
  description = "Storage class for fast SSD storage"
  value       = kubernetes_storage_class.fast_ssd.metadata[0].name
}

# Deployment information
output "deployment_strategy" {
  description = "Configured deployment strategy"
  value       = var.deployment_strategy
}

output "helm_release_name" {
  description = "Name of the Helm release"
  value       = helm_release.agar_server.name
}

output "helm_release_version" {
  description = "Version of the deployed Helm release"
  value       = helm_release.agar_server.version
}

# Security information
output "network_policies_enabled" {
  description = "Whether network policies are enabled"
  value       = var.enable_network_policies
}

output "ssl_enabled" {
  description = "Whether SSL/TLS is enabled"
  value       = var.enable_ssl
}

# Scaling information
output "autoscaling_config" {
  description = "Autoscaling configuration"
  value = {
    min_replicas = var.min_replicas
    max_replicas = var.max_replicas
  }
}

# Resource configuration
output "resource_limits" {
  description = "Resource limits configuration"
  value = {
    cpu_request    = var.cpu_request
    memory_request = var.memory_request
    cpu_limit      = var.cpu_limit
    memory_limit   = var.memory_limit
  }
}

# Feature flags
output "feature_flags_enabled" {
  description = "Whether feature flags are enabled"
  value       = var.enable_feature_flags
}

output "ab_testing_enabled" {
  description = "Whether A/B testing is enabled"
  value       = var.enable_ab_testing
}

# Compliance and audit
output "audit_logging_enabled" {
  description = "Whether audit logging is enabled"
  value       = var.enable_audit_logging
}

output "compliance_scanning_enabled" {
  description = "Whether compliance scanning is enabled"
  value       = var.compliance_scanning_enabled
}

# Backup and disaster recovery
output "backup_configuration" {
  description = "Backup configuration"
  value = {
    retention_days        = var.backup_retention_days
    schedule             = var.backup_schedule
    cross_region_enabled = var.enable_cross_region_backup
  }
}

# Performance monitoring
output "performance_monitoring_enabled" {
  description = "Whether performance monitoring is enabled"
  value       = var.enable_performance_monitoring
}

output "performance_thresholds" {
  description = "Performance alert thresholds"
  value = {
    cpu_threshold     = var.performance_alert_threshold_cpu
    memory_threshold  = var.performance_alert_threshold_memory
    latency_threshold = var.performance_alert_threshold_latency
  }
}

# Environment information
output "environment" {
  description = "Deployment environment"
  value       = var.environment
}

output "project_name" {
  description = "Project name"
  value       = var.project_name
}

output "aws_region" {
  description = "AWS region"
  value       = var.aws_region
}

# Terraform state information
output "terraform_state_bucket" {
  description = "S3 bucket used for Terraform state"
  value       = var.terraform_state_bucket
}

output "terraform_lock_table" {
  description = "DynamoDB table used for Terraform state locking"
  value       = var.terraform_lock_table
}