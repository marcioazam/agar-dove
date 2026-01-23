# Design Document: Agar-lite Server

## Overview

The Agar-lite Server is a high-performance multiplayer real-time game server built with C++20 that manages a 2D world where players control circular entities that consume pellets to grow. The server employs a server-authoritative architecture with spatial partitioning optimization and Area of Interest (AOI) networking to efficiently handle thousands of entities and multiple concurrent players.

### Key Design Decisions

**Transport Protocol**: TCP with Boost.Asio for reliable message delivery and simplified connection management. While UDP offers lower latency, TCP provides guaranteed delivery which is crucial for join/leave events and ensures consistent game state synchronization.

**Spatial Partitioning**: Uniform grid with 100-unit cell size provides optimal balance between memory usage and query performance for the expected entity density (5000+ pellets in 3000x3000 world).

**Tick Rate**: 20 Hz (50ms) server tick rate balances responsiveness with CPU/bandwidth efficiency for real-time gameplay.

## Architecture

```mermaid
graph TB
    subgraph "Client Layer"
        C1[Client 1]
        C2[Client 2]
        CN[Client N]
    end
    
    subgraph "Network Layer"
        TCP[TCP Server<br/>Boost.Asio]
        CONN[Connection Manager]
        PROTO[Protocol Handler]
    end
    
    subgraph "Game Logic Layer"
        WORLD[World Manager]
        GRID[Spatial Grid]
        AOI[AOI Manager]
        TICK[Tick Scheduler]
    end
    
    subgraph "Data Layer"
        PLAYER[Player Entities]
        PELLET[Pellet Entities]
        STATE[Game State]
    end
    
    C1 --> TCP
    C2 --> TCP
    CN --> TCP
    
    TCP --> CONN
    CONN --> PROTO
    PROTO --> WORLD
    
    WORLD --> GRID
    WORLD --> AOI
    WORLD --> TICK
    
    GRID --> PLAYER
    GRID --> PELLET
    AOI --> STATE
```

### Component Responsibilities

- **TCP Server**: Handles client connections, message reception/transmission using Boost.Asio
- **Connection Manager**: Manages client lifecycle, rate limiting, disconnection handling
- **Protocol Handler**: Binary message serialization/deserialization with endianness safety
- **World Manager**: Core game logic, collision detection, entity lifecycle management
- **Spatial Grid**: Efficient spatial queries for collision detection and AOI calculations
- **AOI Manager**: Calculates per-player visibility and generates delta updates

## Components and Interfaces

### Core Interfaces

```cpp
// Entity base interface
class Entity {
public:
    virtual ~Entity() = default;
    virtual uint32_t getId() const = 0;
    virtual Vec2 getPosition() const = 0;
    virtual float getRadius() const = 0;
    virtual EntityType getType() const = 0;
};

// Spatial grid interface
class ISpatialGrid {
public:
    virtual ~ISpatialGrid() = default;
    virtual void insert(Entity* entity) = 0;
    virtual void remove(uint32_t entityId) = 0;
    virtual void update(Entity* entity, Vec2 oldPos, Vec2 newPos) = 0;
    virtual std::vector<Entity*> queryArea(Vec2 center, float radius) = 0;
    virtual std::vector<Entity*> queryCell(int cellX, int cellY) = 0;
};

// Network connection interface
class IConnection {
public:
    virtual ~IConnection() = default;
    virtual void sendMessage(const Message& msg) = 0;
    virtual bool isConnected() const = 0;
    virtual void disconnect() = 0;
    virtual uint32_t getPlayerId() const = 0;
};
```

### Network Layer

**TCP Server Implementation**:
- Uses Boost.Asio with asynchronous operations for scalability
- Connection pooling with configurable maximum connections
- Per-connection message queues to handle backpressure
- Graceful shutdown with proper socket cleanup

**Message Flow**:
1. Client connects → Server accepts → Creates Connection object
2. Client sends JoinRequest → Server validates → Sends JoinAccept
3. Client sends Input messages → Server queues for next tick
4. Server processes tick → Generates SnapshotDelta → Sends to relevant clients

