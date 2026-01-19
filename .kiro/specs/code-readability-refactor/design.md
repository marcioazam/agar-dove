# Design Document: Code Readability Refactor

## Overview

This design outlines a comprehensive refactoring strategy for the agar-lite-server C++ multiplayer game server to improve code readability, maintainability, and testability. The refactoring will transform the current monolithic structure into a modular, well-organized architecture following SOLID principles and C++ best practices.

The approach emphasizes incremental, safe transformations that preserve existing functionality while systematically addressing the identified issues: oversized files, mixed responsibilities, tight coupling, and inconsistent naming conventions.

## Architecture

### Current Architecture Issues

The existing codebase exhibits several architectural anti-patterns:
- **God Objects**: Files like `protocol.hpp` (1142 lines) contain too many responsibilities
- **Tight Coupling**: Direct dependencies between unrelated components
- **Mixed Concerns**: Single files handling multiple distinct responsibilities
- **Poor Separation**: Business logic mixed with infrastructure concerns

### Target Architecture

The refactored architecture will follow a layered approach with clear separation of concerns:

```
agar-lite-server/
├── src/
│   ├── core/                    # Core game logic
│   │   ├── world/              # World state management
│   │   ├── entities/           # Entity system
│   │   └── game_tick/          # Game loop and timing
│   ├── network/                # Network layer
│   │   ├── connection/         # Connection management
│   │   ├── protocol/           # Protocol definitions
│   │   └── server/             # Network server
│   ├── config/                 # Configuration management
│   │   ├── parser/             # Configuration parsing
│   │   ├── validator/          # Configuration validation
│   │   └── storage/            # Configuration storage
│   ├── spatial/                # Spatial optimization
│   │   ├── grid/               # Spatial grid
│   │   └── aoi/                # Area of interest
│   └── utils/                  # Utility functions
│       ├── math/               # Mathematical utilities
│       └── common/             # Common utilities
├── include/
│   └── agar_server/            # Public interfaces
└── tests/
    ├── unit/                   # Unit tests
    └── integration/            # Integration tests
```

### Architectural Principles

1. **Dependency Inversion**: High-level modules depend on abstractions, not concretions
2. **Interface Segregation**: Clients depend only on interfaces they use
3. **Single Responsibility**: Each module has one reason to change
4. **Open/Closed**: Open for extension, closed for modification
5. **Liskov Substitution**: Derived classes must be substitutable for base classes

## Components and Interfaces

### Core Interfaces

#### IWorldManager
```cpp
class IWorldManager {
public:
    virtual ~IWorldManager() = default;
    virtual void update(float delta_time) = 0;
    virtual void add_entity(std::unique_ptr<IEntity> entity) = 0;
    virtual void remove_entity(EntityId id) = 0;
    virtual std::vector<IEntity*> get_entities_in_area(const BoundingBox& area) = 0;
};
```

#### INetworkServer
```cpp
class INetworkServer {
public:
    virtual ~INetworkServer() = default;
    virtual bool start(const ServerConfig& config) = 0;
    virtual void stop() = 0;
    virtual void broadcast_message(const IMessage& message) = 0;
    virtual void send_to_client(ClientId id, const IMessage& message) = 0;
};
```

#### IConfigurationManager
```cpp
class IConfigurationManager {
public:
    virtual ~IConfigurationManager() = default;
    virtual bool load_from_file(const std::string& filename) = 0;
    virtual bool validate() const = 0;
    virtual ServerConfig get_server_config() const = 0;
    virtual GameConfig get_game_config() const = 0;
};
```

### Component Breakdown

#### Network Layer Components

**ConnectionManager**: Handles individual client connections
- Manages connection lifecycle (connect, disconnect, timeout)
- Tracks connection state and metadata
- Provides connection-specific operations

**ProtocolHandler**: Processes protocol messages
- Serializes/deserializes messages
- Validates message format and content
- Routes messages to appropriate handlers

**NetworkServer**: Orchestrates network operations
- Manages server socket and listening
- Coordinates connection and protocol handlers
- Provides high-level network interface

#### Core Game Components

**WorldState**: Maintains game world state
- Tracks all entities and their states
- Manages world boundaries and rules
- Provides world query operations

**GameTicker**: Manages game loop timing
- Controls tick rate and timing
- Schedules periodic operations
- Handles time-based game events

