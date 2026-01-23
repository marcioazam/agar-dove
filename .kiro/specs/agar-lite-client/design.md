# Design Document: Agar-lite Multiplayer Client

## Overview

The Agar-lite multiplayer client is a C++20 desktop application that connects to an authoritative game server to provide a real-time multiplayer gaming experience. The client uses SDL2 for graphics rendering and input handling, and ASIO for network communication. Players control circular entities in a 2D world, consuming pellets and other players to grow larger.

The client follows a traditional game architecture with distinct layers for networking, game state management, rendering, and input handling. The design emphasizes performance, security, and maintainability while providing smooth gameplay through interpolation and efficient entity management.

## Architecture

### High-Level Architecture

```mermaid
graph TB
    A[Main Application] --> B[Game Loop]
    B --> C[Input Manager]
    B --> D[Network Manager]
    B --> E[Game State Manager]
    B --> F[Renderer]
    
    C --> G[SDL Event Processing]
    C --> H[Mouse Input Handler]
    
    D --> I[ASIO Network Client]
    D --> J[Protocol Handler]
    
    E --> K[Entity Cache]
    E --> L[Interpolation System]
    
    F --> M[Camera System]
    F --> N[Circle Renderer]
    F --> O[World Transform]
    
    subgraph "External Dependencies"
        P[SDL2]
        Q[ASIO Standalone]
        R[Shared Protocol]
    end
    
    G --> P
    I --> Q
    J --> R
```

### Component Responsibilities

- **Main Application**: Entry point, command-line parsing, initialization
- **Game Loop**: Core execution cycle at 60 FPS with fixed timestep
- **Input Manager**: Mouse input processing and direction calculation
- **Network Manager**: Server communication and message handling
- **Game State Manager**: Entity cache management and state updates
- **Renderer**: 2D graphics rendering with camera and world transforms
- **Camera System**: View management following player position
- **Interpolation System**: Smooth movement between server updates

## Components and Interfaces

### Core Classes

#### GameClient
```cpp
class GameClient {
public:
    GameClient(const std::string& host, uint16_t port);
    ~GameClient();
    
    bool Initialize();
    void Run();
    void Shutdown();
    
private:
    bool m_running;
    std::unique_ptr<NetworkManager> m_networkManager;
    std::unique_ptr<InputManager> m_inputManager;
    std::unique_ptr<GameStateManager> m_gameStateManager;
    std::unique_ptr<Renderer> m_renderer;
};
```

#### NetworkManager
```cpp
class NetworkManager {
public:
    NetworkManager(const std::string& host, uint16_t port);
    ~NetworkManager();
    
    bool Connect();
    void Disconnect();
    bool IsConnected() const;
    
    void SendInput(const InputMessage& input);
    void ProcessIncomingMessages();
    
    void SetMessageHandler(std::function<void(const SnapshotDelta&)> handler);
    void SetDisconnectHandler(std::function<void()> handler);
    
private:
    asio::io_context m_ioContext;
    std::unique_ptr<asio::ip::tcp::socket> m_socket;
    std::thread m_networkThread;
    std::string m_host;
    uint16_t m_port;
    uint32_t m_sequenceNumber;
    
    void AsyncReceive();
    void HandleReceive(const asio::error_code& error, size_t bytesReceived);
    bool ValidatePacket(const uint8_t* data, size_t size);
};
```

#### GameStateManager
```cpp
struct Entity {
    uint32_t id;
    float x, y;
    float radius;
    float mass;
    EntityType type;
    
    // Interpolation data
    float prevX, prevY;
    std::chrono::high_resolution_clock::time_point updateTime;
    std::chrono::high_resolution_clock::time_point prevUpdateTime;
};

class GameStateManager {
public:
    GameStateManager();
    
    void ProcessSnapshot(const SnapshotDelta& snapshot);
    const Entity* GetLocalPlayer() const;
    const std::unordered_map<uint32_t, Entity>& GetEntities() const;
    
    void UpdateInterpolation();
    
private:
    std::unordered_map<uint32_t, Entity> m_entities;
    uint32_t m_localPlayerId;
    Entity m_localPlayerState;
    
    void AddEntity(const EntityData& data);
    void RemoveEntity(uint32_t entityId);
    void UpdateEntity(const EntityData& data);
    
    static constexpr float MAX_INTERPOLATION_TIME = 0.2f; // 200ms
    static constexpr float EXTRAPOLATION_TIME = 0.05f;    // 50ms
};
```

