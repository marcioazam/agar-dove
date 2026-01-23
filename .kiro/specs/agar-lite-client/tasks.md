# Implementation Plan: Agar-lite Multiplayer Client

## Overview

This implementation plan breaks down the Agar-lite multiplayer client into discrete coding tasks that build incrementally toward a complete C++20 desktop application. The client uses SDL2 for graphics and ASIO for networking, connecting to an authoritative game server to provide real-time multiplayer gameplay.

Each task builds on previous work and includes comprehensive testing to ensure correctness and robustness. The implementation follows modern C++ practices with RAII, smart pointers, and proper error handling.

## Tasks

- [x] 1. Project Setup and Build System
  - Create CMakeLists.txt with C++20 standard and dependency management
  - Set up directory structure (/client, /shared, /tests)
  - Configure SDL2 and ASIO standalone library linking
  - Create .gitignore for build artifacts and IDE files
  - _Requirements: 8.7, 10.1, 10.2, 10.9_

- [x] 2. Shared Protocol Implementation
  - [x] 2.1 Create shared protocol header (/shared/protocol.hpp)
    - Define MessageType enum and all message structures
    - Implement JoinRequest, JoinAccept, Input, and SnapshotDelta
    - Add EntityType enum and EntityData structure
    - _Requirements: 3.1, 4.5_

  - [x] 2.2 Write property test for message serialization
    - **Property 8: Message serialization round-trip**
    - **Validates: Requirements 3.9**

  - [x] 2.3 Create shared math utilities (/shared/math.hpp)
    - Implement vector normalization and distance functions
    - Add coordinate transformation utilities
    - Include interpolation and extrapolation functions
    - _Requirements: 5.3, 6.1, 7.1_

  - [x] 2.4 Write property tests for math utilities
    - **Property 14: Direction vector calculation**
    - **Property 17: World-to-screen coordinate transformation**
    - **Validates: Requirements 5.2, 5.3, 6.1**

- [x] 3. Core Application Framework
  - [x] 3.1 Implement main application entry point (/client/main.cpp)
    - Add command-line argument parsing (--host, --port, --help, --version)
    - Create GameClient class with initialization and main loop
    - Implement proper error handling and exit codes
    - _Requirements: 1.1, 1.5, 2.2, 10.10, 10.11, 10.12_

  - [x] 3.2 Write property test for command-line parsing
    - **Property 2: Command-line argument processing**
    - **Validates: Requirements 2.2**

  - [x] 3.3 Create GameClient class structure
    - Define core game loop with 60 FPS target
    - Integrate NetworkManager, InputManager, GameStateManager, and Renderer
    - Implement initialization and shutdown sequences
    - _Requirements: 1.5, 6.8_

  - [x] 3.4 Write unit tests for GameClient lifecycle
    - Test initialization success and failure cases
    - Test shutdown cleanup and resource management
    - _Requirements: 1.1, 9.5, 9.6_

- [x] 4. Checkpoint - Basic Framework Complete
  - Ensure all tests pass, ask the user if questions arise.

- [x] 5. Network Communication Layer
  - [x] 5.1 Implement NetworkManager class (/client/net.hpp, /client/net.cpp)
    - Create ASIO-based TCP client with async operations
    - Implement connection establishment with timeout handling
    - Add message sending and receiving with proper buffering
    - _Requirements: 1.3, 2.1, 2.3, 2.8_

  - [x] 5.2 Write property test for network connection
    - **Property 1: Network connection establishment**
    - **Validates: Requirements 2.1, 2.3**

  - [x] 5.3 Implement protocol message handling
    - Add JoinRequest sending on connection establishment
    - Implement JoinAccept processing and player ID extraction
    - Create SnapshotDelta parsing with entity arrays
    - _Requirements: 2.4, 2.5, 2.7, 3.2, 3.3, 3.5_

  - [x] 5.4 Write property tests for message processing
    - **Property 3: JoinRequest message transmission**
    - **Property 4: JoinAccept message processing**
    - **Property 6: SnapshotDelta message processing**
    - **Validates: Requirements 2.4, 2.5, 2.7, 3.2, 3.3, 3.5**

  - [x] 5.5 Add network error handling and validation
    - Implement packet size and message ID validation
    - Add connection timeout and disconnection detection
    - Create proper error logging with categories
    - _Requirements: 2.9, 2.10, 3.6, 3.7, 3.8, 9.1, 9.2, 9.4, 9.12_

  - [x] 5.6 Write property tests for network validation
    - **Property 7: Network error handling**
    - **Property 9: Packet validation**
    - **Validates: Requirements 2.10, 3.6, 3.7, 3.8**

