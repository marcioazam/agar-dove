# Deployment Failure Runbook

## Overview
This runbook covers procedures for handling failed deployments in the Agar-lite game server.

## Alert Triggers
- CI/CD pipeline failure
- Kubernetes deployment rollout failure
- Health check failures post-deployment
- Service degradation after deployment

## Severity Classification

| Severity | Condition | Response Time |
|----------|-----------|---------------|
| P1 | Production down | Immediate |
| P2 | Production degraded | 15 minutes |
| P3 | Staging failure | 1 hour |
| P4 | Development failure | 4 hours |

## Immediate Actions (First 5 minutes)

### 1. Assess Impact
```bash
# Check deployment status
kubectl get deployments -n agar-lite
kubectl get pods -n agar-lite -o wide

# Check recent events
kubectl get events -n agar-lite --sort-by='.lastTimestamp' | tail -20

# Check service health
curl -s http://localhost:8081/health/live
curl -s http://localhost:8081/health/ready
```

### 2. Initiate Rollback (If Production)
```bash
# Rollback to previous version
kubectl rollout undo deployment/agar-server -n agar-lite

# Verify rollback
kubectl rollout status deployment/agar-server -n agar-lite

# Check pods are healthy
kubectl get pods -n agar-lite -l app=agar-server
```

### 3. Notify Stakeholders
- Post in #incidents Slack channel
- Page on-call if P1/P2
- Update status page

## Investigation Steps

### Check Deployment Logs
```bash
# Get logs from failed pods
kubectl logs -l app=agar-server -n agar-lite --previous

# Get deployment events
kubectl describe deployment/agar-server -n agar-lite

# Check for OOM kills
kubectl get pods -n agar-lite -o jsonpath='{range .items[*]}{.metadata.name}{"\t"}{.status.containerStatuses[*].lastState.terminated.reason}{"\n"}{end}'
```

### Common Failure Patterns

#### Image Pull Failure
**Symptoms:** `ImagePullBackOff` or `ErrImagePull`

**Resolution:**
```bash
# Verify image exists
docker manifest inspect ghcr.io/agar-lite/server:$TAG

# Check image pull secrets
kubectl get secret regcred -n agar-lite -o yaml

# Update image pull secret if expired
kubectl delete secret regcred -n agar-lite
kubectl create secret docker-registry regcred ...
```

#### Resource Constraints
**Symptoms:** `Pending` pods, `Insufficient cpu/memory`

**Resolution:**
```bash
# Check node resources
kubectl describe nodes | grep -A 5 "Allocated resources"

# Scale down non-critical workloads
kubectl scale deployment/analytics --replicas=0 -n agar-lite

# Request cluster autoscaler
kubectl get nodes
```

#### Configuration Errors
**Symptoms:** `CrashLoopBackOff`, config-related error logs

**Resolution:**
```bash
# Validate ConfigMap
kubectl get configmap agar-config -n agar-lite -o yaml

# Check environment variables
kubectl exec -it deploy/agar-server -n agar-lite -- env | grep AGAR

# Validate secrets
kubectl get secret agar-secrets -n agar-lite
```

#### Health Check Failures
**Symptoms:** `Liveness probe failed`, `Readiness probe failed`

**Resolution:**
```bash
# Check health endpoints manually
kubectl exec -it deploy/agar-server -n agar-lite -- curl localhost:8081/health/live
kubectl exec -it deploy/agar-server -n agar-lite -- curl localhost:8081/health/ready

# Check probe configuration
kubectl get deployment/agar-server -n agar-lite -o jsonpath='{.spec.template.spec.containers[0].livenessProbe}'
```

### Database Migration Failures

If deployment includes database migrations:

```bash
# Check migration job status
kubectl get jobs -n agar-lite | grep migration

# Get migration logs
kubectl logs job/db-migration-$VERSION -n agar-lite

# Manual rollback if needed (DANGEROUS - backup first!)
kubectl exec -it deploy/postgres -n agar-lite -- psql -U agar -d agar_game -c "SELECT * FROM schema_migrations ORDER BY version DESC LIMIT 5;"
```

## Recovery Procedures

### Full Rollback
```bash
# Rollback deployment
kubectl rollout undo deployment/agar-server -n agar-lite

# Verify rollback completed
kubectl rollout status deployment/agar-server -n agar-lite --timeout=300s

# Check application health
for i in {1..10}; do
  curl -s http://agar-server.agar-lite.svc:8081/health/live && echo "Health check $i passed" && break
  sleep 5
done
```

### Partial Recovery (Single Pod)
```bash
# Delete problematic pod
kubectl delete pod <pod-name> -n agar-lite

# Wait for replacement
kubectl wait --for=condition=ready pod -l app=agar-server -n agar-lite --timeout=120s
```

### Blue-Green Deployment Recovery
```bash
# Switch traffic back to blue
kubectl patch service agar-server -n agar-lite -p '{"spec":{"selector":{"version":"blue"}}}'

# Scale down green
kubectl scale deployment/agar-server-green -n agar-lite --replicas=0
```

## Post-Incident Actions

### Documentation
1. Create incident report in Confluence
2. Document root cause
3. Update runbooks if needed
4. Schedule post-mortem (P1/P2 only)

### Prevention
1. Review CI/CD pipeline for gaps
2. Enhance testing coverage
3. Update canary deployment thresholds
4. Review monitoring and alerting

## Escalation Path

| Level | Contact | When |
|-------|---------|------|
| L1 | On-call SRE | Initial response |
| L2 | Platform Team Lead | >30min unresolved |
| L3 | Engineering Director | P1 >1hr |
| L4 | CTO | Extended outage |

## Related Runbooks
- [High Latency](./high-latency.md)
- [Database Recovery](./database-recovery.md)
- [Security Incident](./security-incident.md)
- [SLA Breach](./sla-breach.md)

## Contacts
- Platform Team: #platform-team
- On-call: PagerDuty rotation
- Status Page: status.agar-lite.io
