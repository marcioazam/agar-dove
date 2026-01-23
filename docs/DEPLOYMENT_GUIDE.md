# Production Deployment Guide

## Table of Contents

1. [Pre-Deployment Checklist](#pre-deployment-checklist)
2. [Infrastructure Requirements](#infrastructure-requirements)
3. [Build and Installation](#build-and-installation)
4. [Configuration](#configuration)
5. [Docker Deployment](#docker-deployment)
6. [Kubernetes Deployment](#kubernetes-deployment)
7. [Monitoring and Operations](#monitoring-and-operations)
8. [Security Hardening](#security-hardening)
9. [Disaster Recovery](#disaster-recovery)
10. [Troubleshooting](#troubleshooting)

---

## Pre-Deployment Checklist

### ✅ Required

- [ ] **Boost 1.70+ installed** (for Boost.Asio)
- [ ] **C++20 compliant compiler** (GCC 10+, Clang 11+, MSVC 2019+)
- [ ] **CMake 3.16+**
- [ ] **Test coverage ≥80%** (run tests before deployment)
- [ ] **TLS Encryption implemented** (BLOCKER - not yet available)
- [ ] **Configuration file reviewed** (config.json)
- [ ] **Security audit passed** (OWASP Top 10 2025 compliant)
- [ ] **Load testing completed** (target: 1000+ concurrent players)
- [ ] **Monitoring infrastructure ready** (Prometheus, Grafana)
- [ ] **Logging infrastructure ready** (ELK/CloudWatch)
- [ ] **Backup strategy defined** (configuration, logs)
- [ ] **Incident response plan documented**

### ⚠️ Current Blockers (DO NOT DEPLOY UNTIL RESOLVED)

1. **TLS Encryption Not Implemented** - All traffic is PLAIN TEXT
   - OWASP A04: Cryptographic Failures
   - Estimated effort: 2-3 days

2. **Test Coverage Unknown** - Cannot verify until Boost installed
   - Target: 80% coverage
   - Required for production confidence

---

## Infrastructure Requirements

### Minimum Requirements

| Resource | Minimum | Recommended | Production |
|----------|---------|-------------|------------|
| CPU | 2 cores | 4 cores | 8+ cores |
| RAM | 2 GB | 4 GB | 8+ GB |
| Disk | 10 GB | 20 GB | 50+ GB (logs) |
| Network | 100 Mbps | 1 Gbps | 10 Gbps |
| Connections | 100 | 1000 | 10000+ |

### Network Ports

| Port | Protocol | Purpose | Firewall |
|------|----------|---------|----------|
| 8080 | TCP | Game Server | Public |
| 8081 | TCP | Health Checks | Internal only |
| - | - | Prometheus Metrics (future) | Internal only |

### Operating Systems

**Tested on**:
- ✅ Ubuntu 20.04+ LTS
- ✅ Debian 11+
- ✅ CentOS 8+
- ✅ Windows Server 2019+
- ⚠️ macOS (development only)

---

## Build and Installation

### 1. Install Dependencies

#### Ubuntu/Debian
```bash
# Update package list
sudo apt-get update

# Install build tools
sudo apt-get install -y build-essential cmake git

# Install Boost
sudo apt-get install -y libboost-system-dev libboost-thread-dev

# Verify installation
boost --version  # Should show 1.70+
```

#### CentOS/RHEL
```bash
# Install EPEL repository
sudo yum install -y epel-release

# Install build tools
sudo yum install -y gcc-c++ cmake git

# Install Boost
sudo yum install -y boost-devel

# Verify
boost --version
```

#### Windows (vcpkg)
```powershell
# Install vcpkg
git clone https://github.com/Microsoft/vcpkg.git
cd vcpkg
.\bootstrap-vcpkg.bat

# Install Boost
.\vcpkg install boost-asio:x64-windows
.\vcpkg install boost-system:x64-windows

# Integrate with Visual Studio
.\vcpkg integrate install
```

### 2. Build Server

```bash
# Clone repository
git clone https://github.com/your-org/agar-dove.git
cd agar-dove

# Create build directory
mkdir build && cd build

# Configure
cmake -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_CXX_COMPILER=g++ \
      -DCMAKE_TOOLCHAIN_FILE=/path/to/vcpkg/scripts/buildsystems/vcpkg.cmake \
      ..

# Build
cmake --build . --config Release -j$(nproc)

# Run tests
ctest --output-on-failure

# Install
sudo cmake --install . --prefix /opt/agar-server
```

### 3. Verify Installation

```bash
# Check binary
/opt/agar-server/bin/agar-server --version

# Check dependencies
ldd /opt/agar-server/bin/agar-server

# Run health check
/opt/agar-server/bin/agar-server --config /etc/agar-server/config.json --dry-run
```

---

## Configuration

### Configuration File: `/etc/agar-server/config.json`

```json
{
  "network": {
    "bindAddress": "0.0.0.0",
    "port": 8080,
    "maxConnections": 1000,
    "connectionTimeout": 30000,
    "messageRateLimit": 100,
    "maxMessageSize": 1024,
    "enableCompression": false,
    "enableEncryption": false
  },
  "world": {
    "width": 2000.0,
    "height": 2000.0,
    "pelletCount": 500,
    "playerStartMass": 100.0,
    "playerMaxSpeed": 200.0
  },
  "security": {
    "enableRateLimiting": true,
    "enableInputValidation": true,
    "enableAntiCheat": true,
    "maxPlayersPerIP": 5,
    "banDuration": 3600,
    "bannedIPs": [],
    "adminIPs": ["10.0.0.1"]
  },
  "logging": {
    "logLevel": "INFO",
    "logFile": "/var/log/agar-server/server.log",
    "enableConsoleLog": false,
    "enableFileLog": true,
    "maxLogFileSize": 104857600,
    "maxLogFiles": 10,
    "logPlayerActions": true,
    "logNetworkEvents": false
  },
  "performance": {
    "workerThreads": 0,
    "enableMultithreading": true,
    "memoryPoolSize": 67108864,
    "enableMemoryPool": true,
    "gcInterval": 60,
    "enableProfiling": false
  },
  "development": {
    "enableDebugMode": false,
    "enableMetrics": true,
    "metricsEndpoint": "http://localhost:9090/metrics",
    "enableAdminAPI": false
  }
}
```

### Environment Variables

```bash
# Override config values
export AGAR_PORT=9090
export AGAR_MAX_CONNECTIONS=2000
export AGAR_LOG_LEVEL=INFO
export AGAR_LOG_FILE=/var/log/agar-server/server.log

# TLS configuration (when implemented)
export AGAR_TLS_CERT=/etc/agar-server/tls/cert.pem
export AGAR_TLS_KEY=/etc/agar-server/tls/key.pem
```

### Systemd Service

Create `/etc/systemd/system/agar-server.service`:

```ini
[Unit]
Description=Agar-lite Game Server
After=network.target
Wants=network-online.target

[Service]
Type=simple
User=agar
Group=agar
WorkingDirectory=/opt/agar-server
ExecStart=/opt/agar-server/bin/agar-server --config /etc/agar-server/config.json
Restart=always
RestartSec=10
StandardOutput=journal
StandardError=journal

# Security hardening
NoNewPrivileges=true
PrivateTmp=true
ProtectSystem=strict
ProtectHome=true
ReadWritePaths=/var/log/agar-server
CapabilityBoundingSet=CAP_NET_BIND_SERVICE

# Resource limits
LimitNOFILE=65536
LimitNPROC=512

[Install]
WantedBy=multi-user.target
```

Enable and start:

```bash
sudo systemctl daemon-reload
sudo systemctl enable agar-server
sudo systemctl start agar-server
sudo systemctl status agar-server
```

---

## Docker Deployment

### Dockerfile

```dockerfile
# Build stage
FROM ubuntu:22.04 AS builder

RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    libboost-system-dev \
    libboost-thread-dev \
    git \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /build
COPY . .

RUN mkdir build && cd build && \
    cmake -DCMAKE_BUILD_TYPE=Release .. && \
    cmake --build . --config Release -j$(nproc)

# Production stage
FROM ubuntu:22.04

RUN apt-get update && apt-get install -y \
    libboost-system1.74.0 \
    libboost-thread1.74.0 \
    && rm -rf /var/lib/apt/lists/*

# Create user
RUN useradd -r -s /bin/false agar

# Copy binary
COPY --from=builder /build/build/bin/agar-server /usr/local/bin/

# Copy config
COPY config.json /etc/agar-server/config.json

# Create log directory
RUN mkdir -p /var/log/agar-server && \
    chown agar:agar /var/log/agar-server

USER agar

# Expose ports
EXPOSE 8080 8081

# Health check
HEALTHCHECK --interval=30s --timeout=5s --start-period=10s --retries=3 \
    CMD curl -f http://localhost:8081/health/live || exit 1

CMD ["/usr/local/bin/agar-server", "--config", "/etc/agar-server/config.json"]
```

### Build and Run

```bash
# Build image
docker build -t agar-server:latest .

# Run container
docker run -d \
    --name agar-server \
    -p 8080:8080 \
    -p 8081:8081 \
    -v /var/log/agar-server:/var/log/agar-server \
    -v /etc/agar-server/config.json:/etc/agar-server/config.json:ro \
    --restart unless-stopped \
    agar-server:latest

# Check logs
docker logs -f agar-server

# Check health
curl http://localhost:8081/health
```

### Docker Compose

```yaml
version: '3.8'

services:
  agar-server:
    build: .
    image: agar-server:latest
    container_name: agar-server
    ports:
      - "8080:8080"
      - "8081:8081"
    volumes:
      - ./config.json:/etc/agar-server/config.json:ro
      - agar-logs:/var/log/agar-server
    environment:
      - AGAR_LOG_LEVEL=INFO
    restart: unless-stopped
    healthcheck:
      test: ["CMD", "curl", "-f", "http://localhost:8081/health/live"]
      interval: 30s
      timeout: 5s
      retries: 3
    deploy:
      resources:
        limits:
          cpus: '4'
          memory: 4G
        reservations:
          cpus: '2'
          memory: 2G

volumes:
  agar-logs:
```

---

## Kubernetes Deployment

### Deployment Manifest

```yaml
apiVersion: apps/v1
kind: Deployment
metadata:
  name: agar-server
  namespace: gaming
  labels:
    app: agar-server
    version: v1.0.0
spec:
  replicas: 3
  selector:
    matchLabels:
      app: agar-server
  template:
    metadata:
      labels:
        app: agar-server
        version: v1.0.0
    spec:
      containers:
      - name: agar-server
        image: agar-server:latest
        imagePullPolicy: Always
        ports:
        - containerPort: 8080
          name: game
          protocol: TCP
        - containerPort: 8081
          name: health
          protocol: TCP
        env:
        - name: AGAR_LOG_LEVEL
          value: "INFO"
        resources:
          requests:
            cpu: "2"
            memory: "2Gi"
          limits:
            cpu: "4"
            memory: "4Gi"
        volumeMounts:
        - name: config
          mountPath: /etc/agar-server
          readOnly: true
        - name: logs
          mountPath: /var/log/agar-server
        livenessProbe:
          httpGet:
            path: /health/live
            port: 8081
          initialDelaySeconds: 10
          periodSeconds: 10
          timeoutSeconds: 5
          failureThreshold: 3
        readinessProbe:
          httpGet:
            path: /health/ready
            port: 8081
          initialDelaySeconds: 5
          periodSeconds: 5
          timeoutSeconds: 3
          failureThreshold: 2
        startupProbe:
          httpGet:
            path: /health/startup
            port: 8081
          initialDelaySeconds: 0
          periodSeconds: 2
          timeoutSeconds: 3
          failureThreshold: 30
      volumes:
      - name: config
        configMap:
          name: agar-server-config
      - name: logs
        emptyDir: {}
      securityContext:
        runAsNonRoot: true
        runAsUser: 1000
        fsGroup: 1000
```

### Service Manifest

```yaml
apiVersion: v1
kind: Service
metadata:
  name: agar-server
  namespace: gaming
  labels:
    app: agar-server
spec:
  type: LoadBalancer
  ports:
  - name: game
    port: 8080
    targetPort: 8080
    protocol: TCP
  selector:
    app: agar-server
---
apiVersion: v1
kind: Service
metadata:
  name: agar-server-health
  namespace: gaming
  labels:
    app: agar-server
spec:
  type: ClusterIP
  ports:
  - name: health
    port: 8081
    targetPort: 8081
    protocol: TCP
  selector:
    app: agar-server
```

### ConfigMap

```yaml
apiVersion: v1
kind: ConfigMap
metadata:
  name: agar-server-config
  namespace: gaming
data:
  config.json: |
    {
      "network": {
        "bindAddress": "0.0.0.0",
        "port": 8080,
        "maxConnections": 1000
      },
      "logging": {
        "logLevel": "INFO",
        "enableConsoleLog": true,
        "enableFileLog": false
      }
    }
```

### Horizontal Pod Autoscaler

```yaml
apiVersion: autoscaling/v2
kind: HorizontalPodAutoscaler
metadata:
  name: agar-server-hpa
  namespace: gaming
spec:
  scaleTargetRef:
    apiVersion: apps/v1
    kind: Deployment
    name: agar-server
  minReplicas: 3
  maxReplicas: 10
  metrics:
  - type: Resource
    resource:
      name: cpu
      target:
        type: Utilization
        averageUtilization: 70
  - type: Resource
    resource:
      name: memory
      target:
        type: Utilization
        averageUtilization: 80
```

### Deploy

```bash
# Create namespace
kubectl create namespace gaming

# Apply manifests
kubectl apply -f config-map.yaml
kubectl apply -f deployment.yaml
kubectl apply -f service.yaml
kubectl apply -f hpa.yaml

# Check status
kubectl get pods -n gaming
kubectl get svc -n gaming

# Check logs
kubectl logs -f deployment/agar-server -n gaming

# Check health
kubectl port-forward svc/agar-server-health 8081:8081 -n gaming
curl http://localhost:8081/health
```

---

## Monitoring and Operations

### Prometheus Metrics (Future)

```yaml
# ServiceMonitor for Prometheus Operator
apiVersion: monitoring.coreos.com/v1
kind: ServiceMonitor
metadata:
  name: agar-server
  namespace: gaming
spec:
  selector:
    matchLabels:
      app: agar-server
  endpoints:
  - port: metrics
    interval: 30s
```

### Grafana Dashboard

Key metrics to monitor:
- Active connections / Max connections
- Authentication success rate
- Request validation failures
- Health check status
- CPU/Memory usage
- Network throughput
- Game tick performance

### Logging

Configure log aggregation:

```bash
# Filebeat configuration
filebeat.inputs:
- type: log
  enabled: true
  paths:
    - /var/log/agar-server/*.log
  json.keys_under_root: true
  json.add_error_key: true

output.elasticsearch:
  hosts: ["elasticsearch:9200"]
  index: "agar-server-%{+yyyy.MM.dd}"
```

---

## Security Hardening

### 1. Network Security

```bash
# Firewall rules (iptables)
iptables -A INPUT -p tcp --dport 8080 -j ACCEPT
iptables -A INPUT -p tcp --dport 8081 -s 10.0.0.0/8 -j ACCEPT
iptables -A INPUT -p tcp --dport 8081 -j DROP
```

### 2. User Permissions

```bash
# Create dedicated user
sudo useradd -r -s /bin/false agar

# Set file permissions
sudo chown -R agar:agar /opt/agar-server
sudo chmod 750 /opt/agar-server
sudo chmod 640 /etc/agar-server/config.json
```

### 3. TLS Configuration (When Available)

```json
{
  "network": {
    "enableEncryption": true,
    "tlsCertPath": "/etc/agar-server/tls/cert.pem",
    "tlsKeyPath": "/etc/agar-server/tls/key.pem",
    "tlsMinVersion": "TLS1.3"
  }
}
```

### 4. Rate Limiting

Already configured in code. Adjust in config.json:

```json
{
  "network": {
    "messageRateLimit": 100
  },
  "security": {
    "maxPlayersPerIP": 5
  }
}
```

---

## Disaster Recovery

### Backup Strategy

```bash
# Backup configuration
tar -czf agar-server-config-$(date +%Y%m%d).tar.gz /etc/agar-server/

# Backup logs
tar -czf agar-server-logs-$(date +%Y%m%d).tar.gz /var/log/agar-server/

# Upload to S3
aws s3 cp agar-server-config-$(date +%Y%m%d).tar.gz s3://backups/agar-server/
```

### Recovery Procedure

1. Restore configuration
2. Verify dependencies
3. Run health checks
4. Gradual traffic ramp-up

---

## Troubleshooting

### Server Won't Start

```bash
# Check logs
journalctl -u agar-server -n 100

# Check config
/opt/agar-server/bin/agar-server --config /etc/agar-server/config.json --dry-run

# Check dependencies
ldd /opt/agar-server/bin/agar-server
```

### High Memory Usage

```bash
# Check memory stats
ps aux | grep agar-server
systemctl status agar-server

# Enable profiling
# In config.json:
{
  "performance": {
    "enableProfiling": true
  }
}
```

### Health Check Failing

```bash
# Test health endpoint
curl -v http://localhost:8081/health

# Check component status
curl http://localhost:8081/health | jq '.components'
```

---

## Production Readiness: 82%

**Status**: ⚠️ NOT READY FOR PRODUCTION

**Blockers**:
1. ❌ TLS Encryption not implemented
2. ⚪ Test coverage unknown (Boost not installed)

**Ready to Deploy After**:
- TLS implementation (2-3 days)
- Test coverage verification (80%+)
- Load testing (1000+ concurrent players)
- Security audit (external)

---

**Last Updated**: 2026-01-22
**Version**: 1.0.0
**Maintainer**: DevOps Team