### Game Logic Layer

**World Manager**:
- Maintains authoritative game state
- Processes player inputs with validation
- Handles collision detection using spatial grid
- Manages pellet respawning with uniform distribution
- Enforces world boundaries and physics constraints

**Tick Processing Pipeline**:
1. Process queued player inputs (movement validation)
2. Update player positions with boundary clamping
3. Detect collisions using spatial grid queries
4. Apply collision effects (pellet consumption, mass increase)
5. Respawn consumed pellets at random locations
6. Calculate AOI updates for each player
7. Send SnapshotDelta messages to clients

### Spatial Optimization

**Grid Configuration**:
- Cell size: 100 units (optimized for AOI radius of 600)
- Grid dimensions: 30x30 cells for 3000x3000 world
- Each cell maintains linked lists of entities for O(1) insertion/removal

**Query Optimization**:
- AOI queries check 7x7 cell region (600 radius covers ~6 cells)
- Collision queries check entity's current cell plus adjacent cells
- Pellet distribution ensures roughly equal density per cell

## Data Models

### Entity Hierarchy

```cpp
enum class EntityType : uint8_t {
    PLAYER = 1,
    PELLET = 2
};

struct Vec2 {
    float x, y;
    
    Vec2() : x(0), y(0) {}
    Vec2(float x, float y) : x(x), y(y) {}
    
    Vec2 operator+(const Vec2& other) const { return {x + other.x, y + other.y}; }
    Vec2 operator-(const Vec2& other) const { return {x - other.x, y - other.y}; }
    Vec2 operator*(float scalar) const { return {x * scalar, y * scalar}; }
    
    float length() const { return std::sqrt(x*x + y*y); }
    Vec2 normalized() const { 
        float len = length();
        return len > 0 ? Vec2(x/len, y/len) : Vec2(0, 0);
    }
};

class Player : public Entity {
private:
    uint32_t id_;
    Vec2 position_;
    float mass_;
    float radius_;
    Vec2 velocity_;
    uint32_t lastInputSeq_;
    
public:
    Player(uint32_t id, Vec2 startPos) 
        : id_(id), position_(startPos), mass_(10.0f), 
          radius_(calculateRadius(mass_)), velocity_(0, 0), lastInputSeq_(0) {}
    
    // Entity interface
    uint32_t getId() const override { return id_; }
    Vec2 getPosition() const override { return position_; }
    float getRadius() const override { return radius_; }
    EntityType getType() const override { return EntityType::PLAYER; }
    
    // Player-specific methods
    void setPosition(Vec2 pos) { position_ = pos; }
    void addMass(float deltaMass) { 
        mass_ += deltaMass; 
        radius_ = calculateRadius(mass_);
    }
    float getMass() const { return mass_; }
    float getMaxSpeed() const { return 200.0f / std::sqrt(mass_); }
    
private:
    float calculateRadius(float mass) const {
        return std::sqrt(mass / 3.14159f) * 2.0f; // Area-based scaling
    }
};

class Pellet : public Entity {
private:
    uint32_t id_;
    Vec2 position_;
    static constexpr float PELLET_RADIUS = 3.0f;
    static constexpr float PELLET_MASS = 1.0f;
    
public:
    Pellet(uint32_t id, Vec2 pos) : id_(id), position_(pos) {}
    
    // Entity interface
    uint32_t getId() const override { return id_; }
    Vec2 getPosition() const override { return position_; }
    float getRadius() const override { return PELLET_RADIUS; }
    EntityType getType() const override { return EntityType::PELLET; }
    
    float getMass() const { return PELLET_MASS; }
};
```

### Protocol Messages