#### Renderer
```cpp
class Renderer {
public:
    Renderer();
    ~Renderer();
    
    bool Initialize();
    void Shutdown();
    
    void BeginFrame();
    void EndFrame();
    
    void SetCamera(float x, float y, float zoom);
    void DrawEntity(const Entity& entity);
    void DrawWorldBounds(float minX, float minY, float maxX, float maxY);
    
private:
    SDL_Window* m_window;
    SDL_Renderer* m_sdlRenderer;
    
    // Camera and transform
    float m_cameraX, m_cameraY, m_cameraZoom;
    
    // World to screen transformation
    SDL_Point WorldToScreen(float worldX, float worldY) const;
    void DrawCircle(int centerX, int centerY, int radius, SDL_Color color);
    void DrawFilledCircle(int centerX, int centerY, int radius, SDL_Color color);
    
    static constexpr int WINDOW_WIDTH = 1280;
    static constexpr int WINDOW_HEIGHT = 720;
    static constexpr SDL_Color PELLET_COLOR = {255, 255, 0, 255}; // Yellow
    static constexpr SDL_Color PLAYER_COLOR = {0, 255, 0, 255};   // Green
    static constexpr SDL_Color LOCAL_PLAYER_COLOR = {0, 0, 255, 255}; // Blue
};
```

#### InputManager
```cpp
struct InputState {
    float directionX, directionY;
    bool hasChanged;
    std::chrono::high_resolution_clock::time_point lastSentTime;
};

class InputManager {
public:
    InputManager();
    
    bool ProcessEvents();
    InputState GetInputState() const;
    bool ShouldSendInput() const;
    
private:
    InputState m_currentInput;
    InputState m_previousInput;
    
    static constexpr float DIRECTION_CHANGE_THRESHOLD = 0.1f; // radians
    static constexpr float INPUT_SEND_INTERVAL = 0.05f;       // 20 Hz
    
    float CalculateAngleDifference(float angle1, float angle2) const;
    void NormalizeDirection(float& dx, float& dy) const;
};
```

### Protocol Integration

The client integrates with the shared protocol defined in `/shared/protocol.hpp`:

```cpp
// Message types from shared protocol
enum class MessageType : uint8_t {
    JoinRequest = 1,
    JoinAccept = 2,
    Input = 3,
    SnapshotDelta = 4
};

struct JoinRequest {
    MessageType type = MessageType::JoinRequest;
    char playerName[32];
};

struct JoinAccept {
    MessageType type = MessageType::JoinAccept;
    uint32_t playerId;
    float worldMinX, worldMinY, worldMaxX, worldMaxY;
};

struct InputMessage {
    MessageType type = MessageType::Input;
    uint32_t sequenceNumber;
    float directionX, directionY;
};

struct SnapshotDelta {
    MessageType type = MessageType::SnapshotDelta;
    uint64_t serverTick;
    EntityData yourState;
    uint16_t addedCount;
    uint16_t removedCount;
    uint16_t updatedCount;
    // Variable-length arrays follow
};
```

## Data Models

### Entity Data Structure
```cpp
enum class EntityType : uint8_t {
    Pellet = 1,
    Player = 2
};

struct EntityData {
    uint32_t id;
    EntityType type;
    float x, y;
    float radius;
    float mass;
};
```

### Network Message Buffer
```cpp
class MessageBuffer {
public:
    MessageBuffer(size_t capacity = 65536);
    
    bool WriteMessage(const void* data, size_t size);
    bool ReadMessage(void* data, size_t expectedSize);
    
    void Clear();
    size_t GetSize() const;
    const uint8_t* GetData() const;
    
private:
    std::vector<uint8_t> m_buffer;
    size_t m_writePos;
    size_t m_readPos;
    
    static constexpr size_t MAX_MESSAGE_SIZE = 65536;
    static constexpr size_t MIN_MESSAGE_SIZE = 4;
};
```

### Camera and Transform System
```cpp
struct Camera {
    float x, y;           // World position
    float zoom;           // Zoom level (1.0 = normal)
    float targetX, targetY; // Target position for smooth following
    
    void Update(float playerX, float playerY, float playerMass);
    void SetBounds(float minX, float minY, float maxX, float maxY);
    
private:
    float m_minX, m_minY, m_maxX, m_maxY;
    static constexpr float FOLLOW_SPEED = 5.0f;
    static constexpr float MIN_ZOOM = 0.5f;
    static constexpr float MAX_ZOOM = 2.0f;
};

struct WorldTransform {
    static SDL_Point WorldToScreen(float worldX, float worldY, const Camera& camera);
    static SDL_FPoint ScreenToWorld(int screenX, int screenY, const Camera& camera);
    static float WorldToScreenScale(float worldSize, const Camera& camera);
    
    static constexpr int SCREEN_WIDTH = 1280;
    static constexpr int SCREEN_HEIGHT = 720;
    static constexpr int SCREEN_CENTER_X = SCREEN_WIDTH / 2;
    static constexpr int SCREEN_CENTER_Y = SCREEN_HEIGHT / 2;
};
```

