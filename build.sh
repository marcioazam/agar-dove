#!/bin/bash

# Build script for agar-lite-server
# Usage: ./build.sh [clean|test|release]

set -e  # Exit on any error

BUILD_DIR="build"
BUILD_TYPE="Debug"
RUN_TESTS=false
CLEAN_BUILD=false

# Parse command line arguments
while [[ $# -gt 0 ]]; do
    case $1 in
        clean)
            CLEAN_BUILD=true
            shift
            ;;
        test)
            RUN_TESTS=true
            shift
            ;;
        release)
            BUILD_TYPE="Release"
            shift
            ;;
        *)
            echo "Usage: $0 [clean|test|release]"
            echo "  clean   - Clean build directory before building"
            echo "  test    - Run tests after building"
            echo "  release - Build in release mode (default: debug)"
            exit 1
            ;;
    esac
done

echo "=== Agar-lite Server Build Script ==="
echo "Build type: $BUILD_TYPE"
echo "Clean build: $CLEAN_BUILD"
echo "Run tests: $RUN_TESTS"
echo

# Clean build directory if requested
if [ "$CLEAN_BUILD" = true ]; then
    echo "Cleaning build directory..."
    rm -rf "$BUILD_DIR"
fi

# Create build directory
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

# Configure with CMake
echo "Configuring with CMake..."
cmake -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
      -DBUILD_TESTS=ON \
      ..

# Build
echo "Building..."
make -j$(nproc 2>/dev/null || echo 4)

echo "Build completed successfully!"

# Run tests if requested
if [ "$RUN_TESTS" = true ]; then
    echo
    echo "Running tests..."
    if [ -f "agar-tests" ]; then
        ./agar-tests
    else
        echo "Warning: Test executable not found. Tests may not be built yet."
    fi
fi

echo
echo "Build artifacts:"
ls -la agar-* 2>/dev/null || echo "No executables found yet (normal for initial setup)"