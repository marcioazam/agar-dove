# SLA Breach Runbook

## Alert: SLABreach

**Severity:** Critical  
**Threshold:** Availability < 99.9%  
**Duration:** 5 minutes

## Immediate Actions (< 5 minutes)

1. **Declare incident:**
   ```bash
   # Create incident in monitoring system
   curl -X POST "${INCIDENT_WEBHOOK}" -d '{"title":"SLA Breach","severity":"critical"}'
   ```

2. **Check service health:**
   ```bash
   kubectl get pods -n agar-server
   kubectl get services -n agar-server
   kubectl get ingress -n agar-server
   ```

3. **Verify load balancer status:**
   ```bash
   # Check external load balancer
   curl -I https://api.agar-server.com/health
   
   # Check internal services
   kubectl exec -it deployment/agar-server -- curl -I http://localhost:8080/health
   ```

## Investigation Steps (5-15 minutes)

### 1. Service Availability Check
```bash
# Check all pods status
kubectl get pods -n agar-server -o wide

# Check recent pod restarts
kubectl get pods -n agar-server --sort-by='.status.containerStatuses[0].restartCount'

# Check pod logs for crashes
kubectl logs deployment/agar-server -n agar-server --previous
```

### 2. Infrastructure Health
```bash
# Check node status
kubectl get nodes

# Check cluster events
kubectl get events -n agar-server --sort-by='.lastTimestamp'

# Check resource constraints
kubectl top pods -n agar-server
kubectl describe nodes | grep -A 5 "Resource Requests"
```

### 3. Network Connectivity
```bash
# Test external connectivity
curl -v https://api.agar-server.com/health

# Test internal service mesh
kubectl exec -it deployment/agar-server -- nslookup agar-server-service

# Check ingress controller
kubectl logs -n ingress-nginx deployment/nginx-ingress-controller
```

## Root Cause Analysis

### Common SLA Breach Causes

1. **Pod Crashes/Restarts**
   - Check application logs for exceptions
   - Review resource limits and usage
   - Verify health check configurations

2. **Network Issues**
   - DNS resolution problems
   - Load balancer misconfigurations
   - Service mesh connectivity issues

3. **Resource Exhaustion**
   - CPU throttling
   - Memory pressure causing OOMKills
   - Storage I/O bottlenecks

4. **External Dependencies**
   - Database connectivity issues
   - Third-party service outages
   - Certificate expiration

## Recovery Actions

### Immediate Recovery (< 15 minutes)
```bash
# Scale up replicas for redundancy
kubectl scale deployment/agar-server --replicas=10 -n agar-server

# Restart unhealthy pods
kubectl rollout restart deployment/agar-server -n agar-server

# Check and fix ingress issues
kubectl describe ingress -n agar-server
```

### Emergency Rollback
```bash
# Rollback to previous version if recent deployment
kubectl rollout undo deployment/agar-server -n agar-server

# Verify rollback success
kubectl rollout status deployment/agar-server -n agar-server
```

### Traffic Rerouting
```bash
# Route traffic to backup region (if available)
kubectl patch ingress agar-server-ingress -n agar-server -p '{"spec":{"rules":[{"host":"api.agar-server.com","http":{"paths":[{"path":"/","backend":{"serviceName":"agar-server-backup","servicePort":8080}}]}}]}}'
```

## Communication

### Internal Communication
1. Update incident channel: `#incident-response`
2. Notify stakeholders via automated alerts
3. Update status page: https://status.agar-server.com

### External Communication
```bash
# Update status page
curl -X POST "${STATUS_PAGE_API}" \
  -H "Authorization: Bearer ${STATUS_TOKEN}" \
  -d '{"status":"investigating","message":"Investigating service availability issues"}'
```

## Post-Incident Actions

1. **Document timeline** in incident report
2. **Calculate actual downtime** and SLA impact
3. **Schedule post-mortem** within 24 hours
4. **Implement preventive measures** based on root cause
5. **Update runbooks** with lessons learned

## SLA Recovery

- **Current SLA:** 99.9% (43.2 minutes downtime/month)
- **Recovery time needed:** Calculate based on actual downtime
- **Customer communication:** Required if downtime > 30 minutes

## Prevention Measures

1. **Chaos Engineering:** Regular failure injection testing
2. **Circuit Breakers:** Implement for external dependencies  
3. **Multi-Region:** Deploy across multiple availability zones
4. **Monitoring:** Enhanced alerting for early detection
5. **Capacity Planning:** Proactive scaling based on trends