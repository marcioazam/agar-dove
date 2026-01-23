# Requirements Document

## Introduction

This document specifies the requirements for an Agar-lite multiplayer client implementation in C++20. The client connects to an authoritative server and provides a desktop gaming experience using SDL2 for graphics and ASIO for networking. The client displays a 2D world where players control circles that can consume pellets and other players.

## Glossary

- **Client**: The desktop application that connects to the game server
- **Server**: The authoritative game server that manages game state
- **Entity**: Any game object (player, pellet) with position, radius, and mass
- **AOI**: Area of Interest - the portion of the game world visible to a player
- **Snapshot_Delta**: Server message containing entity state updates
- **Input_Message**: Client message containing player input (direction vector)
- **Game_Loop**: The main execution cycle handling input, networking, and rendering
- **Entity_Cache**: Client-side storage of entity states received from server
- **World_Transform**: Mathematical conversion between world coordinates and screen coordinates
- **Interpolation**: Smoothing technique for entity movement between updates

## Requirements

### Requirement 1: Client Application Architecture

**User Story:** As a player, I want to run a desktop client application, so that I can connect to and play the multiplayer game.

#### Acceptance Criteria

1. THE Client SHALL be implemented as a C++20 desktop executable
2. THE Client SHALL use SDL2 for window management, input handling, and rendering
3. THE Client SHALL use ASIO standalone (or Boost.Asio) for network communication
4. THE Client SHALL create a 1280x720 pixel game window
5. THE Client SHALL implement a main game loop that processes events, updates state, and renders frames

### Requirement 2: Network Communication

**User Story:** As a player, I want the client to communicate with the game server, so that I can participate in the multiplayer game.

#### Acceptance Criteria

1. THE Client SHALL connect to a server using TCP or UDP transport protocol as specified by server configuration
2. THE Client SHALL accept command-line arguments --host and --port with default values of 127.0.0.1 and 7777
3. THE Client SHALL establish network connection within 5 seconds or display timeout error
4. WHEN connecting to server, THE Client SHALL send a JoinRequest message immediately after connection
5. WHEN receiving JoinAccept from server, THE Client SHALL extract player ID and begin normal game operation
6. THE Client SHALL send Input messages containing sequence number (incrementing uint32_t) and normalized direction vector (dx, dy as float)
7. THE Client SHALL receive SnapshotDelta messages containing serverTick, yourState, and entity arrays (added, removed, updated)
8. THE Client SHALL maintain network connection heartbeat or detect disconnection within 3 seconds
9. WHEN server connection is lost, THE Client SHALL display "Server disconnected" message and terminate gracefully
10. THE Client SHALL handle network errors (connection refused, host unreachable) with specific error messages

### Requirement 3: Protocol Implementation

**User Story:** As a developer, I want the client to use the shared protocol, so that it can communicate correctly with the existing server.

#### Acceptance Criteria

1. THE Client SHALL implement message types defined in /shared/protocol.hpp including JoinRequest, JoinAccept, Input, and SnapshotDelta
2. THE Client SHALL send JoinRequest messages with proper message header and player name during connection establishment
3. THE Client SHALL process JoinAccept messages to extract assigned player ID and confirm successful connection
4. THE Client SHALL send Input messages at exactly 20 Hz (50ms intervals) or when direction changes by more than 0.1 radians
5. THE Client SHALL process SnapshotDelta messages containing serverTick (uint64_t), yourState, and entity arrays
6. THE Client SHALL validate incoming packet sizes match expected message structure (minimum and maximum bounds)
7. THE Client SHALL validate message IDs against known protocol message types
8. WHEN receiving malformed packets, THE Client SHALL log warning message and ignore packet without crashing
9. THE Client SHALL implement proper message serialization and deserialization using binary format
10. THE Client SHALL handle endianness conversion if required by protocol specification

### Requirement 4: Entity Management

**User Story:** As a player, I want the client to maintain accurate game state, so that I see the current positions of all entities.

#### Acceptance Criteria

1. THE Client SHALL maintain a local Entity_Cache using std::unordered_map<uint32_t, Entity> for O(1) entity lookup
2. WHEN receiving "added" entities in SnapshotDelta, THE Client SHALL create new Entity objects with ID, position (x,y), radius, mass, and type
3. WHEN receiving "removed" entities in SnapshotDelta, THE Client SHALL delete entities from cache and free associated resources
4. WHEN receiving "updated" entities in SnapshotDelta, THE Client SHALL update entity position, radius, mass, and timestamp
5. THE Client SHALL store entity properties including position (float x, y), radius (float), mass (float), entity ID (uint32_t), and entity type (player/pellet)
6. THE Client SHALL handle entity updates for both players (larger circles) and pellets (smaller circles)
7. THE Client SHALL maintain entity update timestamps for interpolation calculations
8. THE Client SHALL validate entity IDs are within valid range before cache operations
9. THE Client SHALL handle entity cache size limits to prevent memory exhaustion (maximum 10,000 entities)
10. THE Client SHALL distinguish between local player entity (from yourState) and remote entities

