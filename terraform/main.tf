# Terraform configuration for Agar-lite Game Server Infrastructure
# Provides Infrastructure as Code for production deployment

terraform {
  required_version = ">= 1.0"
  required_providers {
    kubernetes = {
      source  = "hashicorp/kubernetes"
      version = "~> 2.20"
    }
    helm = {
      source  = "hashicorp/helm"
      version = "~> 2.10"
    }
    aws = {
      source  = "hashicorp/aws"
      version = "~> 5.0"
    }
    vault = {
      source  = "hashicorp/vault"
      version = "~> 3.15"
    }
  }

  backend "s3" {
    bucket         = var.terraform_state_bucket
    key            = "agar-server/terraform.tfstate"
    region         = var.aws_region
    encrypt        = true
    dynamodb_table = var.terraform_lock_table
  }
}

# Configure providers
provider "aws" {
  region = var.aws_region
  
  default_tags {
    tags = {
      Project     = "agar-lite"
      Environment = var.environment
      ManagedBy   = "terraform"
    }
  }
}

provider "kubernetes" {
  host                   = data.aws_eks_cluster.cluster.endpoint
  cluster_ca_certificate = base64decode(data.aws_eks_cluster.cluster.certificate_authority[0].data)
  token                  = data.aws_eks_cluster_auth.cluster.token
}

provider "helm" {
  kubernetes {
    host                   = data.aws_eks_cluster.cluster.endpoint
    cluster_ca_certificate = base64decode(data.aws_eks_cluster.cluster.certificate_authority[0].data)
    token                  = data.aws_eks_cluster_auth.cluster.token
  }
}

provider "vault" {
  address = var.vault_address
  token   = var.vault_token
}

# Data sources
data "aws_eks_cluster" "cluster" {
  name = var.cluster_name
}

data "aws_eks_cluster_auth" "cluster" {
  name = var.cluster_name
}

data "aws_availability_zones" "available" {
  state = "available"
}

# Local values
locals {
  name_prefix = "${var.project_name}-${var.environment}"
  
  common_tags = {
    Project     = var.project_name
    Environment = var.environment
    ManagedBy   = "terraform"
  }
}

# Create namespace
resource "kubernetes_namespace" "agar_server" {
  metadata {
    name = var.kubernetes_namespace
    
    labels = {
      name        = var.kubernetes_namespace
      environment = var.environment
      project     = var.project_name
    }
    
    annotations = {
      "managed-by" = "terraform"
    }
  }
}

# Create storage class for game data
resource "kubernetes_storage_class" "game_data" {
  metadata {
    name = "${local.name_prefix}-game-data"
  }
  
  storage_provisioner    = "ebs.csi.aws.com"
  reclaim_policy        = "Retain"
  volume_binding_mode   = "WaitForFirstConsumer"
  allow_volume_expansion = true
  
  parameters = {
    type      = "gp3"
    iops      = "3000"
    throughput = "125"
    encrypted = "true"
  }
}

# Create storage class for fast SSD
resource "kubernetes_storage_class" "fast_ssd" {
  metadata {
    name = "${local.name_prefix}-fast-ssd"
  }
  
  storage_provisioner    = "ebs.csi.aws.com"
  reclaim_policy        = "Retain"
  volume_binding_mode   = "WaitForFirstConsumer"
  allow_volume_expansion = true
  
  parameters = {
    type      = "io2"
    iops      = "10000"
    encrypted = "true"
  }
}

# Vault secrets configuration
resource "vault_mount" "agar_server" {
  path        = "secret"
  type        = "kv-v2"
  description = "KV store for Agar server secrets"
}

resource "vault_kv_secret_v2" "database_credentials" {
  mount = vault_mount.agar_server.path
  name  = "${var.environment}/agar-server/database"
  
  data_json = jsonencode({
    username = var.database_username
    password = var.database_password
    host     = var.database_host
    port     = var.database_port
    database = var.database_name
  })
}

resource "vault_kv_secret_v2" "redis_credentials" {
  mount = vault_mount.agar_server.path
  name  = "${var.environment}/agar-server/redis"
  
  data_json = jsonencode({
    password = var.redis_password
    host     = var.redis_host
    port     = var.redis_port
  })
}

# Kubernetes secrets from Vault
resource "kubernetes_secret" "postgresql_credentials" {
  metadata {
    name      = "postgresql-credentials"
    namespace = kubernetes_namespace.agar_server.metadata[0].name
  }
  
  data = {
    postgres-password = var.database_password
    username         = var.database_username
    password         = var.database_password
  }
  
  type = "Opaque"
}

resource "kubernetes_secret" "redis_credentials" {
  metadata {
    name      = "redis-credentials"
    namespace = kubernetes_namespace.agar_server.metadata[0].name
  }
  
  data = {
    redis-password = var.redis_password
  }
  
  type = "Opaque"
}

