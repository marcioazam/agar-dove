# Database Recovery Runbook

## Overview
This runbook covers procedures for database failures, data corruption, and recovery scenarios for the Agar-lite PostgreSQL database.

## Alert Triggers
- Database connection failures
- Replication lag > 30 seconds
- Disk space < 20%
- High CPU/Memory usage
- Data integrity errors

## Severity Classification

| Severity | Condition | Response Time |
|----------|-----------|---------------|
| P1 | Database down/unreachable | Immediate |
| P2 | Data corruption detected | 15 minutes |
| P3 | Performance degradation | 30 minutes |
| P4 | Replication lag | 1 hour |

## Immediate Actions (First 5 minutes)

### 1. Assess Database Status
```bash
# Check PostgreSQL pod status
kubectl get pods -n agar-lite -l app=postgres

# Check database connectivity
kubectl exec -it postgres-0 -n agar-lite -- pg_isready -h localhost -p 5432

# Check replication status
kubectl exec -it postgres-0 -n agar-lite -- psql -U postgres -c "SELECT * FROM pg_stat_replication;"

# Check disk space
kubectl exec -it postgres-0 -n agar-lite -- df -h /var/lib/postgresql/data
```

### 2. Assess Application Impact
```bash
# Check if application can connect
kubectl logs -l app=agar-server -n agar-lite --tail=50 | grep -i "database\|postgres\|connection"

# Check connection pool status
curl -s http://agar-server.agar-lite.svc:8081/metrics | grep db_pool
```

### 3. Notify Stakeholders
- Post in #database-incidents channel
- Page DBA on-call for P1/P2
- Update status page

## Common Failure Scenarios

### Scenario 1: Database Pod Crash

**Symptoms:** Pod in CrashLoopBackOff, connection refused

**Diagnosis:**
```bash
# Check pod events
kubectl describe pod postgres-0 -n agar-lite

# Check logs
kubectl logs postgres-0 -n agar-lite --previous

# Check PVC status
kubectl get pvc -n agar-lite -l app=postgres
```

**Resolution:**
```bash
# If PVC is healthy, delete pod to trigger recreation
kubectl delete pod postgres-0 -n agar-lite

# Wait for pod to be ready
kubectl wait --for=condition=ready pod/postgres-0 -n agar-lite --timeout=300s

# Verify database is up
kubectl exec -it postgres-0 -n agar-lite -- pg_isready
```

### Scenario 2: Disk Space Exhausted

**Symptoms:** Write failures, "no space left on device"

**Immediate Mitigation:**
```bash
# Check disk usage
kubectl exec -it postgres-0 -n agar-lite -- du -sh /var/lib/postgresql/data/*

# Clean up WAL files (if safe)
kubectl exec -it postgres-0 -n agar-lite -- psql -U postgres -c "SELECT pg_switch_wal();"

# Vacuum full (CAUTION: locks tables)
# Only during maintenance window
kubectl exec -it postgres-0 -n agar-lite -- psql -U postgres -d agar_game -c "VACUUM FULL;"
```

**Long-term Fix:**
```bash
# Resize PVC (if storage class supports it)
kubectl patch pvc postgres-data -n agar-lite -p '{"spec":{"resources":{"requests":{"storage":"200Gi"}}}}'

# Or add new volume and migrate
```

### Scenario 3: Replication Lag

**Symptoms:** Read replicas returning stale data

**Diagnosis:**
```bash
# Check lag on primary
kubectl exec -it postgres-0 -n agar-lite -- psql -U postgres -c "
SELECT client_addr, state, sent_lsn, write_lsn, flush_lsn, replay_lsn,
       (extract(epoch from now()) - extract(epoch from replay_lag))::int as lag_seconds
FROM pg_stat_replication;"

# Check replica status
kubectl exec -it postgres-1 -n agar-lite -- psql -U postgres -c "
SELECT pg_last_wal_receive_lsn(), pg_last_wal_replay_lsn(),
       extract(epoch from now() - pg_last_xact_replay_timestamp())::int as lag_seconds;"
```

**Resolution:**
```bash
# If replica is too far behind, consider rebuild
kubectl delete pod postgres-1 -n agar-lite

# Monitor rebuild progress
watch kubectl logs postgres-1 -n agar-lite
```

### Scenario 4: Data Corruption

**Symptoms:** Checksum errors, invalid pages, inconsistent data

**CRITICAL: DO NOT WRITE TO DATABASE**

**Immediate Actions:**
```bash
# 1. Stop application writes
kubectl scale deployment/agar-server -n agar-lite --replicas=0

# 2. Take database offline for analysis
kubectl exec -it postgres-0 -n agar-lite -- psql -U postgres -c "
SELECT datname FROM pg_database WHERE datname = 'agar_game';"

# 3. Check for corruption
kubectl exec -it postgres-0 -n agar-lite -- pg_amcheck -d agar_game --all
```

## Recovery Procedures

### Point-in-Time Recovery (PITR)

Use when: Data corruption, accidental deletion, need to restore to specific time

