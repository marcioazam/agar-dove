# Requirements Document

## Introduction

The Agar-lite Server is a high-performance multiplayer real-time game server that manages a 2D world where players control circles that move around, consume pellets to grow larger, and interact with other players. The server must handle thousands of entities efficiently using spatial partitioning and network optimization techniques to support multiple concurrent players.

## Glossary

- **Server**: The game server application that manages the game world and player connections
- **Player**: A client-controlled circular entity that can move and consume pellets
- **Pellet**: Small consumable entities scattered throughout the world that increase player mass
- **World**: The 2D game space with configurable boundaries (default 3000x3000)
- **AOI**: Area of Interest - the visible region around a player (default radius 600)
- **Spatial_Grid**: Grid-based spatial partitioning system for efficient entity queries
- **Client**: The game client application that connects to the server
- **Tick**: A single server update cycle (20 Hz / 50ms intervals)
- **Delta**: Incremental changes sent to clients instead of full state

## Requirements

### Requirement 1: World Management

**User Story:** As a game server, I want to manage a bounded 2D world with configurable dimensions, so that players have a defined play area.

#### Acceptance Criteria

1. THE Server SHALL create a 2D world with default dimensions of 3000x3000 units
2. THE Server SHALL support configurable world dimensions through configuration parameters
3. THE Server SHALL enforce world boundaries by preventing entities from moving outside the defined area
4. THE Server SHALL maintain world state consistently across all game ticks

### Requirement 2: Player Entity Management

**User Story:** As a player, I want to control a circular character that moves based on my input, so that I can navigate the game world.

#### Acceptance Criteria

1. WHEN a player joins the game, THE Server SHALL create a circular player entity with initial mass and radius
2. WHEN the server receives valid movement input, THE Player SHALL move in the specified direction
3. WHEN a player's mass increases, THE Server SHALL recalculate the player's radius and movement speed
4. THE Server SHALL clamp player positions to stay within world boundaries
5. THE Server SHALL assign each player a unique identifier (uint32)

### Requirement 3: Pellet System

**User Story:** As a game designer, I want the world populated with consumable pellets, so that players have objectives to pursue for growth.

#### Acceptance Criteria

1. THE Server SHALL spawn a minimum of 5000 pellets throughout the world at startup
2. THE Server SHALL support configurable pellet count through configuration parameters
3. WHEN a pellet is consumed, THE Server SHALL respawn it at a random valid location
4. THE Server SHALL assign each pellet a unique identifier (uint32)
5. THE Server SHALL distribute pellets randomly across the world space

### Requirement 4: Collision Detection and Consumption

**User Story:** As a player, I want to consume pellets by touching them, so that my character can grow larger.

#### Acceptance Criteria

1. WHEN a player circle intersects with a pellet circle, THE Server SHALL register a collision
2. WHEN a collision occurs, THE Server SHALL remove the pellet from the world
3. WHEN a pellet is consumed, THE Server SHALL increase the player's mass
4. WHEN player mass increases, THE Server SHALL recalculate radius using appropriate scaling
5. WHEN player mass increases, THE Server SHALL decrease movement speed proportionally

### Requirement 5: Spatial Partitioning System

**User Story:** As a server administrator, I want efficient collision detection for thousands of entities, so that the server can handle high entity counts without performance degradation.

#### Acceptance Criteria

1. THE Spatial_Grid SHALL partition the world into uniform cells with configurable cell size
2. THE Spatial_Grid SHALL index pellets by their grid cell positions
3. WHEN querying for entities, THE Spatial_Grid SHALL return only entities in relevant cells
4. WHEN an entity moves, THE Spatial_Grid SHALL update its cell assignment if necessary
5. THE Spatial_Grid SHALL support area queries for collision detection and AOI calculations

### Requirement 6: Network Communication

**User Story:** As a game client, I want to communicate with the server using a reliable protocol, so that I can send inputs and receive game state updates.

#### Acceptance Criteria

1. THE Server SHALL accept client connections using TCP or UDP protocol
2. WHEN a client connects, THE Server SHALL handle join requests and send join acceptance
3. THE Server SHALL receive and validate player input messages with sequence numbers
4. THE Server SHALL send game state updates to clients at 20 Hz (50ms intervals)
5. THE Server SHALL implement rate limiting to prevent client spam

### Requirement 7: Area of Interest Optimization

**User Story:** As a server administrator, I want to send only relevant game data to each client, so that network bandwidth is optimized.

#### Acceptance Criteria

1. THE Server SHALL calculate AOI for each player with configurable radius (default 600)
2. WHEN sending updates, THE Server SHALL include only entities within the player's AOI
3. THE Server SHALL maintain known entity sets per client for delta calculations
4. THE Server SHALL send added entities when they enter a player's AOI
5. THE Server SHALL send removed entity IDs when they leave a player's AOI
6. THE Server SHALL send updated entities when they change within a player's AOI

### Requirement 8: Protocol Implementation

**User Story:** As a developer, I want a well-defined binary protocol, so that client-server communication is efficient and reliable.

#### Acceptance Criteria

1. THE Server SHALL implement JoinRequest message handling from clients
2. THE Server SHALL send JoinAccept messages containing player ID and world dimensions
3. THE Server SHALL process Input messages with sequence numbers and normalized movement vectors
4. THE Server SHALL send SnapshotDelta messages with server tick, player state, and entity changes
5. THE Server SHALL serialize all messages in binary format with proper endianness handling

### Requirement 9: Input Validation and Security

**User Story:** As a server administrator, I want robust input validation, so that malicious or invalid client data cannot compromise server stability.

#### Acceptance Criteria

1. WHEN receiving movement input, THE Server SHALL validate that direction vectors are not NaN or infinite
2. WHEN processing input, THE Server SHALL normalize movement vectors to prevent speed hacking
3. THE Server SHALL ignore inputs with absurd values outside acceptable ranges
4. THE Server SHALL never trust client-provided position data
5. THE Server SHALL validate all message formats before processing

### Requirement 10: Performance and Scalability

**User Story:** As a server administrator, I want the server to handle multiple concurrent players efficiently, so that the game remains responsive under load.

#### Acceptance Criteria

1. THE Server SHALL maintain consistent 20 Hz tick rate under normal load
2. THE Server SHALL use spatial partitioning to optimize collision queries
3. THE Server SHALL minimize memory allocations during runtime
4. THE Server SHALL support configurable performance parameters (cell size, entity counts)
5. THE Server SHALL handle client disconnections gracefully without affecting other players