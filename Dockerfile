# Multi-stage Docker build for Agar-lite Game Server
# Production-ready containerization with security hardening

# ============================================================================
# Build Stage - Full toolchain for compilation
# ============================================================================
FROM ubuntu:22.04 AS builder

# Set build arguments
ARG BUILD_TYPE=Release
ARG CMAKE_BUILD_PARALLEL_LEVEL=4

# Install build dependencies and security updates
RUN apt-get update && apt-get upgrade -y && \
    apt-get install -y --no-install-recommends \
    # Core build tools
    g++-12 \
    gcc-12 \
    cmake \
    ninja-build \
    make \
    pkg-config \
    # Libraries
    libboost-all-dev \
    libssl-dev \
    # Version control and utilities
    git \
    curl \
    ca-certificates \
    # Clean up to reduce layer size
    && apt-get clean \
    && rm -rf /var/lib/apt/lists/* \
    && rm -rf /tmp/* \
    && rm -rf /var/tmp/*

# Set compiler to GCC 12
ENV CC=gcc-12
ENV CXX=g++-12

# Create non-root build user for security
RUN groupadd -r builduser && useradd -r -g builduser builduser

# Set working directory
WORKDIR /app

# Copy source code with proper ownership
COPY --chown=builduser:builduser . .

# Switch to non-root user for build
USER builduser

# Configure and build the project
RUN cmake -B build \
    -DCMAKE_BUILD_TYPE=${BUILD_TYPE} \
    -DCMAKE_CXX_STANDARD=20 \
    -DCMAKE_CXX_STANDARD_REQUIRED=ON \
    -DBUILD_SERVER=ON \
    -DBUILD_TESTS=ON \
    -DBUILD_BENCHMARKS=OFF \
    -DCMAKE_INSTALL_PREFIX=/app/install \
    -GNinja

# Build the server
RUN cmake --build build --config ${BUILD_TYPE} --parallel ${CMAKE_BUILD_PARALLEL_LEVEL}

# Install to staging directory
RUN cmake --install build --config ${BUILD_TYPE}

# Create directory structure for production
RUN mkdir -p /app/production/{bin,config,certs} && \
    # Copy server binary
    cp build/bin/agar-server /app/production/bin/ || \
    cp build/server/agar-server /app/production/bin/ || \
    find build -name "agar-server" -executable -type f -exec cp {} /app/production/bin/ \; && \
    # Copy configuration templates
    cp -r config/* /app/production/config/ 2>/dev/null || true && \
    # Copy certificates directory structure
    cp -r certs/* /app/production/certs/ 2>/dev/null || true && \
    # Ensure binary exists and is executable
    chmod +x /app/production/bin/agar-server

# Verify binary was created
RUN ls -la /app/production/bin/ && \
    file /app/production/bin/agar-server && \
    ldd /app/production/bin/agar-server || echo "Static binary or missing dependencies"

# ============================================================================
# Production Stage - Distroless base for security and minimal attack surface
# ============================================================================
FROM gcr.io/distroless/cc-debian12:latest AS production

# Metadata labels for container registry
LABEL maintainer="Agar-lite Team" \
      version="1.0.0" \
      description="Agar-lite Game Server - Production Ready" \
      org.opencontainers.image.title="Agar-lite Game Server" \
      org.opencontainers.image.description="High-performance multiplayer game server" \
      org.opencontainers.image.vendor="Agar-lite" \
      org.opencontainers.image.licenses="MIT" \
      org.opencontainers.image.source="https://github.com/agar-lite/server"

# Copy application files from builder stage
COPY --from=builder --chown=nonroot:nonroot /app/production/bin/agar-server /usr/local/bin/agar-server
COPY --from=builder --chown=nonroot:nonroot /app/production/config/ /etc/agar-lite/
COPY --from=builder --chown=nonroot:nonroot /app/production/certs/ /etc/agar-lite/certs/

# Create necessary directories with proper permissions
USER root
RUN mkdir -p /var/lib/agar-lite /var/log/agar-lite /tmp/agar-lite && \
    chown -R nonroot:nonroot /var/lib/agar-lite /var/log/agar-lite /tmp/agar-lite && \
    chmod 755 /var/lib/agar-lite /var/log/agar-lite /tmp/agar-lite

# Switch to non-root user for security
USER nonroot

# Set working directory
WORKDIR /var/lib/agar-lite

# Expose ports
# 8080: Game server port
# 8081: Health check and metrics port
EXPOSE 8080 8081

# Environment variables
ENV AGAR_CONFIG_PATH=/etc/agar-lite/server-config.json \
    AGAR_LOG_LEVEL=INFO \
    AGAR_DATA_PATH=/var/lib/agar-lite \
    AGAR_CERT_PATH=/etc/agar-lite/certs

# Health check
HEALTHCHECK --interval=30s --timeout=10s --start-period=5s --retries=3 \
    CMD ["/usr/local/bin/agar-server", "--health-check"]

# Default command
ENTRYPOINT ["/usr/local/bin/agar-server"]
CMD ["--config", "/etc/agar-lite/server-config.json"]

# ============================================================================
# Development Stage - For development and debugging
# ============================================================================
FROM ubuntu:22.04 AS development

# Install runtime dependencies and debugging tools
RUN apt-get update && apt-get install -y --no-install-recommends \
    libboost-system1.74.0 \
    libboost-thread1.74.0 \
    libssl3 \
    gdb \
    strace \
    curl \
    netcat \
    && apt-get clean \
    && rm -rf /var/lib/apt/lists/*

# Copy application from builder
COPY --from=builder /app/production/ /app/

# Create non-root user
RUN groupadd -r agar && useradd -r -g agar -d /app -s /bin/bash agar && \
    chown -R agar:agar /app

USER agar
WORKDIR /app

EXPOSE 8080 8081

# Development entrypoint with debugging capabilities
ENTRYPOINT ["/app/bin/agar-server"]
CMD ["--config", "/app/config/server-config.json.template", "--debug"]