**EntityManager**: Manages entity lifecycle
- Creates, updates, and destroys entities
- Maintains entity relationships
- Provides entity lookup and iteration

#### Configuration Components

**ConfigParser**: Parses configuration files
- Supports multiple configuration formats
- Handles parsing errors gracefully
- Provides structured configuration data

**ConfigValidator**: Validates configuration values
- Checks value ranges and constraints
- Validates configuration consistency
- Reports validation errors with context

**ConfigStorage**: Stores and provides configuration access
- Caches parsed configuration
- Provides type-safe configuration access
- Supports configuration updates

## Data Models

### Core Data Structures

#### Entity System
```cpp
struct EntityId {
    uint32_t id;
    uint32_t generation;
    
    bool operator==(const EntityId& other) const noexcept;
    bool operator<(const EntityId& other) const noexcept;
};

class IEntity {
public:
    virtual ~IEntity() = default;
    virtual EntityId get_id() const = 0;
    virtual Vec2 get_position() const = 0;
    virtual void set_position(const Vec2& position) = 0;
    virtual float get_radius() const = 0;
    virtual EntityType get_type() const = 0;
};
```

#### Network Protocol
```cpp
enum class MessageType : uint8_t {
    CONNECT = 1,
    DISCONNECT = 2,
    PLAYER_UPDATE = 3,
    WORLD_STATE = 4,
    GAME_EVENT = 5
};

struct MessageHeader {
    MessageType type;
    uint16_t length;
    uint32_t sequence;
};

class IMessage {
public:
    virtual ~IMessage() = default;
    virtual MessageType get_type() const = 0;
    virtual size_t serialize(uint8_t* buffer, size_t buffer_size) const = 0;
    virtual bool deserialize(const uint8_t* buffer, size_t buffer_size) = 0;
};
```

#### Configuration Models
```cpp
struct ServerConfig {
    std::string host = "localhost";
    uint16_t port = 8080;
    size_t max_connections = 100;
    std::chrono::milliseconds connection_timeout{30000};
    size_t buffer_size = 4096;
};

struct GameConfig {
    float tick_rate = 60.0f;
    Vec2 world_size{1000.0f, 1000.0f};
    float max_player_speed = 100.0f;
    size_t max_entities = 1000;
};
```

### Spatial Data Structures
```cpp
struct BoundingBox {
    Vec2 min;
    Vec2 max;
    
    bool contains(const Vec2& point) const noexcept;
    bool intersects(const BoundingBox& other) const noexcept;
};

class ISpatialGrid {
public:
    virtual ~ISpatialGrid() = default;
    virtual void insert(EntityId id, const BoundingBox& bounds) = 0;
    virtual void update(EntityId id, const BoundingBox& bounds) = 0;
    virtual void remove(EntityId id) = 0;
    virtual std::vector<EntityId> query(const BoundingBox& area) const = 0;
};
```

## Error Handling

### Error Categories

#### Configuration Errors
- **ParseError**: Configuration file parsing failures
- **ValidationError**: Configuration validation failures
- **FileError**: Configuration file access issues

#### Network Errors
- **ConnectionError**: Client connection issues
- **ProtocolError**: Message protocol violations
- **TimeoutError**: Network operation timeouts

#### Game Logic Errors
- **EntityError**: Entity management failures
- **WorldError**: World state inconsistencies
- **TickError**: Game loop timing issues

### Error Handling Strategy

#### Result Pattern Implementation
```cpp
template<typename T, typename E = std::string>
class Result {
private:
    std::variant<T, E> value_;
    
public:
    Result(T&& value) : value_(std::move(value)) {}
    Result(const E& error) : value_(error) {}
    
    bool is_ok() const noexcept { return std::holds_alternative<T>(value_); }
    bool is_error() const noexcept { return std::holds_alternative<E>(value_); }
    
    const T& value() const { return std::get<T>(value_); }
    const E& error() const { return std::get<E>(value_); }
};
```

#### Error Propagation
```cpp
class ConfigurationManager : public IConfigurationManager {
public:
    Result<ServerConfig, ConfigError> load_server_config(const std::string& filename) override {
        auto parse_result = parser_.parse_file(filename);
        if (parse_result.is_error()) {
            return ConfigError{ConfigError::Type::PARSE_FAILED, parse_result.error()};
        }
        
        auto validation_result = validator_.validate_server_config(parse_result.value());
        if (validation_result.is_error()) {
            return ConfigError{ConfigError::Type::VALIDATION_FAILED, validation_result.error()};
        }
        
        return parse_result.value();
    }
};
```

