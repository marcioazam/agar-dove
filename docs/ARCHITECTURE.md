# Agar-dove Architecture

> Last updated: 2026-03-21 — reflects the actual running codebase.

## Overview

Agar-dove is a multiplayer agar.io-style game built with C++20. It consists of:

- **Server** (`server/main.cpp`) — Boost.Asio TCP server with TLS, authentication, health checks, and an inline game state manager.
- **Client** (`client/`) — SDL2 desktop client with ASIO networking, entity interpolation, and 60 FPS rendering.
- **Shared** (`shared/`) — Canonical type definitions and wire protocol used by both.

## Type Hierarchy (Single Source of Truth)

```
shared/types.hpp          ← CANONICAL: Vec2, BoundingBox, EntityType, ClientId
  ├── shared/protocol.hpp ← Wire protocol structs (JoinRequest, SnapshotDelta, etc.)
  ├── shared/math.hpp     ← Client math utils (re-exports Vec2 as math::Vec2)
  ├── include/agar_server/vec2.hpp       ← Shim → shared/types.hpp
  └── include/agar_server/data_types.hpp ← Server types + re-export from shared/types.hpp
        └── GameConfig, EntityId, MessageType (interface layer), MessageHeader
```

**Rule**: Every type that crosses the client/server boundary is defined exactly once in `shared/types.hpp`.

## Directory Structure

```
agar-dove/
├── shared/                    # Shared between client & server
│   ├── types.hpp              # Canonical Vec2, EntityType, BoundingBox, ClientId
│   ├── protocol.hpp           # Wire protocol (binary message structs)
│   └── math.hpp               # Client math (lerp, Camera, WorldTransform)
│
├── client/                    # SDL2 desktop client
│   ├── main.cpp               # Thin launcher (~160 lines): args, version, run
│   ├── game_client.hpp/cpp    # GameClient class: init, game loop, shutdown
│   ├── render.hpp/cpp         # SDL2 renderer + camera system
│   ├── net.hpp/cpp            # ASIO networking + protocol deserialization
│   ├── input.hpp/cpp          # SDL input processing
│   ├── game-state.hpp/cpp     # Entity cache + interpolation
│   ├── performance.hpp/cpp    # FPS monitoring, frame limiter
│   └── error-handling.hpp/cpp # Structured error handling
│
├── server/                    # Server executable
│   └── main.cpp               # Entry point + inline SimpleGameState
│
├── src/                       # Server library (modular components)
│   ├── core/
│   │   ├── entities/          # Entity, Player, Pellet classes
│   │   ├── entity_manager.hpp # Entity lifecycle management
│   │   ├── world/             # WorldManager, WorldState, WorldComponentFactory
│   │   └── game_tick/         # TickScheduler, EventProcessor, GameStateUpdater
│   ├── network/
│   │   ├── server/            # NetworkServer (Boost.Asio TCP)
│   │   ├── connection/        # ConnectionManager
│   │   ├── protocol/          # Server protocol handler + validation
│   │   ├── tls/               # TLS config + context manager
│   │   └── health_check_server.cpp
│   ├── spatial/               # Spatial partitioning
│   │   ├── grid/              # Uniform grid
│   │   ├── hierarchical/      # Quadtree
│   │   ├── aoi/               # Area of Interest
│   │   └── spatial_manager.hpp/cpp
│   ├── config/                # ServerConfig parsing + validation
│   └── utils/common/          # Logger, code analyzer
│
├── include/agar_server/       # Server public headers (interfaces)
│   ├── interfaces.hpp         # IWorldManager, INetworkServer, IEntity, IMessage
│   ├── result.hpp             # Result<T,E> pattern
│   ├── di_container.hpp       # Dependency injection container
│   ├── authentication.hpp     # Auth manager
│   ├── request_validator.hpp  # Input validation + rate limiting
│   ├── health_check.hpp       # Health check system
│   └── tls_config.hpp         # TLS configuration
│
├── tests/                     # ~100 test files (unit, property-based, integration)
├── docs/                      # Documentation + ADRs + runbooks
├── config/                    # YAML/JSON config templates
├── helm/ + k8s/ + terraform/  # Deployment infrastructure
└── benchmarks/                # Performance benchmarks
```

