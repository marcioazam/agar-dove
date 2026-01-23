# Implementation Plan: Agar-lite Server

## Overview

This implementation plan breaks down the agar-lite server development into discrete, incremental coding tasks. Each task builds upon previous work, ensuring the server can be developed and tested incrementally. The approach follows a bottom-up strategy: core data structures → spatial optimization → networking → game logic → integration.

## Tasks

- [x] 1. Set up project structure and build system
  - Create CMakeLists.txt with C++20 support and Boost.Asio dependency
  - Set up directory structure: /server, /shared, /tests
  - Configure compiler flags for optimization and debugging
  - _Requirements: All (foundation)_

- [x] 2. Implement core data structures and math utilities
  - [x] 2.1 Create shared math utilities (Vec2, collision detection)
    - Implement Vec2 class with operators and utility methods
    - Add circle-circle collision detection functions
    - Add boundary clamping and normalization utilities
    - _Requirements: 1.3, 4.1_
  
  - [x] 2.2 Write property test for Vec2 operations
    - **Property 1: Vector operations preserve mathematical properties**
    - **Validates: Requirements 1.3, 4.1**
  
  - [x] 2.3 Implement Entity base class and derived types (Player, Pellet)
    - Create Entity interface with virtual methods
    - Implement Player class with mass-radius-speed calculations
    - Implement Pellet class with fixed properties
    - _Requirements: 2.1, 2.3, 3.1_
  
  - [x] 2.4 Write property test for mass-radius-speed relationship
    - **Property 3: Mass-Radius-Speed Relationship**
    - **Validates: Requirements 2.3**

- [x] 3. Implement spatial partitioning system
  - [x] 3.1 Create SpatialGrid class with cell-based indexing
    - Implement uniform grid with configurable cell size
    - Add entity insertion, removal, and update methods
    - Implement area and cell query methods
    - _Requirements: 5.1, 5.2, 5.3, 5.4, 5.5_
  
  - [x] 3.2 Write property test for spatial grid correctness
    - **Property 8: Spatial Grid Cell Assignment**
    - **Validates: Requirements 5.2, 5.4**
  
  - [x] 3.3 Write property test for spatial queries
    - **Property 9: Spatial Grid Query Correctness**
    - **Validates: Requirements 5.3, 5.5**

- [x] 4. Implement protocol and message serialization
  - [x] 4.1 Create protocol message structures and serialization
    - Define message headers and data structures with packed attributes
    - Implement binary serialization with endianness handling
    - Add message validation and parsing functions
    - _Requirements: 8.1, 8.2, 8.3, 8.4, 8.5_
  
  - [x] 4.2 Write property test for message serialization
    - **Property 13: Message Serialization Round-trip**
    - **Validates: Requirements 8.5**
  
  - [x] 4.3 Implement input validation and sanitization
    - Add NaN/infinity checks for floating-point inputs
    - Implement vector normalization and range validation
    - Add message format validation
    - _Requirements: 9.1, 9.2, 9.3, 9.5_
  
  - [x] 4.4 Write property test for input validation
    - **Property 10: Input Validation Completeness**
    - **Validates: Requirements 9.1, 9.2, 9.3, 9.5**

- [x] 5. Checkpoint - Core systems validation
  - Ensure all tests pass, ask the user if questions arise.

- [x] 6. Implement networking layer with Boost.Asio
  - [x] 6.1 Create TCP server and connection management
    - Implement asynchronous TCP server using Boost.Asio
    - Add connection lifecycle management and cleanup
    - Implement message queuing and rate limiting per connection
    - _Requirements: 6.1, 6.2, 6.5_
  
  - [x] 6.2 Write property test for rate limiting
    - **Property 14: Rate Limiting Enforcement**
    - **Validates: Requirements 6.5**
  
  - [x] 6.3 Implement connection protocol handling
    - Add JoinRequest/JoinAccept message handling
    - Implement player authentication and ID assignment
    - Add graceful disconnection handling
    - _Requirements: 6.2, 2.5, 10.5_
  
  - [x] 6.4 Write property test for client disconnection isolation
    - **Property 15: Client Disconnection Isolation**
    - **Validates: Requirements 10.5**