- [x] 6. Input Management System
  - [x] 6.1 Implement InputManager class
    - Create SDL event processing loop
    - Add mouse position capture and direction calculation
    - Implement direction change threshold detection
    - _Requirements: 5.1, 5.2, 5.4, 5.7, 5.8_

  - [x] 6.2 Write property tests for input processing
    - **Property 14: Direction vector calculation**
    - **Property 15: Input threshold detection**
    - **Property 16: Mouse coordinate clamping**
    - **Validates: Requirements 5.2, 5.3, 5.4, 5.9**

  - [x] 6.3 Add input message generation and timing
    - Implement 20 Hz input sending with sequence numbers
    - Add input state tracking and change detection
    - Handle window focus events for input pausing
    - _Requirements: 2.6, 5.5, 5.6, 5.10_

  - [x] 6.4 Write property test for input message format
    - **Property 5: Input message format and sequencing**
    - **Validates: Requirements 2.6, 5.6**

- [x] 7. Game State Management
  - [x] 7.1 Implement GameStateManager class
    - Create entity cache using std::unordered_map for O(1) lookup
    - Add entity addition, removal, and update operations
    - Implement local player state tracking from yourState
    - _Requirements: 4.1, 4.2, 4.3, 4.4, 4.10_

  - [x] 7.2 Write property tests for entity management
    - **Property 11: Entity cache operations**
    - **Property 12: Entity property storage**
    - **Property 13: Entity ID validation**
    - **Validates: Requirements 4.2, 4.3, 4.4, 4.5, 4.8**

  - [x] 7.3 Add entity interpolation system
    - Implement linear interpolation for remote entities
    - Add timestamp tracking for smooth movement
    - Create interpolation time limiting and extrapolation
    - _Requirements: 4.7, 7.1, 7.3, 7.4, 7.5, 7.6, 7.7, 7.10_

  - [x] 7.4 Write property tests for interpolation
    - **Property 22: Position interpolation**
    - **Property 24: Interpolation data maintenance**
    - **Property 25: Interpolation time limiting**
    - **Property 26: Position-only interpolation**
    - **Property 27: Position extrapolation**
    - **Validates: Requirements 7.1, 7.3, 7.5, 7.6, 7.8, 7.10**

  - [x] 7.5 Implement entity validation and limits
    - Add entity ID range validation
    - Implement cache size limits (max 10,000 entities)
    - Add coordinate bounds checking
    - _Requirements: 4.8, 4.9, 9.10_

- [x] 8. Checkpoint - Core Logic Complete
  - Ensure all tests pass, ask the user if questions arise.

- [x] 9. Rendering System
  - [x] 9.1 Implement Renderer class (/client/render.hpp, /client/render.cpp)
    - Create SDL2 window and renderer initialization
    - Implement basic rendering loop with frame clearing
    - Add proper SDL resource cleanup in destructor
    - _Requirements: 1.2, 1.4, 6.8, 9.5_

  - [x] 9.2 Write unit tests for renderer initialization
    - Test SDL initialization success and failure cases
    - Test window creation with correct dimensions
    - _Requirements: 1.4, 9.5**

  - [x] 9.3 Implement camera and world transform system
    - Create Camera class with position and zoom tracking
    - Add world-to-screen coordinate transformation
    - Implement camera following with smooth movement
    - _Requirements: 6.1, 6.2, 6.9_

  - [x] 9.4 Write property tests for camera system
    - **Property 17: World-to-screen coordinate transformation**
    - **Property 18: Camera following behavior**
    - **Validates: Requirements 6.1, 6.2, 6.9**

  - [x] 9.5 Create circle drawing implementation
    - Implement drawCircle function using Bresenham's algorithm
    - Add filled circle drawing for entity rendering
    - Optimize for performance without floating-point in inner loops
    - _Requirements: 6.7, 11.8_

  - [x] 9.6 Write property test for circle drawing
    - **Property 20: Circle drawing algorithm**
    - **Validates: Requirements 6.7**