### Requirement 5: Input Handling

**User Story:** As a player, I want to control my character with mouse input, so that I can navigate the game world.

#### Acceptance Criteria

1. THE Client SHALL capture mouse position using SDL_GetMouseState() relative to the game window coordinates
2. THE Client SHALL calculate direction vector from screen center (640, 360) to current mouse position
3. THE Client SHALL normalize the direction vector to unit length using sqrt(dx*dx + dy*dy)
4. THE Client SHALL send Input messages when direction changes by more than 0.1 radians or 5 degrees
5. THE Client SHALL send Input messages at maximum frequency of 20 Hz (every 50 milliseconds)
6. THE Client SHALL include incrementing sequence numbers (starting from 1) in Input messages for server synchronization
7. THE Client SHALL handle SDL_QUIT events to allow graceful application exit
8. THE Client SHALL handle SDL_KEYDOWN events for ESC key to quit application
9. THE Client SHALL clamp mouse coordinates to window boundaries (0-1279, 0-719)
10. THE Client SHALL handle window focus events to pause input when window loses focus
11. THE Client SHALL store previous direction vector to calculate direction change threshold

### Requirement 6: Rendering System

**User Story:** As a player, I want to see the game world and entities, so that I can play the game effectively.

#### Acceptance Criteria

1. THE Client SHALL implement a World_Transform system to convert world coordinates to screen coordinates using camera position and zoom
2. THE Client SHALL render the player's camera view centered on the local player entity position
3. THE Client SHALL draw pellets as circles with radius 2-5 pixels using RGB color (255, 255, 0) for yellow
4. THE Client SHALL draw players as circles with radius proportional to mass (minimum 10 pixels) using RGB color (0, 255, 0) for green
5. THE Client SHALL draw local player using different color RGB (0, 0, 255) for blue to distinguish from remote players
6. THE Client SHALL draw map borders as lines or provide visual indication of world boundaries at edges
7. THE Client SHALL implement a drawCircle function using Bresenham's circle algorithm or point-based approximation
8. THE Client SHALL clear screen buffer to black (0, 0, 0) and present buffer each frame at 60 FPS target
9. THE Client SHALL implement camera zoom based on player mass (larger players see more area)
10. THE Client SHALL cull entities outside visible screen area for performance optimization
11. THE Client SHALL render entities in depth order (pellets first, then players) to handle overlapping
12. THE Client SHALL display player mass as text overlay near player circle

### Requirement 7: Movement Smoothing

**User Story:** As a player, I want smooth entity movement, so that the game feels responsive and visually appealing.

#### Acceptance Criteria

1. THE Client SHALL apply linear Interpolation to remote player positions between server updates using formula: position = lerp(oldPos, newPos, t)
2. THE Client SHALL render the local player using authoritative server state from yourState field in SnapshotDelta
3. THE Client SHALL use linear interpolation (lerp) with interpolation factor t = (currentTime - updateTime) / updateInterval
4. WHEN entities move between positions, THE Client SHALL interpolate intermediate positions at 60 FPS rendering rate
5. THE Client SHALL maintain previous position, current position, and update timestamp for each entity
6. THE Client SHALL limit interpolation time to maximum 200ms to prevent excessive lag compensation
7. THE Client SHALL handle cases where new position is received before interpolation completes
8. THE Client SHALL apply interpolation only to position coordinates, not to radius or mass changes
9. THE Client SHALL use high-resolution timer (std::chrono::high_resolution_clock) for smooth interpolation timing
10. THE Client SHALL extrapolate entity positions slightly (max 50ms) if server updates are delayed

### Requirement 8: File Organization

**User Story:** As a developer, I want a well-organized codebase, so that the client is maintainable and follows good practices.

#### Acceptance Criteria

1. THE Client SHALL organize code into /client/main.cpp for application entry point
2. THE Client SHALL implement rendering functionality in /client/render.hpp and /client/render.cpp
3. THE Client SHALL implement networking functionality in /client/net.hpp and /client/net.cpp
4. THE Client SHALL use shared protocol definitions from /shared/protocol.hpp
5. THE Client SHALL use shared mathematical utilities from /shared/math.hpp
6. THE Client SHALL include a /README.md with client build and run instructions
7. THE Client SHALL include a CMakeLists.txt for compilation configuration

### Requirement 9: Error Handling and Robustness