### Logging Strategy

#### Structured Logging
```cpp
enum class LogLevel {
    DEBUG = 0,
    INFO = 1,
    WARN = 2,
    ERROR = 3,
    FATAL = 4
};

class ILogger {
public:
    virtual ~ILogger() = default;
    virtual void log(LogLevel level, const std::string& message, 
                    const std::map<std::string, std::string>& context = {}) = 0;
};

#define LOG_ERROR(logger, msg, ...) \
    (logger)->log(LogLevel::ERROR, msg, {__VA_ARGS__})
```

## Testing Strategy

### Testing Approach

The refactored codebase will support comprehensive testing through:

1. **Dependency Injection**: All dependencies injected through interfaces
2. **Mock Objects**: Test doubles for external dependencies
3. **Isolated Testing**: Each component testable in isolation
4. **Integration Testing**: End-to-end testing of component interactions

### Test Structure

#### Unit Testing Framework
- **Framework**: Google Test (gtest) with Google Mock (gmock)
- **Coverage Target**: >80% line coverage for all modules
- **Test Organization**: Mirror source directory structure in tests/

#### Mock Implementations
```cpp
class MockNetworkServer : public INetworkServer {
public:
    MOCK_METHOD(bool, start, (const ServerConfig& config), (override));
    MOCK_METHOD(void, stop, (), (override));
    MOCK_METHOD(void, broadcast_message, (const IMessage& message), (override));
    MOCK_METHOD(void, send_to_client, (ClientId id, const IMessage& message), (override));
};
```

#### Test Categories

**Unit Tests**: Test individual components in isolation
- Focus on single class/function behavior
- Use mocks for all dependencies
- Fast execution (<1ms per test)

**Integration Tests**: Test component interactions
- Test real implementations working together
- Minimal mocking of external systems
- Moderate execution time (<100ms per test)

**Property-Based Tests**: Test universal properties
- Generate random inputs to verify invariants
- Minimum 100 iterations per property
- Focus on correctness properties from requirements

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system—essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

Based on the prework analysis, the following properties have been identified and consolidated to eliminate redundancy:

### Property 1: File Size Modularization
*For any* source file in the codebase, if it exceeds 500 lines, then the refactoring system should split it into multiple modules where each resulting module is between 200-400 lines and maintains logical cohesion.
**Validates: Requirements 1.1, 1.2, 1.3, 1.4, 1.5, 1.6**

### Property 2: Single Responsibility Enforcement
*For any* module in the refactored codebase, the module should have exactly one reason to change and all its functions should contribute to that single responsibility.
**Validates: Requirements 2.1, 2.2, 2.3, 2.4, 2.5**

### Property 3: Dependency Inversion Compliance
*For any* module dependency in the refactored codebase, high-level modules should depend only on abstractions (interfaces) rather than concrete implementations, and circular dependencies should not exist.
**Validates: Requirements 3.1, 3.2, 3.3, 3.4, 3.5**

### Property 4: Function Quality Metrics
*For any* function in the refactored codebase, it should have ≤50 lines, cyclomatic complexity ≤10, nesting depth ≤3, and perform a single logical operation.
**Validates: Requirements 4.1, 4.2, 4.3, 4.4, 4.5**

### Property 5: Naming Convention Consistency
*For any* identifier in the refactored codebase, it should follow the established naming convention (snake_case for variables/functions, PascalCase for classes/types) and use descriptive, non-abbreviated names.
**Validates: Requirements 5.1, 5.2, 5.3, 5.4, 5.5**

### Property 6: Header Interface Purity
*For any* header file in the refactored codebase, it should contain only interface declarations, use forward declarations where possible, and organize includes by category (system, third-party, project).
**Validates: Requirements 6.1, 6.2, 6.3, 6.4, 6.5**

### Property 7: Architectural Organization
*For any* file placement in the refactored codebase, it should be in a directory that reflects its architectural layer, and dependencies should flow in one direction through the hierarchy.
**Validates: Requirements 7.1, 7.2, 7.3, 7.4, 7.5**

### Property 8: Testability Design
*For any* module in the refactored codebase, it should have dependencies that can be injected/mocked, interfaces designed for test doubles, and be capable of achieving >80% unit test coverage.
**Validates: Requirements 8.1, 8.2, 8.3, 8.4, 8.5**

