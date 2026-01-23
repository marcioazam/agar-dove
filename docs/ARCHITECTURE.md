# Agar-lite Server Architecture

## Overview

The agar-lite server has been refactored from a monolithic architecture into a modular, dependency-injected system that emphasizes maintainability, testability, and clear separation of concerns.

## Architectural Principles

### 1. Modular Design
- Each module has a single, well-defined responsibility
- Clear boundaries between different concerns (network, game logic, configuration)
- Minimal coupling between modules

### 2. Dependency Injection
- All components use constructor injection
- Dependencies are provided through interfaces
- Enables easy testing and component substitution

### 3. Interface Segregation
- Small, focused interfaces define component contracts
- Implementation details are hidden behind interfaces
- Supports the Dependency Inversion Principle

### 4. Explicit Error Handling
- `Result<T, E>` pattern for operations that can fail
- No exceptions for expected error conditions
- Clear error propagation and handling

## Module Structure

### Core Modules (`src/core/`)

#### World Management (`src/core/world/`)
Manages the game world state and entity operations.

**Components:**
- `WorldManager`: Main orchestrator for world operations
- `WorldState`: Holds world configuration and statistics
- `EntityManager`: Manages entity lifecycle and operations
- `SpatialManager`: Provides spatial partitioning for collision detection

**Key Interfaces:**
- `IWorldManager`: World management operations
- `IEntityManager`: Entity lifecycle management
- `ISpatialManager`: Spatial queries and collision detection

#### Game Tick Processing (`src/core/game_tick/`)
Handles the game's update cycle and input processing.

**Components:**
- `GameTickOrchestrator`: Coordinates the entire tick process
- `TickScheduler`: Manages timing and scheduling
- `EventProcessor`: Processes player inputs and validates them
- `GameStateUpdater`: Updates game state based on processed events

**Key Interfaces:**
- `IGameTick`: Main game tick interface
- `IEventProcessor`: Input processing and validation
- `IGameStateUpdater`: Game state updates

### Network Layer (`src/network/`)

#### Server Management (`src/network/server/`)
Handles network connections and communication.

**Components:**
- `NetworkServer`: Main TCP server using Boost.Asio
- `ConnectionManager`: Manages individual client connections
- `ProtocolHandler`: Handles message serialization/deserialization

#### Protocol Definitions (`src/network/protocol/`)
Defines the communication protocol between client and server.

**Components:**
- `protocol_core.hpp`: Core protocol utilities
- `messaging_protocol.hpp`: Message serialization
- `authentication_protocol.hpp`: Authentication messages
- `game_state_protocol.hpp`: Game state messages

### Configuration Management (`src/config/`)
Handles server configuration parsing, validation, and access.

**Components:**
- `ConfigParser`: Parses configuration from files and command line
- `ConfigValidator`: Validates configuration parameters
- `ConfigStorage`: Provides thread-safe configuration access

### Utility Modules (`src/utils/`)
Common utilities and helper functions.

**Components:**
- `CodeAnalyzer`: Code analysis tools for refactoring
- `Logger`: Logging utilities
- `RefactoringOrchestrator`: Coordinates refactoring operations

## Dependency Injection Framework

### Container (`include/agar_server/di_container.hpp`)
A lightweight dependency injection container that supports:
- Interface registration and resolution
- Singleton and transient lifetimes
- Constructor injection
- Circular dependency detection

### Usage Pattern
```cpp
// Registration
container.register_singleton<IWorldManager, WorldManager>();
container.register_transient<IEventProcessor, EventProcessor>();

// Resolution
auto world_manager = container.resolve<IWorldManager>();
```

## Error Handling

### Result Pattern (`include/agar_server/result.hpp`)
All operations that can fail return a `Result<T, E>` type:

```cpp
Result<Player, std::string> add_player(const std::string& name) {
    if (name.empty()) {
        return Err("Player name cannot be empty");
    }
    return Ok(Player{name});
}
```

### Error Categories
- **Configuration Errors**: Invalid configuration parameters
- **Network Errors**: Connection and protocol issues
- **Game Logic Errors**: Invalid game state operations
- **Resource Errors**: Memory or file system issues

## Testing Strategy

### Unit Tests (`tests/unit/`)
- Test individual components in isolation
- Use dependency injection for mocking
- Focus on specific examples and edge cases

### Property-Based Tests (`tests/property_test_*.cpp`)
- Test universal properties across randomized inputs
- Validate correctness properties defined in the design
- Minimum 100 iterations per property

### Integration Tests
- Test component interactions
- Validate end-to-end functionality
- Ensure refactoring preserves behavior

## Performance Considerations

### Spatial Partitioning
- Uniform grid for O(1) entity insertion/removal
- Efficient area queries for collision detection
- Configurable cell size based on entity density

### Memory Management
- Minimal runtime allocations during gameplay
- Object pooling for frequently created/destroyed objects
- RAII for automatic resource cleanup

### Network Optimization
- Area of Interest (AOI) system reduces network traffic
- Delta updates send only changed entities
- Binary protocol for efficient serialization

## Migration Strategy

The refactoring was performed incrementally:

1. **Infrastructure Setup**: Created module structure and DI framework
2. **Interface Definition**: Defined core interfaces and contracts
3. **Component Extraction**: Split monolithic files into focused modules
4. **Dependency Injection**: Wired components through DI container
5. **Testing**: Added comprehensive unit and property-based tests
6. **Validation**: Ensured functionality preservation throughout

## Future Considerations

### Scalability
- Consider horizontal scaling with multiple server instances
- Implement load balancing for high player counts
- Add metrics and monitoring for performance tracking

### Extensibility
- Plugin system for game rules and mechanics
- Configuration-driven feature toggles
- Hot-reloading of game logic components

### Reliability
- Add circuit breakers for external dependencies
- Implement graceful degradation under load
- Add comprehensive logging and observability