**User Story:** As a player, I want the client to handle errors gracefully, so that I have a stable gaming experience.

#### Acceptance Criteria

1. WHEN server disconnection occurs, THE Client SHALL display "Server disconnected" message to console within 3 seconds
2. WHEN server disconnection occurs, THE Client SHALL cleanup network resources and terminate application with exit code 1
3. WHEN invalid packets are received, THE Client SHALL validate packet size (minimum 4 bytes, maximum 65536 bytes) and continue operation
4. WHEN malformed message headers are received, THE Client SHALL log warning with packet size and source address
5. WHEN no server updates are received for 5 seconds, THE Client SHALL display "Connection timeout" warning
6. THE Client SHALL handle SDL initialization failures with specific error messages using SDL_GetError()
7. THE Client SHALL handle network connection failures (ECONNREFUSED, EHOSTUNREACH) with descriptive error messages
8. THE Client SHALL validate entity IDs are non-zero and within range [1, UINT32_MAX] before accessing Entity_Cache
9. THE Client SHALL handle memory allocation failures gracefully without crashing
10. THE Client SHALL validate world coordinates are within reasonable bounds [-100000, 100000] to prevent overflow
11. THE Client SHALL handle window resize events by updating viewport and camera calculations
12. THE Client SHALL log all errors to console with timestamp and error category (NETWORK, RENDER, INPUT)

### Requirement 10: Build and Deployment

**User Story:** As a developer, I want to build and run the client easily, so that I can test and deploy the application.

#### Acceptance Criteria

1. THE Client SHALL compile using CMake 3.16+ with C++20 standard (-std=c++20 flag)
2. THE Client SHALL link against SDL2 (libSDL2-dev) and ASIO standalone libraries with proper find_package() directives
3. THE Client SHALL accept command-line arguments: ./client --host <ip> --port <port> with validation
4. THE Client SHALL provide clear build instructions in README.md including dependency installation for Ubuntu/Debian and Windows
5. THE Client SHALL run on desktop platforms supporting SDL2 and C++20 (Linux, Windows, macOS)
6. WHEN built successfully, THE Client SHALL produce a single executable file named "agar-client" or "agar-client.exe"
7. THE Client SHALL include CMakeLists.txt with proper target_link_libraries and target_include_directories
8. THE Client SHALL support both Debug and Release build configurations with appropriate compiler flags
9. THE Client SHALL include .gitignore file excluding build artifacts and IDE-specific files
10. THE Client SHALL validate command-line arguments and display usage help with --help flag
11. THE Client SHALL exit with code 0 on successful completion and non-zero codes for different error types
12. THE Client SHALL include version information accessible via --version command-line flag

### Requirement 11: Performance and Optimization

**User Story:** As a player, I want the client to run smoothly, so that I have a responsive gaming experience.

#### Acceptance Criteria

1. THE Client SHALL maintain 60 FPS rendering rate on systems with minimum hardware requirements
2. THE Client SHALL limit memory usage to maximum 256 MB during normal operation
3. THE Client SHALL implement entity culling to avoid rendering entities outside screen bounds
4. THE Client SHALL use efficient data structures (std::unordered_map) for O(1) entity lookups
5. THE Client SHALL batch network messages when possible to reduce system call overhead
6. THE Client SHALL implement frame rate limiting to prevent excessive CPU usage
7. THE Client SHALL use double buffering for smooth rendering without screen tearing
8. THE Client SHALL optimize circle drawing algorithm for performance (avoid floating-point in inner loops)
9. THE Client SHALL limit entity cache size to prevent memory exhaustion (max 10,000 entities)
10. THE Client SHALL profile and optimize hot code paths in rendering and networking loops

### Requirement 12: Security and Input Validation

**User Story:** As a developer, I want the client to be secure against malicious input, so that players are protected from attacks.

#### Acceptance Criteria

1. THE Client SHALL validate all network input packet sizes before processing (min 4 bytes, max 65536 bytes)
2. THE Client SHALL validate entity coordinates are within reasonable world bounds to prevent integer overflow
3. THE Client SHALL validate entity IDs are non-zero and within valid range before cache operations
4. THE Client SHALL sanitize player names received from server to prevent buffer overflows
5. THE Client SHALL use bounds checking for all array and buffer access operations
6. THE Client SHALL validate message types against known protocol values before processing
7. THE Client SHALL implement timeout mechanisms to prevent infinite blocking on network operations
8. THE Client SHALL use safe string handling functions (std::string) instead of C-style char arrays
9. THE Client SHALL validate floating-point values for NaN and infinity before mathematical operations
10. THE Client SHALL implement proper resource cleanup (RAII) to prevent memory leaks and resource exhaustion