```cpp
enum class MessageType : uint8_t {
    JOIN_REQUEST = 1,
    JOIN_ACCEPT = 2,
    INPUT = 3,
    SNAPSHOT_DELTA = 4
};

struct MessageHeader {
    MessageType type;
    uint16_t length;
} __attribute__((packed));

struct JoinRequest {
    MessageHeader header;
    char playerName[32]; // Null-terminated
} __attribute__((packed));

struct JoinAccept {
    MessageHeader header;
    uint32_t playerId;
    uint16_t worldWidth;
    uint16_t worldHeight;
} __attribute__((packed));

struct Input {
    MessageHeader header;
    uint32_t sequence;
    float deltaX; // Normalized direction vector
    float deltaY;
} __attribute__((packed));

struct EntityData {
    uint32_t id;
    EntityType type;
    float x, y;
    float radius;
} __attribute__((packed));

struct SnapshotDelta {
    MessageHeader header;
    uint32_t serverTick;
    EntityData playerState; // Current player's state
    uint16_t addedCount;
    uint16_t removedCount;
    uint16_t updatedCount;
    // Followed by:
    // EntityData added[addedCount]
    // uint32_t removedIds[removedCount]  
    // EntityData updated[updatedCount]
} __attribute__((packed));
```

### Configuration System