# Deploy Argo Rollouts for advanced deployment strategies
resource "helm_release" "argo_rollouts" {
  name       = "argo-rollouts"
  repository = "https://argoproj.github.io/argo-helm"
  chart      = "argo-rollouts"
  version    = "2.32.0"
  namespace  = "argo-rollouts"
  
  create_namespace = true
  
  set {
    name  = "dashboard.enabled"
    value = "true"
  }
  
  set {
    name  = "controller.metrics.enabled"
    value = "true"
  }
  
  set {
    name  = "controller.metrics.serviceMonitor.enabled"
    value = "true"
  }
}

# Deploy Prometheus Operator
resource "helm_release" "prometheus_operator" {
  count = var.monitoring_enabled ? 1 : 0
  
  name       = "prometheus-operator"
  repository = "https://prometheus-community.github.io/helm-charts"
  chart      = "kube-prometheus-stack"
  version    = "45.0.0"
  namespace  = "monitoring"
  
  create_namespace = true
  
  values = [
    file("${path.module}/helm-values/prometheus-operator.yaml")
  ]
  
  depends_on = [kubernetes_namespace.agar_server]
}

# Deploy Grafana
resource "helm_release" "grafana" {
  count = var.monitoring_enabled ? 1 : 0
  
  name       = "grafana"
  repository = "https://grafana.github.io/helm-charts"
  chart      = "grafana"
  version    = "6.50.0"
  namespace  = "monitoring"
  
  create_namespace = true
  
  values = [
    file("${path.module}/helm-values/grafana.yaml")
  ]
  
  depends_on = [helm_release.prometheus_operator]
}

# Deploy Jaeger
resource "helm_release" "jaeger" {
  count = var.tracing_enabled ? 1 : 0
  
  name       = "jaeger"
  repository = "https://jaegertracing.github.io/helm-charts"
  chart      = "jaeger"
  version    = "0.71.0"
  namespace  = "monitoring"
  
  create_namespace = true
  
  values = [
    file("${path.module}/helm-values/jaeger.yaml")
  ]
}

# Deploy ELK Stack
resource "helm_release" "elasticsearch" {
  count = var.logging_enabled ? 1 : 0
  
  name       = "elasticsearch"
  repository = "https://helm.elastic.co"
  chart      = "elasticsearch"
  version    = "7.17.0"
  namespace  = "logging"
  
  create_namespace = true
  
  values = [
    file("${path.module}/helm-values/elasticsearch.yaml")
  ]
}

resource "helm_release" "logstash" {
  count = var.logging_enabled ? 1 : 0
  
  name       = "logstash"
  repository = "https://helm.elastic.co"
  chart      = "logstash"
  version    = "7.17.0"
  namespace  = "logging"
  
  values = [
    file("${path.module}/helm-values/logstash.yaml")
  ]
  
  depends_on = [helm_release.elasticsearch]
}

resource "helm_release" "kibana" {
  count = var.logging_enabled ? 1 : 0
  
  name       = "kibana"
  repository = "https://helm.elastic.co"
  chart      = "kibana"
  version    = "7.17.0"
  namespace  = "logging"
  
  values = [
    file("${path.module}/helm-values/kibana.yaml")
  ]
  
  depends_on = [helm_release.elasticsearch]
}

# Deploy PostgreSQL
resource "helm_release" "postgresql" {
  count = var.database_enabled ? 1 : 0
  
  name       = "postgresql"
  repository = "https://charts.bitnami.com/bitnami"
  chart      = "postgresql"
  version    = "12.0.0"
  namespace  = kubernetes_namespace.agar_server.metadata[0].name
  
  values = [
    templatefile("${path.module}/helm-values/postgresql.yaml", {
      environment = var.environment
      storage_class = kubernetes_storage_class.fast_ssd.metadata[0].name
    })
  ]
  
  depends_on = [kubernetes_secret.postgresql_credentials]
}

# Deploy Redis
resource "helm_release" "redis" {
  count = var.cache_enabled ? 1 : 0
  
  name       = "redis"
  repository = "https://charts.bitnami.com/bitnami"
  chart      = "redis"
  version    = "17.0.0"
  namespace  = kubernetes_namespace.agar_server.metadata[0].name
  
  values = [
    templatefile("${path.module}/helm-values/redis.yaml", {
      environment = var.environment
      storage_class = kubernetes_storage_class.fast_ssd.metadata[0].name
    })
  ]
  
  depends_on = [kubernetes_secret.redis_credentials]
}

# Deploy Agar Server
resource "helm_release" "agar_server" {
  name      = "agar-server"
  chart     = "../helm/agar-server"
  namespace = kubernetes_namespace.agar_server.metadata[0].name
  
  values = [
    file("../helm/agar-server/values-${var.environment}.yaml")
  ]
  
  set {
    name  = "global.environment"
    value = var.environment
  }
  
  set {
    name  = "image.tag"
    value = var.image_tag
  }
  
  set {
    name  = "ingress.hosts[0].host"
    value = var.domain_name
  }
  
  set {
    name  = "secrets.vault.address"
    value = var.vault_address
  }
  
  set {
    name  = "persistence.storageClass"
    value = kubernetes_storage_class.game_data.metadata[0].name
  }
  
  depends_on = [
    helm_release.argo_rollouts,
    helm_release.postgresql,
    helm_release.redis
  ]
}