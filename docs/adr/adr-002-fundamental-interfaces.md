# ADR-002: Fundamental Interface Design

## Status
Accepted

## Context
The agar-lite-server refactoring requires clear contracts between major components to enable dependency injection, testability, and loose coupling. The existing codebase has tight coupling between components, making it difficult to test and maintain.

Requirements 3.2, 3.3, and 8.2 mandate:
- Clear contracts between components
- Result<T, E> pattern for error handling  
- Support for dependency injection and testability

## Decision
We will implement three fundamental interfaces with comprehensive error handling:

### 1. IWorldManager
- Manages game world state and entity operations
- Provides spatial queries and entity lifecycle management
- Uses Result<T> for operations that can fail
- Thread-safe design for concurrent access

### 2. INetworkServer  
- Handles client connections and message routing
- Supports asynchronous operations with callbacks
- Comprehensive connection management (connect/disconnect/broadcast)
- Proper error handling for network failures

### 3. IConfigurationManager
- Manages server and game configuration loading/validation
- Supports multiple configuration sources (files, command line)
- Validates configuration parameters with detailed error reporting
- Provides configuration reloading capabilities

### 4. Supporting Infrastructure
- **Result<T, E> Pattern**: Type-safe error handling avoiding exceptions
- **Data Types**: Comprehensive type definitions (Vec2, BoundingBox, EntityId, etc.)
- **IEntity & IMessage**: Core interfaces for game objects and network protocol
- **ILogger**: Structured logging with severity levels

## Implementation Details

### Error Handling Strategy
```cpp
// Void operations
Result<void> operation() {
    if (error_condition) return error<void>("Error message");
    return ok();
}

// Value-returning operations  
Result<EntityId> add_entity(std::unique_ptr<IEntity> entity) {
    if (!entity) return error<EntityId>("Invalid entity");
    EntityId id = generate_id();
    return ok(id);
}
```

### Input Validation
- All interface methods validate input parameters
- Configuration structures include `is_valid()` methods
- EntityId uses generation numbers to prevent stale references
- Vec2 includes `is_valid()` to detect NaN/infinity

### Security Considerations
- No raw pointers in public interfaces (use smart pointers)
- Input validation on all public methods
- Bounds checking for all numeric parameters
- Safe defaults for invalid configurations

## Consequences

### Positive
- **Testability**: All interfaces support mock implementations
- **Loose Coupling**: Components depend on abstractions, not implementations
- **Error Safety**: Result pattern prevents silent failures
- **Type Safety**: Strong typing prevents common errors
- **Maintainability**: Clear contracts make code easier to understand

### Negative
- **Complexity**: Result pattern adds verbosity to error handling
- **Performance**: Virtual function calls have slight overhead
- **Learning Curve**: Developers must understand Result pattern

### Neutral
- **Code Size**: Interfaces add lines but improve organization
- **Compilation Time**: Template-heavy Result pattern may slow compilation

## Alternatives Considered

### 1. Exception-Based Error Handling
**Rejected**: Exceptions are expensive and make control flow unclear. The Result pattern provides explicit error handling that's easier to reason about.

### 2. C-Style Error Codes
**Rejected**: Error codes are easy to ignore and don't compose well. Result<T> forces error handling and provides type safety.

### 3. Callback-Based Interfaces
**Rejected**: Callbacks make interfaces complex and hard to test. Direct method calls with Result types are simpler and more testable.

### 4. Single Monolithic Interface
**Rejected**: Large interfaces violate Interface Segregation Principle. Separate interfaces allow components to depend only on what they need.

## Implementation Notes

### File Organization
- `include/agar_server/interfaces.hpp`: Core interface definitions
- `include/agar_server/data_types.hpp`: Supporting data structures  
- `include/agar_server/result.hpp`: Result pattern implementation
- `tests/test_interfaces.cpp`: Comprehensive interface tests

### Dependency Injection Support
All interfaces are designed for constructor injection:
```cpp
class GameServer {
    std::shared_ptr<IWorldManager> world_manager_;
    std::shared_ptr<INetworkServer> network_server_;
    std::shared_ptr<IConfigurationManager> config_manager_;
    
public:
    GameServer(std::shared_ptr<IWorldManager> world,
               std::shared_ptr<INetworkServer> network,
               std::shared_ptr<IConfigurationManager> config)
        : world_manager_(world), network_server_(network), config_manager_(config) {}
};
```

### Testing Strategy
- Mock implementations for all interfaces
- Property-based tests for data structures
- Unit tests for Result pattern edge cases
- Integration tests for interface interactions

## Validation
- All interfaces compile without warnings
- Comprehensive test suite covers success and error paths
- Mock implementations demonstrate testability
- DIContainer integration verified

This design establishes the foundation for the refactored architecture, enabling the subsequent tasks to build upon these stable contracts.