- [x] 10. Entity Rendering
  - [x] 10.1 Implement entity drawing functions
    - Add pellet rendering with yellow color and small radius
    - Create player rendering with green color and mass-based radius
    - Implement local player rendering with blue color distinction
    - _Requirements: 6.3, 6.4, 6.5_

  - [x] 10.2 Write property test for player radius calculation
    - **Property 19: Player radius calculation**
    - **Validates: Requirements 6.4**

  - [x] 10.3 Add entity culling and optimization
    - Implement screen bounds checking for entity visibility
    - Add entity depth ordering (pellets first, then players)
    - Create performance optimizations for large entity counts
    - _Requirements: 6.10, 6.11, 11.3, 11.9_

  - [x] 10.4 Write property test for entity culling
    - **Property 21: Entity culling**
    - **Validates: Requirements 6.10**

  - [x] 10.5 Add world boundary rendering
    - Implement map border drawing as lines
    - Add visual indication of world boundaries
    - Handle camera positioning at world edges
    - _Requirements: 6.6_

- [x] 11. Integration and Polish
  - [x] 11.1 Wire all components together in main game loop
    - Connect input processing to network message sending
    - Link network updates to game state management
    - Integrate game state with rendering system
    - _Requirements: 1.5_

  - [x] 11.2 Write integration tests
    - Test complete message flow from input to rendering
    - Test entity lifecycle from server updates to display
    - _Requirements: All integration points_

  - [x] 11.3 Add performance monitoring and optimization
    - Implement frame rate limiting to 60 FPS
    - Add memory usage monitoring and limits
    - Optimize hot paths in rendering and networking
    - _Requirements: 6.8, 11.1, 11.2, 11.5, 11.6_

  - [x] 11.4 Implement comprehensive error handling
    - Add structured logging with timestamps and categories
    - Implement graceful degradation for non-critical errors
    - Create proper resource cleanup on all exit paths
    - _Requirements: 9.1, 9.2, 9.9, 9.12_

- [x] 12. Documentation and Build Instructions
  - [x] 12.1 Create comprehensive README.md
    - Add build instructions for Ubuntu/Debian and Windows
    - Include dependency installation commands
    - Document command-line usage and examples
    - _Requirements: 10.4_

  - [x] 12.2 Add example usage and troubleshooting
    - Provide example server connection commands
    - Document common error messages and solutions
    - Include performance tuning recommendations
    - _Requirements: 10.4_

- [x] 13. Final Testing and Validation
  - [x] 13.1 Run complete property-based test suite
    - Execute all 27 correctness properties with 100+ iterations each
    - Validate all network protocol compliance
    - Test mathematical correctness of interpolation and transforms

  - [x] 13.2 Perform integration testing
    - Test complete client-server interaction scenarios
    - Validate error handling under various network conditions
    - Test performance under high entity counts

  - [x] 13.3 Security and robustness validation
    - Test input validation with malformed network packets
    - Validate memory safety and resource cleanup
    - Test graceful handling of extreme inputs
    - _Requirements: 12.1, 12.2, 12.3, 12.4, 12.5, 12.6, 12.7, 12.8, 12.9, 12.10_

- [x] 14. Final Checkpoint - Complete Implementation
  - Ensure all tests pass, ask the user if questions arise.

## Notes

- Each task references specific requirements for traceability
- Checkpoints ensure incremental validation and allow for user feedback
- Property tests validate universal correctness properties with 100+ iterations
- Unit tests validate specific examples and edge cases
- The implementation follows modern C++ practices with RAII and smart pointers
- All network input is validated for security and robustness
- Performance optimizations are included to maintain 60 FPS rendering