### Property 9: Migration Safety Preservation
*For any* refactoring operation, all existing public interfaces should be preserved during transition, all function signatures and behavior should be maintained, and all existing tests should continue to pass.
**Validates: Requirements 9.1, 9.2, 9.3, 9.4, 9.5**

### Property 10: Architecture Compliance
*For any* module in the refactored codebase, its structure should match the documented architecture, follow established patterns, respect architectural boundaries, and maintain updated documentation.
**Validates: Requirements 10.1, 10.2, 10.3, 10.4, 10.5**

## Error Handling

### Error Categories

#### Refactoring Errors
- **AnalysisError**: Code analysis failures (parsing, complexity calculation)
- **TransformationError**: Code transformation failures (splitting, moving, renaming)
- **ValidationError**: Post-refactoring validation failures (compilation, test failures)

#### Migration Errors
- **InterfaceBreakageError**: Breaking changes to public interfaces
- **BehaviorChangeError**: Unintended behavior modifications
- **DependencyError**: Dependency resolution failures

### Error Handling Implementation

```cpp
enum class RefactoringErrorType {
    ANALYSIS_FAILED,
    TRANSFORMATION_FAILED,
    VALIDATION_FAILED,
    INTERFACE_BROKEN,
    BEHAVIOR_CHANGED,
    DEPENDENCY_UNRESOLVED
};

struct RefactoringError {
    RefactoringErrorType type;
    std::string message;
    std::string file_path;
    size_t line_number;
    std::vector<std::string> suggestions;
};

template<typename T>
using RefactoringResult = Result<T, RefactoringError>;
```

## Testing Strategy

### Dual Testing Approach

The refactored codebase will employ both unit testing and property-based testing as complementary approaches:

**Unit Tests**: Focus on specific examples, edge cases, and error conditions
- Test individual component behavior with known inputs/outputs
- Verify integration points between components
- Handle error conditions and boundary cases
- Fast execution (<1ms per test)

**Property-Based Tests**: Verify universal properties across all inputs
- Generate random inputs to test correctness properties
- Comprehensive input coverage through randomization
- Minimum 100 iterations per property test
- Focus on invariants and universal behaviors

### Property-Based Testing Configuration

**Framework**: We will use **Catch2** with **RapidCheck** for property-based testing in C++
- Catch2 provides the testing framework and assertions
- RapidCheck provides property-based testing capabilities
- Both are mature, well-maintained libraries for C++

**Test Configuration**:
- Minimum 100 iterations per property test
- Each property test references its design document property
- Tag format: **Feature: code-readability-refactor, Property {number}: {property_text}**

**Example Property Test Structure**:
```cpp
#include <catch2/catch_test_macros.hpp>
#include <rapidcheck.h>

TEST_CASE("Property 1: File Size Modularization") {
    // Feature: code-readability-refactor, Property 1: File size modularization
    rc::check("Files exceeding 500 lines are split appropriately", []() {
        auto large_file = *rc::gen::container<std::vector<std::string>>(
            rc::gen::inRange(501, 2000), rc::gen::arbitrary<std::string>());
        
        auto refactored_modules = refactoring_system.split_file(large_file);
        
        RC_ASSERT(refactored_modules.size() > 1);
        for (const auto& module : refactored_modules) {
            RC_ASSERT(module.line_count() >= 200);
            RC_ASSERT(module.line_count() <= 400);
            RC_ASSERT(module.has_logical_cohesion());
        }
    });
}
```

### Test Organization

```
tests/
├── unit/                           # Unit tests
│   ├── core/                      # Core component tests
│   ├── network/                   # Network layer tests
│   ├── config/                    # Configuration tests
│   └── utils/                     # Utility tests
├── integration/                   # Integration tests
│   ├── refactoring_pipeline/      # End-to-end refactoring tests
│   └── component_interaction/     # Component interaction tests
└── property/                      # Property-based tests
    ├── file_modularization/       # File splitting properties
    ├── dependency_management/     # Coupling and interface properties
    └── code_quality/              # Quality metric properties
```

### Coverage Requirements

- **Unit Test Coverage**: >80% line coverage for all refactored modules
- **Property Test Coverage**: All correctness properties must have corresponding property tests
- **Integration Test Coverage**: All major component interactions must be tested
- **Regression Test Coverage**: All existing functionality must be preserved