# Terraform variables for Agar-lite Game Server Infrastructure

# General configuration
variable "project_name" {
  description = "Name of the project"
  type        = string
  default     = "agar-lite"
}

variable "environment" {
  description = "Environment name (development, staging, production)"
  type        = string
  validation {
    condition     = contains(["development", "staging", "production"], var.environment)
    error_message = "Environment must be one of: development, staging, production."
  }
}

variable "aws_region" {
  description = "AWS region for resources"
  type        = string
  default     = "us-west-2"
}

# Terraform state configuration
variable "terraform_state_bucket" {
  description = "S3 bucket for Terraform state"
  type        = string
}

variable "terraform_lock_table" {
  description = "DynamoDB table for Terraform state locking"
  type        = string
}

# Kubernetes configuration
variable "cluster_name" {
  description = "Name of the EKS cluster"
  type        = string
}

variable "kubernetes_namespace" {
  description = "Kubernetes namespace for the application"
  type        = string
  default     = "agar-lite"
}

# Application configuration
variable "image_tag" {
  description = "Docker image tag for the application"
  type        = string
  default     = "latest"
}

variable "domain_name" {
  description = "Domain name for the application"
  type        = string
}

# Vault configuration
variable "vault_address" {
  description = "Vault server address"
  type        = string
}

variable "vault_token" {
  description = "Vault authentication token"
  type        = string
  sensitive   = true
}

# Database configuration
variable "database_enabled" {
  description = "Enable PostgreSQL database deployment"
  type        = bool
  default     = true
}

variable "database_username" {
  description = "Database username"
  type        = string
  default     = "agar_user"
}

variable "database_password" {
  description = "Database password"
  type        = string
  sensitive   = true
}

variable "database_host" {
  description = "Database host"
  type        = string
  default     = "postgresql"
}

variable "database_port" {
  description = "Database port"
  type        = number
  default     = 5432
}

variable "database_name" {
  description = "Database name"
  type        = string
  default     = "agar_game"
}

# Cache configuration
variable "cache_enabled" {
  description = "Enable Redis cache deployment"
  type        = bool
  default     = true
}

variable "redis_password" {
  description = "Redis password"
  type        = string
  sensitive   = true
}

variable "redis_host" {
  description = "Redis host"
  type        = string
  default     = "redis-master"
}

variable "redis_port" {
  description = "Redis port"
  type        = number
  default     = 6379
}

# Monitoring configuration
variable "monitoring_enabled" {
  description = "Enable monitoring stack (Prometheus, Grafana)"
  type        = bool
  default     = true
}

variable "tracing_enabled" {
  description = "Enable distributed tracing (Jaeger)"
  type        = bool
  default     = true
}

variable "logging_enabled" {
  description = "Enable centralized logging (ELK stack)"
  type        = bool
  default     = true
}

# Security configuration
variable "enable_network_policies" {
  description = "Enable Kubernetes network policies"
  type        = bool
  default     = true
}

variable "enable_pod_security_policies" {
  description = "Enable Pod Security Policies"
  type        = bool
  default     = true
}

# Scaling configuration
variable "min_replicas" {
  description = "Minimum number of replicas"
  type        = number
  default     = 3
}

variable "max_replicas" {
  description = "Maximum number of replicas"
  type        = number
  default     = 20
}

# Resource configuration
variable "cpu_request" {
  description = "CPU request for pods"
  type        = string
  default     = "500m"
}

variable "memory_request" {
  description = "Memory request for pods"
  type        = string
  default     = "512Mi"
}

variable "cpu_limit" {
  description = "CPU limit for pods"
  type        = string
  default     = "2000m"
}

variable "memory_limit" {
  description = "Memory limit for pods"
  type        = string
  default     = "2Gi"
}

# Storage configuration
variable "storage_size" {
  description = "Storage size for persistent volumes"
  type        = string
  default     = "10Gi"
}

variable "backup_retention_days" {
  description = "Number of days to retain backups"
  type        = number
  default     = 30
}

# Deployment strategy configuration
variable "deployment_strategy" {
  description = "Deployment strategy (BlueGreen, Canary, RollingUpdate)"
  type        = string
  default     = "BlueGreen"
  validation {
    condition     = contains(["BlueGreen", "Canary", "RollingUpdate"], var.deployment_strategy)
    error_message = "Deployment strategy must be one of: BlueGreen, Canary, RollingUpdate."
  }
}

# Blue-Green deployment configuration
variable "blue_green_auto_promotion" {
  description = "Enable automatic promotion for blue-green deployments"
  type        = bool
  default     = false
}

variable "blue_green_scale_down_delay" {
  description = "Scale down delay for blue-green deployments (seconds)"
  type        = number
  default     = 120
}

# Canary deployment configuration
variable "canary_max_weight" {
  description = "Maximum weight for canary deployments"
  type        = number
  default     = 50
}

variable "canary_initial_weight" {
  description = "Initial weight for canary deployments"
  type        = number
  default     = 10
}

# SSL/TLS configuration
variable "enable_ssl" {
  description = "Enable SSL/TLS termination"
  type        = bool
  default     = true
}

variable "ssl_certificate_issuer" {
  description = "Certificate issuer for SSL certificates"
  type        = string
  default     = "letsencrypt-prod"
}

# Feature flags
variable "enable_feature_flags" {
  description = "Enable feature flag system"
  type        = bool
  default     = true
}

variable "enable_ab_testing" {
  description = "Enable A/B testing infrastructure"
  type        = bool
  default     = true
}

# Compliance and audit
variable "enable_audit_logging" {
  description = "Enable comprehensive audit logging"
  type        = bool
  default     = true
}

variable "compliance_scanning_enabled" {
  description = "Enable compliance scanning"
  type        = bool
  default     = true
}

# Disaster recovery
variable "enable_cross_region_backup" {
  description = "Enable cross-region backup replication"
  type        = bool
  default     = true
}

variable "backup_schedule" {
  description = "Cron schedule for automated backups"
  type        = string
  default     = "0 2 * * *"  # Daily at 2 AM
}

# Performance configuration
variable "enable_performance_monitoring" {
  description = "Enable continuous performance monitoring"
  type        = bool
  default     = true
}

variable "performance_alert_threshold_cpu" {
  description = "CPU usage threshold for performance alerts (%)"
  type        = number
  default     = 80
}

variable "performance_alert_threshold_memory" {
  description = "Memory usage threshold for performance alerts (%)"
  type        = number
  default     = 85
}

variable "performance_alert_threshold_latency" {
  description = "Latency threshold for performance alerts (ms)"
  type        = number
  default     = 100
}