```cpp
struct ServerConfig {
    // Network settings
    uint16_t port = 7777;
    uint32_t maxConnections = 100;
    uint32_t tickRate = 20; // Hz
    
    // World settings
    uint16_t worldWidth = 3000;
    uint16_t worldHeight = 3000;
    uint32_t pelletCount = 5000;
    
    // Spatial grid settings
    uint16_t cellSize = 100;
    
    // AOI settings
    uint16_t aoiRadius = 600;
    
    // Gameplay settings
    float baseMass = 10.0f;
    float baseSpeed = 200.0f;
    float pelletMass = 1.0f;
    
    // Rate limiting
    uint32_t maxInputsPerSecond = 60;
};
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system—essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: World Boundary Enforcement
*For any* entity and any movement operation, the entity's final position should always be within the configured world boundaries
**Validates: Requirements 1.3, 2.4**

### Property 2: Configuration Parameter Application  
*For any* valid configuration parameters (world dimensions, pellet count, cell size), creating a world with those parameters should result in a world that reflects those exact settings
**Validates: Requirements 1.2, 3.2, 10.4**

### Property 3: Mass-Radius-Speed Relationship
*For any* player, when mass increases, the radius should increase proportionally (area-based scaling) and movement speed should decrease proportionally
**Validates: Requirements 2.3, 4.4, 4.5**

### Property 4: Entity ID Uniqueness
*For any* set of entities (players and pellets) created by the server, all entity IDs should be unique across the entire system
**Validates: Requirements 2.5, 3.4**

### Property 5: Pellet Respawn Location Validity
*For any* pellet that is consumed and respawned, the new spawn location should be within world boundaries and not overlapping with existing entities
**Validates: Requirements 3.3**

### Property 6: Collision Detection Accuracy
*For any* player and pellet pair, collision should be detected if and only if the distance between their centers is less than or equal to the sum of their radii
**Validates: Requirements 4.1**

### Property 7: Collision Consequences
*For any* valid collision between a player and pellet, the pellet should be removed from the world and the player's mass should increase by the pellet's mass value
**Validates: Requirements 4.2, 4.3**

### Property 8: Spatial Grid Cell Assignment
*For any* entity, its grid cell assignment should always correspond to the cell containing its current position based on the configured cell size
**Validates: Requirements 5.2, 5.4**

### Property 9: Spatial Grid Query Correctness
*For any* area query on the spatial grid, all returned entities should be within the queried area, and all entities within the area should be returned
**Validates: Requirements 5.3, 5.5**

### Property 10: Input Validation Completeness
*For any* client input message, invalid inputs (NaN, infinite, out-of-range, malformed) should be rejected, and valid inputs should be normalized and processed correctly
**Validates: Requirements 6.3, 9.1, 9.2, 9.3, 9.5**

### Property 11: AOI Calculation Accuracy
*For any* player, the calculated AOI should include exactly those entities whose distance from the player is less than or equal to the configured AOI radius
**Validates: Requirements 7.1, 7.2**

### Property 12: AOI Delta Updates
*For any* player's AOI changes between ticks, the delta update should correctly identify added entities (entered AOI), removed entities (left AOI), and updated entities (changed within AOI)
**Validates: Requirements 7.4, 7.5, 7.6**

### Property 13: Message Serialization Round-trip
*For any* valid protocol message, serializing then deserializing should produce an equivalent message with identical data values
**Validates: Requirements 8.5**

### Property 14: Rate Limiting Enforcement
*For any* client sending messages at a rate exceeding the configured limit, excess messages should be dropped or the connection should be throttled
**Validates: Requirements 6.5**

### Property 15: Client Disconnection Isolation
*For any* client disconnection, the remaining connected clients should continue to receive updates and function normally without any impact on their game state
**Validates: Requirements 10.5**

## Error Handling

### Input Validation Strategy
- **Allowlist Validation**: Only accept known message types and validate all fields against expected ranges
- **NaN/Infinity Checks**: Explicitly check all floating-point inputs for NaN and infinity values
- **Range Validation**: Clamp movement vectors to [-1.0, 1.0] range and validate positions within world bounds
- **Message Format Validation**: Verify message headers, lengths, and structure before processing

### Network Error Handling
- **Connection Timeouts**: Implement heartbeat mechanism with configurable timeout (default 30 seconds)
- **Malformed Messages**: Log and discard malformed messages, maintain connection for valid subsequent messages
- **Buffer Overflow Protection**: Limit message queue sizes per connection to prevent memory exhaustion
- **Graceful Disconnection**: Clean up player entities and notify other clients when connections are lost

### Game Logic Error Recovery
- **Entity Corruption**: Validate entity state consistency and reset to safe defaults if corruption detected
- **Spatial Grid Inconsistency**: Rebuild spatial grid if inconsistencies are detected during queries
- **Collision Edge Cases**: Handle overlapping entities by applying separation forces
- **Pellet Spawn Failures**: Retry pellet spawning with different random locations if initial attempts fail

### Logging and Monitoring
- **Structured Logging**: Use JSON format with correlation IDs for request tracing
- **Error Categories**: Classify errors as NETWORK, VALIDATION, GAME_LOGIC, or SYSTEM
- **Performance Metrics**: Track tick processing time, message queue sizes, and connection counts
- **Alert Thresholds**: Configure alerts for error rates exceeding 1% and tick times exceeding 60ms

## Testing Strategy

### Dual Testing Approach
The testing strategy employs both unit tests and property-based tests as complementary approaches:

- **Unit Tests**: Verify specific examples, edge cases, and error conditions with deterministic inputs
- **Property Tests**: Verify universal properties across randomized inputs to catch edge cases and ensure correctness at scale

### Property-Based Testing Configuration
- **Testing Framework**: Use Catch2 with RapidCheck for C++ property-based testing
- **Iteration Count**: Minimum 100 iterations per property test to ensure comprehensive input coverage
- **Test Tagging**: Each property test tagged with format: **Feature: agar-lite-server, Property {number}: {property_text}**
- **Shrinking**: Enable automatic test case shrinking to find minimal failing examples

### Unit Testing Focus Areas
- **Protocol Message Parsing**: Test specific message formats and edge cases
- **Configuration Loading**: Test various configuration file formats and invalid configurations  
- **Connection Lifecycle**: Test connection establishment, authentication, and cleanup
- **Spatial Grid Edge Cases**: Test boundary conditions and cell transitions
- **Error Handling**: Test specific error conditions and recovery mechanisms

### Integration Testing
- **Multi-Client Scenarios**: Test server behavior with multiple concurrent connections
- **Load Testing**: Verify performance under expected player counts and message rates
- **Network Simulation**: Test behavior under packet loss, latency, and connection drops
- **State Consistency**: Verify game state remains consistent across all connected clients

### Performance Testing
- **Tick Rate Consistency**: Measure tick processing time under various loads
- **Memory Usage**: Monitor memory allocation patterns and detect leaks
- **Spatial Query Performance**: Benchmark collision detection and AOI calculations
- **Network Throughput**: Measure message processing capacity and bandwidth usage