Now I need to use the prework tool to analyze the acceptance criteria before writing the Correctness Properties section:

<function_calls>
<invoke name="prework">
<parameter name="featureName">agar-lite-client

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system—essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

Based on the prework analysis, the following properties validate the core correctness requirements of the Agar-lite client:

### Property 1: Network Connection Establishment
*For any* valid host and port combination, when the client attempts to connect, it should either establish a connection successfully or fail with a specific error message within the timeout period.
**Validates: Requirements 2.1, 2.3**

### Property 2: Command-Line Argument Processing
*For any* combination of valid command-line arguments (--host, --port), the client should parse them correctly and use the specified values for connection, defaulting to 127.0.0.1:7777 when not provided.
**Validates: Requirements 2.2**

### Property 3: JoinRequest Message Transmission
*For any* successful network connection, the client should immediately send a properly formatted JoinRequest message containing the message type and player name.
**Validates: Requirements 2.4, 3.2**

### Property 4: JoinAccept Message Processing
*For any* valid JoinAccept message received from the server, the client should extract the player ID and world bounds correctly and transition to normal game operation.
**Validates: Requirements 2.5, 3.3**

### Property 5: Input Message Format and Sequencing
*For any* input message sent to the server, it should contain the correct message type, an incrementing sequence number, and a normalized direction vector with magnitude ≤ 1.0.
**Validates: Requirements 2.6, 5.6**

### Property 6: SnapshotDelta Message Processing
*For any* valid SnapshotDelta message received, the client should correctly parse the server tick, player state, and entity arrays (added, removed, updated) without corruption.
**Validates: Requirements 2.7, 3.5**

### Property 7: Network Error Handling
*For any* network error condition (connection refused, timeout, malformed packets), the client should handle it gracefully with appropriate error messages and continue operation or terminate cleanly.
**Validates: Requirements 2.10, 3.8**

### Property 8: Message Serialization Round-Trip
*For any* valid protocol message (JoinRequest, Input, etc.), serializing then deserializing should produce an equivalent message with identical field values.
**Validates: Requirements 3.9**

### Property 9: Packet Validation
*For any* incoming network packet, the client should validate the packet size is within bounds (4-65536 bytes) and message ID is a known protocol type before processing.
**Validates: Requirements 3.6, 3.7**

### Property 10: Endianness Handling
*For any* multi-byte numeric field in protocol messages, the client should handle endianness conversion correctly to ensure consistent interpretation across different architectures.
**Validates: Requirements 3.10**

### Property 11: Entity Cache Operations
*For any* entity operation (add, remove, update) specified in a SnapshotDelta message, the client should correctly modify the entity cache and maintain cache consistency.
**Validates: Requirements 4.2, 4.3, 4.4**

### Property 12: Entity Property Storage
*For any* entity in the cache, it should store all required properties (ID, position, radius, mass, type) with correct data types and valid ranges.
**Validates: Requirements 4.5, 4.6**

### Property 13: Entity ID Validation
*For any* entity ID used in cache operations, it should be validated to be non-zero and within the valid range before accessing the cache.
**Validates: Requirements 4.8**

### Property 14: Direction Vector Calculation
*For any* mouse position within the window bounds, the calculated direction vector from screen center should be correctly normalized to unit length.
**Validates: Requirements 5.2, 5.3**

### Property 15: Input Threshold Detection
*For any* change in mouse direction, the client should only send input messages when the direction change exceeds 0.1 radians or the time interval exceeds 50ms.
**Validates: Requirements 5.4, 5.5**

### Property 16: Mouse Coordinate Clamping
*For any* mouse position reported by SDL, the client should clamp coordinates to window boundaries (0-1279, 0-719) before processing.
**Validates: Requirements 5.9**

### Property 17: World-to-Screen Coordinate Transformation
*For any* world coordinate and camera state, the transformation to screen coordinates should be mathematically consistent and reversible within floating-point precision.
**Validates: Requirements 6.1**

### Property 18: Camera Following Behavior
*For any* local player position update, the camera should adjust to center on the player position with appropriate zoom based on player mass.
**Validates: Requirements 6.2, 6.9**

### Property 19: Player Radius Calculation
*For any* player entity, the rendered radius should be proportional to the player's mass with a minimum radius of 10 pixels.
**Validates: Requirements 6.4**

### Property 20: Circle Drawing Algorithm
*For any* circle with given center and radius, the drawCircle function should produce a visually correct circular pattern of pixels.
**Validates: Requirements 6.7**

### Property 21: Entity Culling
*For any* entity in the cache, it should only be processed for rendering if it falls within the visible screen area plus a reasonable margin.
**Validates: Requirements 6.10**

