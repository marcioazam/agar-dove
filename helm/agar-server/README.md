# Agar Server Helm Chart

This Helm chart deploys the Agar-lite Game Server with production-ready configurations including advanced deployment strategies, monitoring, security, and scalability features.

## Features

- **Multi-Environment Support**: Development, staging, and production configurations
- **Advanced Deployment Strategies**: Blue-Green, Canary, and Rolling Update deployments
- **Comprehensive Monitoring**: Prometheus metrics, Grafana dashboards, Jaeger tracing
- **Security Hardening**: Network policies, RBAC, secrets management with Vault
- **Auto-scaling**: Horizontal Pod Autoscaler with custom metrics
- **High Availability**: Pod disruption budgets, anti-affinity rules
- **Persistent Storage**: StatefulSet with persistent volume claims
- **Infrastructure as Code**: Terraform integration for complete infrastructure management

## Prerequisites

- Kubernetes 1.20+
- Helm 3.8+
- Argo Rollouts (for Blue-Green and Canary deployments)
- Prometheus Operator (for monitoring)
- HashiCorp Vault (for secrets management)

## Installation

### Quick Start (Development)

```bash
# Install with development values
helm install agar-server ./helm/agar-server \
  --namespace agar-lite \
  --create-namespace \
  --values ./helm/agar-server/values-development.yaml
```

### Staging Deployment

```bash
# Install with staging values
helm install agar-server ./helm/agar-server \
  --namespace agar-lite-staging \
  --create-namespace \
  --values ./helm/agar-server/values-staging.yaml \
  --set image.tag=staging-v1.0.0
```

### Production Deployment

```bash
# Install with production values
helm install agar-server ./helm/agar-server \
  --namespace agar-lite \
  --create-namespace \
  --values ./helm/agar-server/values-production.yaml \
  --set image.tag=1.0.0 \
  --set ingress.hosts[0].host=agar.yourdomain.com
```

## Configuration

### Deployment Strategies

#### Blue-Green Deployment (Default for Production)

```yaml
deployment:
  strategy: BlueGreen
  blueGreen:
    enabled: true
    autoPromotionEnabled: false
    scaleDownDelaySeconds: 120
```

#### Canary Deployment

```yaml
deployment:
  strategy: Canary
  canary:
    enabled: true
    maxWeight: 50
    steps:
      - setWeight: 10
      - pause: {duration: 2m}
      - setWeight: 50
```

#### Rolling Update

```yaml
deployment:
  strategy: RollingUpdate
  rollingUpdate:
    maxUnavailable: 25%
    maxSurge: 25%
```

### Environment-Specific Configurations

The chart includes pre-configured values for different environments:

- `values-development.yaml`: Minimal resources, no monitoring, NodePort service
- `values-staging.yaml`: Moderate resources, full monitoring, Blue-Green deployment
- `values-production.yaml`: Full resources, comprehensive monitoring, strict security

### Monitoring Configuration

```yaml
monitoring:
  enabled: true
  prometheus:
    enabled: true
    serviceMonitor:
      enabled: true
      interval: 15s
  grafana:
    enabled: true
    dashboards:
      enabled: true
  jaeger:
    enabled: true
    endpoint: "http://jaeger-collector:14268/api/traces"
```

### Security Configuration

```yaml
# Pod security context
pod:
  securityContext:
    runAsNonRoot: true
    runAsUser: 65532
    fsGroup: 65532

# Network policies
networkPolicy:
  enabled: true
  policyTypes:
    - Ingress
    - Egress

# Secrets management with Vault
secrets:
  vault:
    enabled: true
    address: "https://vault.example.com:8200"
    role: "agar-server"
```

### Auto-scaling Configuration

```yaml
autoscaling:
  enabled: true
  minReplicas: 3
  maxReplicas: 20
  targetCPUUtilizationPercentage: 70
  targetMemoryUtilizationPercentage: 80
  behavior:
    scaleDown:
      stabilizationWindowSeconds: 300
    scaleUp:
      stabilizationWindowSeconds: 60
```