## Architectural Principles

### 1. Single Source of Truth for Types
All types shared between client and server live in `shared/types.hpp`. Server-specific types are in `include/agar_server/data_types.hpp`. Duplicate definitions have been eliminated.

### 2. Dependency Injection
Server components use constructor injection through `DIContainer` (`include/agar_server/di_container.hpp`). Supports singleton, transient, and scoped lifetimes with circular dependency detection.

### 3. Result Pattern for Error Handling
`Result<T, E>` (`include/agar_server/result.hpp`) is used instead of exceptions for expected error conditions. Supports void specialization, `value_or`, and implicit bool conversion.

### 4. Interface Segregation
Core interfaces (`IWorldManager`, `INetworkServer`, `IEntity`, `IMessage`, `ILogger`) define component contracts. Implementations can be swapped for testing.

## Client Architecture

```
main() → parseArguments → GameClient::Initialize → GameClient::Run → GameClient::Shutdown
                                  │
                                  ├── Renderer (SDL2)
                                  ├── NetworkManager (ASIO TCP)
                                  ├── InputManager (SDL events)
                                  ├── GameStateManager (entity cache + interpolation)
                                  ├── PerformanceMonitor
                                  └── FrameRateLimiter (60 FPS target)
```

The game loop runs at 60 FPS: `UpdateTiming → ProcessEvents → Update → Render → LimitFrameRate`.

## Server Architecture

```
main() → parseConfig → NetworkServer::start → gameLoopThread → signalHandler → shutdown
                              │
                              ├── ConnectionManager (per-client TCP)
                              ├── ProtocolHandler (binary serialization)
                              ├── AuthenticationManager
                              ├── RequestValidator (rate limiting, anti-cheat)
                              ├── HealthCheckServer (HTTP /health endpoint)
                              ├── TlsContextManager (optional TLS)
                              └── SimpleGameState (inline game logic)
```

The server game loop runs at 20 Hz. Each tick: move players → check collisions → build per-player snapshot deltas → send via TCP.

### Known Limitation: Modular Core Not Yet Integrated

The modular components in `src/core/` (WorldManager, EntityManager, SpatialManager, GameTick) are **not currently used** by the running server. The server's `main.cpp` contains an inline `SimpleGameState` class (~300 lines) that handles all game logic directly.

The CMakeLists.txt excludes these modules with the comment: *"Core components excluded due to interface integration issues."*

**Status**: The modular architecture exists and is tested, but the interface signatures between `IWorldManager` and `WorldManager` need alignment before integration.

## Wire Protocol

Binary TCP protocol with 3-byte header (type + length). Four message types:

| Type | Direction | Description |
|------|-----------|-------------|
| `JoinRequest` (1) | Client → Server | Player name (32 bytes) |
| `JoinAccept` (2)  | Server → Client | Player ID + world dimensions |
| `Input` (3)       | Client → Server | Sequence + normalized direction |
| `SnapshotDelta` (4) | Server → Client | Player state + added/removed/updated entities |

All multi-byte values use network byte order. See `shared/protocol.hpp` for full struct definitions.

## Testing Strategy

- **Property-based tests** (`tests/property_test_*.cpp`): 100+ iterations per property, covering spatial grid, collision, world boundaries, protocol validation, etc.
- **Unit tests** (`tests/test_*.cpp`): Component isolation with DI mocking.
- **Integration tests**: End-to-end network + game logic validation.
- **Validation scripts** (`tests/validate_*.py`): Architectural compliance checks.

## Performance

- **Client**: 60 FPS target with frame skipping under load, entity culling, memory monitoring (512 MB limit).
- **Server**: 20 Hz tick rate, spatial partitioning (uniform grid + quadtree), Area of Interest delta compression.
- **Network**: Binary protocol, per-player snapshot deltas, configurable rate limiting.