```bash
# 1. Identify recovery target time
TARGET_TIME="2024-01-15 14:30:00 UTC"

# 2. Create recovery pod
cat <<EOF | kubectl apply -f -
apiVersion: v1
kind: Pod
metadata:
  name: postgres-recovery
  namespace: agar-lite
spec:
  containers:
  - name: postgres
    image: postgres:16
    command: ["sleep", "infinity"]
    volumeMounts:
    - name: backup
      mountPath: /backup
    - name: recovery
      mountPath: /var/lib/postgresql/data
  volumes:
  - name: backup
    persistentVolumeClaim:
      claimName: postgres-backup
  - name: recovery
    emptyDir: {}
EOF

# 3. Restore base backup
kubectl exec -it postgres-recovery -n agar-lite -- bash -c "
  pg_restore -U postgres -d agar_game /backup/latest/base.tar
"

# 4. Configure recovery
kubectl exec -it postgres-recovery -n agar-lite -- bash -c "
cat > /var/lib/postgresql/data/recovery.conf <<EOL
restore_command = 'cp /backup/wal/%f %p'
recovery_target_time = '$TARGET_TIME'
recovery_target_action = 'promote'
EOL
"

# 5. Start recovery
kubectl exec -it postgres-recovery -n agar-lite -- pg_ctl start

# 6. Verify data
kubectl exec -it postgres-recovery -n agar-lite -- psql -U postgres -d agar_game -c "
SELECT COUNT(*) FROM players;
SELECT MAX(created_at) FROM game_sessions;"
```

### Restore from Backup

Use when: Complete database failure, need fresh start

```bash
# 1. List available backups
kubectl exec -it backup-manager -n agar-lite -- ls -la /backups/

# 2. Stop application
kubectl scale deployment/agar-server -n agar-lite --replicas=0

# 3. Delete corrupted data (DANGER)
kubectl exec -it postgres-0 -n agar-lite -- rm -rf /var/lib/postgresql/data/*

# 4. Restore from backup
kubectl exec -it postgres-0 -n agar-lite -- pg_restore \
  -U postgres \
  -d postgres \
  --create \
  /backups/agar_game_20240115.dump

# 5. Verify restore
kubectl exec -it postgres-0 -n agar-lite -- psql -U postgres -d agar_game -c "
SELECT table_name, n_live_tup
FROM pg_stat_user_tables
ORDER BY n_live_tup DESC;"

# 6. Restart application
kubectl scale deployment/agar-server -n agar-lite --replicas=3
```

### Failover to Replica

Use when: Primary database unrecoverable, replica available

```bash
# 1. Verify replica is up-to-date
kubectl exec -it postgres-1 -n agar-lite -- psql -U postgres -c "
SELECT pg_is_in_recovery(),
       pg_last_wal_receive_lsn(),
       pg_last_wal_replay_lsn();"

# 2. Promote replica
kubectl exec -it postgres-1 -n agar-lite -- pg_ctl promote

# 3. Update service to point to new primary
kubectl patch service postgres -n agar-lite -p '{"spec":{"selector":{"statefulset.kubernetes.io/pod-name":"postgres-1"}}}'

# 4. Verify application connectivity
kubectl logs -l app=agar-server -n agar-lite --tail=20 | grep -i connect

# 5. Schedule rebuild of old primary as new replica
```

## Backup Verification

Regular backup testing (run weekly):

```bash
# 1. Create test namespace
kubectl create namespace backup-test

# 2. Deploy test database
# ... deploy postgres to backup-test namespace

# 3. Restore latest backup
kubectl exec -it postgres-test -n backup-test -- pg_restore \
  -U postgres -d agar_game /backups/latest.dump

# 4. Run data integrity checks
kubectl exec -it postgres-test -n backup-test -- psql -U postgres -d agar_game -c "
-- Check row counts match production
SELECT 'players' as table_name, count(*) FROM players
UNION ALL
SELECT 'game_sessions', count(*) FROM game_sessions
UNION ALL
SELECT 'scores', count(*) FROM scores;"

# 5. Cleanup
kubectl delete namespace backup-test
```

## Monitoring Queries

```sql
-- Active connections
SELECT count(*) FROM pg_stat_activity WHERE state = 'active';

-- Long running queries
SELECT pid, now() - pg_stat_activity.query_start AS duration, query
FROM pg_stat_activity
WHERE (now() - pg_stat_activity.query_start) > interval '5 minutes';

-- Lock monitoring
SELECT blocked_locks.pid AS blocked_pid,
       blocking_locks.pid AS blocking_pid,
       blocked_activity.usename AS blocked_user,
       blocking_activity.usename AS blocking_user
FROM pg_catalog.pg_locks blocked_locks
JOIN pg_catalog.pg_locks blocking_locks ON blocking_locks.locktype = blocked_locks.locktype
JOIN pg_catalog.pg_stat_activity blocked_activity ON blocked_activity.pid = blocked_locks.pid
JOIN pg_catalog.pg_stat_activity blocking_activity ON blocking_activity.pid = blocking_locks.pid
WHERE NOT blocked_locks.granted;

-- Table bloat
SELECT schemaname, tablename, pg_size_pretty(pg_total_relation_size(schemaname||'.'||tablename))
FROM pg_tables
WHERE schemaname = 'public'
ORDER BY pg_total_relation_size(schemaname||'.'||tablename) DESC
LIMIT 10;
```

## Escalation Path

| Level | Contact | When |
|-------|---------|------|
| L1 | On-call DBA | Initial response |
| L2 | Senior DBA | Data corruption |
| L3 | Database Team Lead | Extended outage |
| L4 | VP Engineering | Data loss risk |

## Related Runbooks
- [Deployment Failure](./deployment-failure.md)
- [High Latency](./high-latency.md)
- [Security Incident](./security-incident.md)
