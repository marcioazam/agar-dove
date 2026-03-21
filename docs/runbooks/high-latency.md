# High Latency Runbook

## Alert: HighLatency

**Severity:** Warning  
**Threshold:** 95th percentile latency > 1ms  
**Duration:** 2 minutes

## Immediate Actions

1. **Check current system load:**
   ```bash
   kubectl top pods -n agar-server
   kubectl top nodes
   ```

2. **Verify network connectivity:**
   ```bash
   kubectl exec -it deployment/agar-server -- ping 8.8.8.8
   ```

3. **Check recent deployments:**
   ```bash
   kubectl rollout history deployment/agar-server -n agar-server
   ```

## Investigation Steps

### 1. Check Application Metrics
- Review Grafana dashboard for latency trends
- Check if latency spike correlates with:
  - Increased player count
  - High memory usage
  - Network throughput spikes

### 2. System Resource Analysis
```bash
# Check CPU and memory usage
kubectl describe pods -n agar-server

# Check node resources
kubectl describe nodes

# Review resource limits
kubectl get pods -n agar-server -o yaml | grep -A 5 resources
```

### 3. Application Logs Analysis
```bash
# Check recent error logs
kubectl logs deployment/agar-server -n agar-server --tail=100 | grep ERROR

# Check for memory allocation issues
kubectl logs deployment/agar-server -n agar-server --tail=500 | grep -i "memory\|allocation\|gc"
```

## Common Causes & Solutions

### High Player Load
- **Symptom:** Latency increases with player count
- **Solution:** Scale horizontally
  ```bash
  kubectl scale deployment/agar-server --replicas=5 -n agar-server
  ```

### Memory Pressure
- **Symptom:** Latency spikes with high memory usage
- **Solution:** 
  - Check for memory leaks in application logs
  - Consider increasing memory limits
  - Restart pods if necessary

### Network Congestion
- **Symptom:** High network throughput correlates with latency
- **Solution:**
  - Check network policies
  - Review load balancer configuration
  - Consider traffic shaping

### Database Performance
- **Symptom:** Latency during database operations
- **Solution:**
  - Check database connection pool
  - Review slow query logs
  - Optimize database queries

## Escalation

If latency remains above threshold after 10 minutes:
1. Page on-call engineer
2. Consider rolling back recent deployments
3. Implement emergency scaling

## Prevention

- Monitor trends in Grafana dashboards
- Set up predictive scaling based on player count
- Regular performance testing
- Code review for performance regressions