## Upgrading

### Rolling Upgrade

```bash
helm upgrade agar-server ./helm/agar-server \
  --namespace agar-lite \
  --values ./helm/agar-server/values-production.yaml \
  --set image.tag=1.1.0
```

### Blue-Green Upgrade with Manual Promotion

```bash
# Deploy new version (blue-green will create preview service)
helm upgrade agar-server ./helm/agar-server \
  --namespace agar-lite \
  --values ./helm/agar-server/values-production.yaml \
  --set image.tag=1.1.0

# Monitor the deployment
kubectl argo rollouts get rollout agar-server -n agar-lite --watch

# Promote when ready
kubectl argo rollouts promote agar-server -n agar-lite
```

## Monitoring and Observability

### Accessing Dashboards

```bash
# Port-forward to Grafana
kubectl port-forward svc/grafana 3000:80 -n monitoring

# Port-forward to Prometheus
kubectl port-forward svc/prometheus-server 9090:80 -n monitoring

# Port-forward to Jaeger
kubectl port-forward svc/jaeger-query 16686:16686 -n monitoring
```

### Custom Metrics

The application exposes custom metrics:

- `agar_server_active_players`: Current number of active players
- `agar_server_game_events_total`: Total number of game events
- `agar_server_request_duration_seconds`: Request latency histogram
- `agar_server_memory_usage_bytes`: Memory usage in bytes

## Troubleshooting

### Check Pod Status

```bash
kubectl get pods -n agar-lite -l app.kubernetes.io/name=agar-server
```

### View Logs

```bash
kubectl logs -n agar-lite -l app.kubernetes.io/name=agar-server --tail=100
```

### Check Rollout Status

```bash
kubectl argo rollouts get rollout agar-server -n agar-lite
```

### Debug Network Issues

```bash
# Test service connectivity
kubectl run debug --image=busybox -it --rm --restart=Never -- nslookup agar-server.agar-lite.svc.cluster.local

# Check network policies
kubectl get networkpolicy -n agar-lite
```

### Check Resource Usage

```bash
kubectl top pods -n agar-lite -l app.kubernetes.io/name=agar-server
```

## Backup and Recovery

### Database Backup

```bash
# Manual backup
kubectl exec -n agar-lite postgresql-0 -- pg_dump -U agar_user agar_production > backup.sql

# Restore from backup
kubectl exec -i -n agar-lite postgresql-0 -- psql -U agar_user agar_production < backup.sql
```

### Persistent Volume Backup

```bash
# Create volume snapshot
kubectl create -f - <<EOF
apiVersion: snapshot.storage.k8s.io/v1
kind: VolumeSnapshot
metadata:
  name: agar-server-snapshot
  namespace: agar-lite
spec:
  source:
    persistentVolumeClaimName: data-agar-server-0
EOF
```

## Security Considerations

1. **Secrets Management**: Use HashiCorp Vault for all sensitive data
2. **Network Policies**: Restrict pod-to-pod communication
3. **RBAC**: Minimal required permissions for service accounts
4. **Pod Security**: Non-root containers with read-only root filesystem
5. **Image Security**: Use distroless base images and scan for vulnerabilities
6. **TLS**: Enable TLS for all external communications

## Performance Tuning

### Resource Optimization

```yaml
resources:
  requests:
    cpu: 500m
    memory: 512Mi
  limits:
    cpu: 2000m
    memory: 2Gi
```

### JVM Tuning (if applicable)

```yaml
env:
  - name: JAVA_OPTS
    value: "-Xmx1536m -Xms512m -XX:+UseG1GC"
```

### Database Connection Pooling

```yaml
config:
  database:
    maxConnections: 20
    connectionTimeout: 30s
    idleTimeout: 600s
```

## Contributing

1. Fork the repository
2. Create a feature branch
3. Make your changes
4. Test with all three environments
5. Submit a pull request

## License

This Helm chart is licensed under the MIT License. See LICENSE file for details.