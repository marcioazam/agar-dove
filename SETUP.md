# Development Setup Guide

This guide helps you set up the development environment for the agar-lite-server project.

## Prerequisites

### Required Tools

1. **C++20 Compatible Compiler**
   - **Windows**: Visual Studio 2019+ or Visual Studio Build Tools
   - **Linux**: GCC 10+ or Clang 12+
   - **macOS**: Xcode 12+ or Clang 12+

2. **CMake 3.20+**
   - **Windows**: Download from https://cmake.org/download/
   - **Linux**: `sudo apt install cmake` (Ubuntu/Debian) or `sudo yum install cmake` (RHEL/CentOS)
   - **macOS**: `brew install cmake`

3. **Boost Libraries**
   - **Windows**: 
     - Download from https://www.boost.org/users/download/
     - Or use vcpkg: `vcpkg install boost-system boost-asio`
   - **Linux**: `sudo apt install libboost-system-dev` (Ubuntu/Debian)
   - **macOS**: `brew install boost`

### Optional Tools

- **Git** for version control
- **Visual Studio Code** with C++ extensions
- **CLion** or other C++ IDE

## Quick Setup

### Windows (Visual Studio)

1. Install Visual Studio 2019+ with C++ development tools
2. Install CMake from https://cmake.org/download/
3. Install Boost:
   ```cmd
   # Using vcpkg (recommended)
   git clone https://github.com/Microsoft/vcpkg.git
   cd vcpkg
   .\bootstrap-vcpkg.bat
   .\vcpkg integrate install
   .\vcpkg install boost-system:x64-windows
   ```

4. Build the project:
   ```cmd
   mkdir build
   cd build
   cmake .. -DCMAKE_TOOLCHAIN_FILE=[vcpkg root]/scripts/buildsystems/vcpkg.cmake
   cmake --build . --config Release
   ```

### Linux (Ubuntu/Debian)

```bash
# Install dependencies
sudo apt update
sudo apt install build-essential cmake libboost-system-dev git

# Build the project
mkdir build && cd build
cmake ..
make -j$(nproc)
```

### macOS

```bash
# Install dependencies
brew install cmake boost

# Build the project
mkdir build && cd build
cmake ..
make -j$(sysctl -n hw.ncpu)
```

## Build Configuration

### Build Types

- **Debug** (default): Includes debug symbols, no optimization
- **Release**: Optimized for performance, no debug symbols
- **RelWithDebInfo**: Optimized with debug symbols

```bash
# Debug build
cmake -DCMAKE_BUILD_TYPE=Debug ..

# Release build
cmake -DCMAKE_BUILD_TYPE=Release ..
```

### Build Options

- `BUILD_TESTS=ON/OFF`: Enable/disable test building (default: ON)
- `CMAKE_INSTALL_PREFIX`: Installation directory

```bash
cmake -DBUILD_TESTS=OFF -DCMAKE_INSTALL_PREFIX=/usr/local ..
```

## IDE Setup

### Visual Studio Code

1. Install the C/C++ extension
2. Install the CMake Tools extension
3. Open the project folder
4. Configure CMake kit (compiler)
5. Build using Ctrl+Shift+P → "CMake: Build"

### CLion

1. Open the project folder
2. CLion will automatically detect CMakeLists.txt
3. Configure toolchain in Settings → Build → Toolchains
4. Build using Ctrl+F9

## Troubleshooting

### Common Issues

**CMake not found**
- Ensure CMake is installed and in your PATH
- On Windows, restart your terminal after installation

**Boost not found**
- Install Boost development packages
- Set BOOST_ROOT environment variable if needed
- Use vcpkg on Windows for easier management

**Compiler errors**
- Ensure you have a C++20 compatible compiler
- Check compiler version: `gcc --version` or `clang --version`

**Build fails on Windows**
- Use Visual Studio Developer Command Prompt
- Or use CMake with Visual Studio generator: `cmake .. -G "Visual Studio 16 2019"`

### Getting Help

1. Check the build output for specific error messages
2. Verify all prerequisites are installed
3. Try a clean build: delete the `build/` directory and rebuild
4. Check the project's issue tracker for known problems

## Next Steps

After successful setup:

1. Run the tests: `./agar-tests` (Linux/macOS) or `agar-tests.exe` (Windows)
2. Read the main README.md for project overview
3. Check the design document in `.kiro/specs/agar-lite-server/design.md`
4. Start with task 2 in the implementation plan