- [x] 7. Implement game world and entity management
  - [x] 7.1 Create World class with entity management
    - Implement world initialization with configurable dimensions
    - Add player and pellet creation/destruction methods
    - Integrate spatial grid for entity indexing
    - _Requirements: 1.1, 1.2, 1.4, 3.1, 3.2_
  
  - [x] 7.2 Write property test for world boundary enforcement
    - **Property 1: World Boundary Enforcement**
    - **Validates: Requirements 1.3**
  
  - [x] 7.3 Write property test for configuration parameters
    - **Property 2: Configuration Parameter Application**
    - **Validates: Requirements 1.2, 3.2, 10.4**
  
  - [x] 7.4 Implement collision detection and pellet consumption
    - Add collision detection using spatial grid queries
    - Implement pellet consumption and mass increase logic
    - Add pellet respawning with random positioning
    - _Requirements: 4.1, 4.2, 4.3, 3.3_
  
  - [x] 7.5 Write property test for collision detection
    - **Property 6: Collision Detection Accuracy**
    - **Validates: Requirements 4.1**
  
  - [x] 7.6 Write property test for collision consequences
    - **Property 7: Collision Consequences**
    - **Validates: Requirements 4.2, 4.3**

- [x] 8. Implement Area of Interest (AOI) system
  - [x] 8.1 Create AOI manager for per-player visibility
    - Implement AOI calculation using spatial grid queries
    - Add entity tracking per client (known entities)
    - Implement delta calculation (added/removed/updated entities)
    - _Requirements: 7.1, 7.2, 7.3, 7.4, 7.5, 7.6_
  
  - [x] 8.2 Write property test for AOI calculation
    - **Property 11: AOI Calculation Accuracy**
    - **Validates: Requirements 7.1, 7.2**
  
  - [x] 8.3 Write property test for AOI delta updates
    - **Property 12: AOI Delta Updates**
    - **Validates: Requirements 7.4, 7.5, 7.6**

- [x] 9. Implement game tick system and main loop
  - [x] 9.1 Create tick scheduler with 20 Hz timing
    - Implement fixed-timestep game loop
    - Add input processing queue per tick
    - Integrate collision detection and world updates
    - _Requirements: 6.4, 10.1_
  
  - [x] 9.2 Implement player movement and input processing
    - Add input validation and movement calculation
    - Implement boundary clamping for player positions
    - Add sequence number tracking for input messages
    - _Requirements: 2.2, 6.3, 8.3_
  
  - [x] 9.3 Write unit tests for tick processing
    - Test tick timing consistency
    - Test input processing order
    - _Requirements: 6.4_

- [x] 10. Implement server configuration and startup
  - [x] 10.1 Create configuration system and command-line parsing
    - Implement ServerConfig structure with defaults
    - Add command-line argument parsing (--port, --config)
    - Add configuration file loading (JSON/INI format)
    - _Requirements: 1.2, 3.2, 5.1, 7.1, 10.4_
  
  - [x] 10.2 Create main server application entry point
    - Implement main() function with proper initialization
    - Add signal handling for graceful shutdown
    - Integrate all components into running server
    - _Requirements: All (integration)_

- [x] 11. Final integration and testing
  - [x] 11.1 Wire all components together in main server loop
    - Connect networking layer to game world
    - Integrate AOI system with message sending
    - Add error handling and logging throughout
    - _Requirements: All (integration)_
  
  - [x] 11.2 Write integration tests for multi-client scenarios
    - Test multiple clients connecting simultaneously
    - Test client interactions and state synchronization
    - _Requirements: 6.2, 7.3, 10.5_
  
  - [x] 11.3 Write property tests for entity ID uniqueness
    - **Property 4: Entity ID Uniqueness**
    - **Validates: Requirements 2.5, 3.4**
  
  - [x] 11.4 Write property test for pellet respawn validity
    - **Property 5: Pellet Respawn Location Validity**
    - **Validates: Requirements 3.3**

- [x] 12. Final checkpoint - Complete system validation
  - Ensure all tests pass, ask the user if questions arise.

## Notes

- All tasks are required for comprehensive validation and testing
- Each task references specific requirements for traceability
- Checkpoints ensure incremental validation and allow for user feedback
- Property tests validate universal correctness properties with 100+ iterations
- Unit tests validate specific examples and edge cases
- Integration tests ensure components work together correctly
- The implementation uses C++20 features and Boost.Asio for networking
- CMake build system supports cross-platform compilation and dependency management