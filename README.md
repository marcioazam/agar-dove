# Agar-lite Multiplayer Client

A high-performance C++20 desktop client for the Agar-lite multiplayer game. This client connects to an authoritative game server to provide real-time multiplayer gameplay with smooth entity interpolation, optimized rendering, and comprehensive error handling.

## Features

- **Real-time Multiplayer**: Connect to game servers for live multiplayer gameplay
- **Smooth Interpolation**: Client-side entity interpolation for fluid movement
- **High Performance**: 60 FPS rendering with performance monitoring and optimization
- **Robust Networking**: Reliable TCP networking with comprehensive error handling
- **Cross-Platform**: Supports Windows and Linux (Ubuntu/Debian)
- **Modern C++**: Built with C++20 features and best practices

## System Requirements

### Minimum Requirements
- **OS**: Windows 10/11 or Ubuntu 18.04+ / Debian 10+
- **CPU**: Dual-core 2.0 GHz processor
- **Memory**: 512 MB RAM
- **Graphics**: DirectX 11 compatible or OpenGL 3.0 support
- **Network**: Broadband internet connection

### Recommended Requirements
- **OS**: Windows 11 or Ubuntu 22.04+ / Debian 12+
- **CPU**: Quad-core 3.0 GHz processor
- **Memory**: 2 GB RAM
- **Graphics**: Dedicated graphics card
- **Network**: Low-latency broadband connection

## Dependencies

### Required Dependencies
- **CMake** 3.16 or higher
- **C++20 compatible compiler**:
  - Windows: Visual Studio 2019 16.11+ or Visual Studio 2022
  - Linux: GCC 10+ or Clang 12+
- **SDL2** 2.0.12 or higher (for graphics and input)

### Optional Dependencies
- **Boost** 1.70+ (for enhanced networking, server development)
- **OpenSSL** 1.1.1+ (for TLS support in production)

## Build Instructions

### Ubuntu/Debian

#### 1. Install System Dependencies

```bash
# Update package list
sudo apt update

# Install build tools
sudo apt install build-essential cmake git

# Install SDL2 development libraries
sudo apt install libsdl2-dev libsdl2-2.0-0

# Optional: Install Boost for server development
sudo apt install libboost-all-dev

# Optional: Install OpenSSL for TLS support
sudo apt install libssl-dev
```

#### 2. Clone and Build

```bash
# Clone the repository
git clone <repository-url>
cd agar-lite-client

# Create build directory
mkdir build
cd build

# Configure with CMake
cmake .. -DCMAKE_BUILD_TYPE=Release

# Build the client
make -j$(nproc)

# Optional: Build tests
cmake .. -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON
make -j$(nproc)
```

#### 3. Run the Client

```bash
# Run from build directory
./bin/agar-client --host <server-ip> --port <server-port>

# Example
./bin/agar-client --host 127.0.0.1 --port 8080
```

### Windows

#### 1. Install Dependencies

**Option A: Using vcpkg (Recommended)**

```powershell
# Install vcpkg if not already installed
git clone https://github.com/Microsoft/vcpkg.git
cd vcpkg
.\bootstrap-vcpkg.bat

# Install SDL2
.\vcpkg install sdl2:x64-windows

# Optional: Install Boost
.\vcpkg install boost-asio:x64-windows boost-system:x64-windows boost-thread:x64-windows

# Optional: Install OpenSSL
.\vcpkg install openssl:x64-windows
```

**Option B: Manual Installation**