### Property 22: Position Interpolation
*For any* remote entity with previous and current positions, the interpolated position at any time t should be mathematically correct using linear interpolation: position = lerp(oldPos, newPos, t).
**Validates: Requirements 7.1, 7.3**

### Property 23: Local Player Authoritative State
*For any* SnapshotDelta message containing yourState, the local player should be rendered using the server's authoritative position rather than interpolated position.
**Validates: Requirements 7.2**

### Property 24: Interpolation Data Maintenance
*For any* entity receiving position updates, the client should maintain previous position, current position, and update timestamps for smooth interpolation.
**Validates: Requirements 7.5**

### Property 25: Interpolation Time Limiting
*For any* entity interpolation, the interpolation time should be clamped to a maximum of 200ms to prevent excessive lag compensation.
**Validates: Requirements 7.6**

### Property 26: Position-Only Interpolation
*For any* entity interpolation, only position coordinates should be interpolated, while radius and mass should change immediately to new values.
**Validates: Requirements 7.8**

### Property 27: Position Extrapolation
*For any* entity with delayed server updates (>50ms), the client should extrapolate the position slightly forward but not exceed 50ms of extrapolation.
**Validates: Requirements 7.10**

## Error Handling

### Network Error Recovery
The client implements a robust error handling strategy for network operations:

- **Connection Failures**: Retry logic with exponential backoff for temporary network issues
- **Timeout Handling**: 5-second connection timeout with clear error messages
- **Malformed Packets**: Validation and graceful degradation without crashing
- **Server Disconnection**: Clean resource cleanup and user notification

### Input Validation
All external input is validated before processing:

- **Packet Size Validation**: 4-65536 byte range with bounds checking
- **Message Type Validation**: Known protocol message types only
- **Entity ID Validation**: Non-zero IDs within valid range
- **Coordinate Validation**: World coordinates within reasonable bounds (-100000 to 100000)
- **Floating-Point Validation**: NaN and infinity checks before mathematical operations

### Resource Management
RAII principles ensure proper resource cleanup:

- **Network Resources**: Automatic socket cleanup on disconnection
- **SDL Resources**: Proper window and renderer destruction
- **Memory Management**: Smart pointers and containers for automatic cleanup
- **Entity Cache**: Size limits to prevent memory exhaustion

### Error Logging
Structured error logging with categorization:

```cpp
enum class LogLevel {
    DEBUG,
    INFO,
    WARNING,
    ERROR
};

enum class LogCategory {
    NETWORK,
    RENDER,
    INPUT,
    GAME_STATE
};

void LogError(LogLevel level, LogCategory category, const std::string& message);
```

## Testing Strategy

### Dual Testing Approach

The testing strategy employs both unit tests and property-based tests to ensure comprehensive coverage:

**Unit Tests**: Focus on specific examples, edge cases, and integration points
- SDL initialization and cleanup
- Network connection establishment
- Message parsing with known good/bad inputs
- Entity cache operations with specific scenarios
- Camera transformation edge cases

**Property-Based Tests**: Verify universal properties across all inputs
- Message serialization round-trip properties
- Coordinate transformation consistency
- Input validation with random inputs
- Entity interpolation mathematical correctness
- Network protocol compliance

### Property-Based Testing Configuration

The client will use **Catch2** with **RapidCheck** for property-based testing in C++:

- **Minimum 100 iterations** per property test due to randomization
- Each property test references its design document property
- Tag format: **Feature: agar-lite-client, Property {number}: {property_text}**

Example property test structure:
```cpp
TEST_CASE("Message Serialization Round-Trip", "[property][network]") {
    // Feature: agar-lite-client, Property 8: Message serialization round-trip
    rc::check("serializing then deserializing preserves message content", 
        [](const InputMessage& original) {
            auto serialized = SerializeMessage(original);
            auto deserialized = DeserializeMessage<InputMessage>(serialized);
            RC_ASSERT(original.sequenceNumber == deserialized.sequenceNumber);
            RC_ASSERT(std::abs(original.directionX - deserialized.directionX) < 1e-6f);
            RC_ASSERT(std::abs(original.directionY - deserialized.directionY) < 1e-6f);
        });
}
```

### Test Coverage Requirements

- **Critical Path Coverage**: 80%+ coverage for networking, input, and rendering
- **Error Path Testing**: All error conditions and edge cases
- **Performance Testing**: Frame rate stability and memory usage validation
- **Integration Testing**: End-to-end message flow from input to rendering

### Testing Tools and Frameworks

- **Unit Testing**: Catch2 framework for C++ unit tests
- **Property Testing**: RapidCheck for property-based testing
- **Mocking**: FakeIt for network and SDL mocking
- **Coverage**: gcov/lcov for code coverage analysis
- **Performance**: Custom frame time measurement and memory profiling