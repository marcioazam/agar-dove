# Agar-lite Server

A high-performance multiplayer real-time game server built with C++20 that manages a 2D world where players control circular entities that consume pellets to grow.

## Features

- **High Performance**: Server-authoritative architecture with 20 Hz tick rate
- **Spatial Optimization**: Uniform grid-based spatial partitioning for efficient collision detection
- **Network Optimization**: Area of Interest (AOI) system with delta updates
- **Scalable**: Handles thousands of entities and multiple concurrent players
- **Robust**: Comprehensive input validation and error handling
- **Testable**: Dual testing approach with unit tests and property-based tests

## Requirements

- **C++20** compatible compiler (GCC 10+, Clang 12+, MSVC 2019+)
- **CMake 3.20** or higher
- **Boost.Asio** (system component)
- **Catch2** (for testing, automatically downloaded if not found)
- **RapidCheck** (for property-based testing, automatically downloaded if not found)

## Building

### Quick Start

```bash
# Clone and build
mkdir build && cd build
cmake ..
make -j$(nproc)

# Run tests
make test
# or directly:
./agar-tests

# Run server
./agar-lite-server --port 7777
```

### Build Types

```bash
# Debug build (default for development)
cmake -DCMAKE_BUILD_TYPE=Debug ..

# Release build (optimized for production)
cmake -DCMAKE_BUILD_TYPE=Release ..

# Release with debug info
cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo ..
```

### Build Options

```bash
# Disable tests
cmake -DBUILD_TESTS=OFF ..

# Specify Boost location (if not in standard paths)
cmake -DBOOST_ROOT=/path/to/boost ..
```

## Project Structure

```
agar-lite-server/
├── server/          # Server application source code
├── shared/          # Shared utilities and data structures
├── tests/           # Unit tests and property-based tests
├── CMakeLists.txt   # Build configuration
└── README.md        # This file
```

## Architecture

The server employs a modular architecture with the following key components:

- **Network Layer**: TCP server using Boost.Asio for client connections
- **Game Logic Layer**: World management, collision detection, and game rules
- **Spatial Optimization**: Uniform grid for efficient entity queries
- **Protocol Layer**: Binary message serialization with endianness safety
- **AOI System**: Area of Interest calculations for network optimization

## Configuration

The server supports configuration through command-line arguments and configuration files:

```bash
# Command line options
./agar-lite-server --port 7777 --config server.json

# Configuration file (JSON format)
{
    "port": 7777,
    "maxConnections": 100,
    "worldWidth": 3000,
    "worldHeight": 3000,
    "pelletCount": 5000,
    "aoiRadius": 600
}
```

## Testing

The project uses a dual testing approach:

### Unit Tests
Test specific examples, edge cases, and error conditions:
```bash
./agar-tests "[unit]"
```

### Property-Based Tests
Test universal properties across randomized inputs:
```bash
./agar-tests "[property]"
```

### All Tests
```bash
./agar-tests
```

## Performance

The server is designed for high performance:

- **Tick Rate**: Consistent 20 Hz (50ms) update cycle
- **Spatial Partitioning**: O(1) entity insertion/removal, efficient area queries
- **Memory Efficiency**: Minimal runtime allocations, object pooling
- **Network Optimization**: Delta updates, AOI filtering, rate limiting

## Protocol

The server uses a binary TCP protocol with the following message types:

- **JoinRequest**: Client requests to join the game
- **JoinAccept**: Server accepts client and provides game info
- **Input**: Client movement input with sequence numbers
- **SnapshotDelta**: Server game state updates with entity changes

## Development

### Adding New Features

1. Update requirements and design documents in `.kiro/specs/agar-lite-server/`
2. Add corresponding tasks to the implementation plan
3. Implement with both unit tests and property-based tests
4. Update documentation

### Code Style

- C++20 features encouraged
- RAII and smart pointers preferred
- Const-correctness enforced
- Clear naming conventions (camelCase for variables, PascalCase for types)

## License

[License information to be added]

## Contributing

[Contributing guidelines to be added]