1. Download SDL2 development libraries from [libsdl.org](https://www.libsdl.org/download-2.0.php)
2. Extract to `C:\SDL2` or similar location
3. Set environment variable `SDL2_DIR` to the SDL2 installation path

#### 2. Build with Visual Studio

```powershell
# Clone the repository
git clone <repository-url>
cd agar-lite-client

# Create build directory
mkdir build
cd build

# Configure with CMake (using vcpkg)
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake -DCMAKE_BUILD_TYPE=Release

# Or configure without vcpkg (if SDL2_DIR is set)
cmake .. -DCMAKE_BUILD_TYPE=Release

# Build the project
cmake --build . --config Release

# Optional: Build tests
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON
cmake --build . --config Release
```

#### 3. Run the Client

```powershell
# Run from build directory
.\bin\Release\agar-client.exe --host <server-ip> --port <server-port>

# Example
.\bin\Release\agar-client.exe --host 127.0.0.1 --port 8080
```

## Usage

### Command Line Options

```bash
agar-client [OPTIONS]

Options:
  --host <hostname>     Server hostname or IP address (default: localhost)
  --port <port>         Server port number (default: 8080)
  --name <playername>   Player name (default: Player)
  --help               Show help message
  --version            Show version information
  --verbose            Enable verbose logging
```

### Examples

```bash
# Connect to local server
./agar-client --host localhost --port 8080

# Connect to remote server with custom name
./agar-client --host game.example.com --port 9090 --name "MyPlayer"

# Enable verbose logging for debugging
./agar-client --host 127.0.0.1 --port 8080 --verbose
```

### Controls

- **Mouse**: Move cursor to set movement direction
- **ESC**: Exit the game
- **Window Close**: Exit the game

## Configuration

The client automatically creates a log file (`agar-client.log`) in the current directory for debugging purposes. Performance statistics are logged periodically when verbose mode is enabled.

### Performance Tuning

The client automatically optimizes performance based on system capabilities:

- **Frame Rate**: Targets 60 FPS with automatic frame dropping under load
- **Memory Management**: Monitors memory usage with 512MB default limit
- **Entity Culling**: Dynamically adjusts rendering distance based on performance
- **Network Optimization**: Buffers and validates network messages

## Troubleshooting

### Common Issues

#### "SDL2 not found" Error
```bash
# Ubuntu/Debian
sudo apt install libsdl2-dev

# Or set SDL2_DIR environment variable to SDL2 installation path
export SDL2_DIR=/path/to/sdl2
```

#### Connection Failed
- Verify server is running and accessible
- Check firewall settings
- Ensure correct host and port parameters
- Try with `--verbose` flag for detailed error messages

#### Low Performance
- Close other applications to free memory
- Reduce screen resolution if possible
- Check system meets minimum requirements
- Monitor performance with `--verbose` flag

#### Build Errors on Windows
- Ensure Visual Studio 2019 16.11+ or Visual Studio 2022 is installed
- Use vcpkg for dependency management
- Set correct CMAKE_TOOLCHAIN_FILE path
- Check that all required dependencies are installed

### Debug Information

Enable verbose logging to get detailed information:

```bash
./agar-client --host <server> --port <port> --verbose
```

This will show:
- Network connection status
- Performance statistics
- Error messages with correlation IDs
- Memory usage information

### Log Files

The client creates several log files:
- `agar-client.log`: Main application log with structured error information
- Performance statistics are logged to console when verbose mode is enabled

## Development

### Building Tests

```bash
# Configure with tests enabled
cmake .. -DBUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Debug

# Build and run tests
make -j$(nproc)
ctest --verbose
```

### Code Structure

```text
shared/                        # Shared between client & server
├── types.hpp                  # CANONICAL: Vec2, EntityType, BoundingBox, ClientId
├── protocol.hpp               # Wire protocol structs + serialization
└── math.hpp                   # Client math (lerp, Camera, WorldTransform)

client/                        # SDL2 desktop client
├── main.cpp                   # Thin launcher: arg parsing, version, run
├── game_client.hpp/cpp        # GameClient class: init, game loop, shutdown
├── render.hpp/cpp             # SDL2 renderer + camera system
├── net.hpp/cpp                # ASIO networking + protocol deserialization
├── input.hpp/cpp              # SDL input processing
├── game-state.hpp/cpp         # Entity cache + interpolation
├── performance.hpp/cpp        # FPS monitoring, frame limiter, memory tracker
└── error-handling.hpp/cpp     # Structured error handling with correlation IDs

server/                        # Server executable
└── main.cpp                   # Entry point, game loop, signal handling

src/                           # Server library (modular components)
├── core/entities/             # Entity, Player, Pellet classes
├── core/world/                # WorldManager, WorldState, WorldComponentFactory
├── core/game_tick/            # TickScheduler, EventProcessor, GameStateUpdater
├── network/server/            # NetworkServer (Boost.Asio TCP)
├── network/connection/        # ConnectionManager
├── network/protocol/          # Protocol handler + validation
├── network/tls/               # TLS config + context manager
├── spatial/                   # Uniform grid + quadtree + AOI
└── config/                    # ServerConfig parsing + validation

include/agar_server/           # Server public headers / interfaces
├── interfaces.hpp             # IWorldManager, INetworkServer, IEntity, IMessage
├── result.hpp                 # Result<T,E> error handling pattern
├── di_container.hpp           # Dependency injection container
└── ...                        # Auth, health check, TLS, request validation

tests/                         # ~100 test files
├── test_*.cpp                 # Unit tests
├── property_test_*.cpp        # Property-based tests (100+ iterations)
└── validate_*.py              # Architectural compliance scripts
```

### Documentation

- [Architecture Overview](docs/ARCHITECTURE.md) — system design, data flow, known limitations
- [Wire Protocol](docs/PROTOCOL.md) — binary message format, byte layouts, flow diagrams
- [Coding Style](docs/CODING_STYLE.md) — naming conventions, file organization, error handling
- [Deployment Guide](docs/DEPLOYMENT_GUIDE.md) — Docker, Kubernetes, Terraform
- [ADRs](docs/adr/) — Architecture Decision Records

### Contributing

1. Follow C++20 best practices and the [Coding Style Guide](docs/CODING_STYLE.md)
2. Maintain 60 FPS client performance target
3. Use `Result<T,E>` for error handling (no exceptions for expected errors)
4. Include unit and property-based tests for new features
5. Update documentation for API changes
6. All shared types must be defined in `shared/types.hpp` (single source of truth)

## License

[License information to be added]

## Support

For issues and support:
1. Check the troubleshooting section above
2. Enable verbose logging for detailed error information
3. Check log files for correlation IDs and error details
4. [Add support contact information]