cmake_minimum_required(VERSION 3.16)
project(agar-lite VERSION 1.0.0 LANGUAGES CXX)

# Set C++20 standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Set build type if not specified
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Compiler flags
if(MSVC)
    set(CMAKE_CXX_FLAGS_DEBUG "/Od /Zi /W4")
    set(CMAKE_CXX_FLAGS_RELEASE "/O2 /DNDEBUG")
else()
    set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -Wall -Wextra -Wpedantic")
    set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")
endif()

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# ==============================================================================
# Find Required Packages
# ==============================================================================

# SDL2 for client
find_package(SDL2 CONFIG COMPONENTS SDL2)
find_package(SDL2 CONFIG COMPONENTS SDL2main)

# Boost for server (required)
find_package(Boost 1.70 COMPONENTS system thread QUIET)

# OpenSSL for TLS (required for production)
find_package(OpenSSL QUIET)

# Find ASIO (header-only library) - fallback if Boost.Asio not available
find_path(ASIO_INCLUDE_DIR
    NAMES asio.hpp
    PATHS
        /usr/include
        /usr/local/include
        ${CMAKE_SOURCE_DIR}/third_party/asio/include
    DOC "ASIO standalone include directory"
)

if(NOT ASIO_INCLUDE_DIR AND NOT Boost_FOUND)
    message(WARNING "Neither Boost.Asio nor standalone ASIO found.")
    add_library(asio INTERFACE)
else()
    add_library(asio INTERFACE)
    if(ASIO_INCLUDE_DIR)
        target_include_directories(asio INTERFACE ${ASIO_INCLUDE_DIR})
        target_compile_definitions(asio INTERFACE ASIO_STANDALONE)
    endif()
endif()

# ==============================================================================
# Include Directories
# ==============================================================================

include_directories(${CMAKE_SOURCE_DIR})
include_directories(${CMAKE_SOURCE_DIR}/include)
include_directories(${CMAKE_SOURCE_DIR}/shared)
include_directories(${CMAKE_SOURCE_DIR}/client)
include_directories(${CMAKE_SOURCE_DIR}/src)

# ==============================================================================
# Shared Library (header-only protocol and math utilities)
# ==============================================================================

add_library(agar-shared INTERFACE)
target_include_directories(agar-shared INTERFACE
    ${CMAKE_SOURCE_DIR}/shared
    ${CMAKE_SOURCE_DIR}/include
)

# Main client executable
add_executable(agar-client
    client/main.cpp
    client/render.cpp
    client/net.cpp
    client/input.cpp
    client/game-state.cpp
    client/performance.cpp
    client/error-handling.cpp
)

# Link libraries to client
target_link_libraries(agar-client PRIVATE agar-shared)
target_link_libraries(agar-client PRIVATE asio)

# SDL2 linking
if(TARGET SDL2::SDL2main)
    target_link_libraries(agar-client PRIVATE SDL2::SDL2main)
endif()
if(TARGET SDL2::SDL2)
    target_link_libraries(agar-client PRIVATE SDL2::SDL2)
else()
    message(WARNING "SDL2 not found. Please install SDL2 development libraries.")
endif()

# Platform-specific libraries
if(WIN32)
    target_link_libraries(agar-client PRIVATE ws2_32 wsock32)
elseif(UNIX)
    target_link_libraries(agar-client PRIVATE pthread)
endif()

# ==============================================================================
# Server Library and Executable
# ==============================================================================

option(BUILD_SERVER "Build server executable" ON)

if(BUILD_SERVER AND Boost_FOUND)
    message(STATUS "Building server with Boost ${Boost_VERSION}")

    # Server core library
    add_library(agar-server-lib STATIC
        # Configuration
        src/config/server_config.cpp

        # Network server
        src/network/server/network_server.cpp
        src/network/connection/connection_manager.cpp
        src/network/protocol/protocol_handler.cpp
        src/network/health_check_server.cpp

        # TLS support
        src/network/tls/tls_config.cpp
        src/network/tls/tls_context_manager.cpp

        # Core components
        src/core/game_tick/game_tick.cpp
        src/core/game_tick/input_processor.cpp
        src/core/game_tick/tick_scheduler.cpp
        src/core/game_tick/game_state_updater.cpp
        src/core/game_tick/event_processor.cpp
        src/core/game_tick/game_tick_factory.cpp
        src/core/world/world.cpp
        src/core/world/world_state.cpp
        src/core/world/world_manager.cpp
        src/core/world/world_component_factory.cpp
        src/core/entities/entity_manager.cpp

        # Spatial systems
        src/spatial/spatial_manager.cpp
        src/spatial/aoi/aoi_manager.cpp
    )

    target_include_directories(agar-server-lib PUBLIC
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/shared
        ${Boost_INCLUDE_DIRS}
    )

    target_link_libraries(agar-server-lib PUBLIC
        agar-shared
        Boost::system
        Boost::thread
    )

    # Link OpenSSL if available
    if(OpenSSL_FOUND)
        target_link_libraries(agar-server-lib PUBLIC
            OpenSSL::SSL
            OpenSSL::Crypto
        )
        target_compile_definitions(agar-server-lib PUBLIC AGAR_TLS_ENABLED)
        message(STATUS "TLS support enabled with OpenSSL ${OPENSSL_VERSION}")
    else()
        message(WARNING "OpenSSL not found - TLS support disabled")
    endif()

    # Platform-specific libraries for server
    if(WIN32)
        target_link_libraries(agar-server-lib PUBLIC ws2_32 wsock32)
    elseif(UNIX)
        target_link_libraries(agar-server-lib PUBLIC pthread)
    endif()

    # Server executable
    add_executable(agar-server
        server/main.cpp
    )

    target_link_libraries(agar-server PRIVATE agar-server-lib)

    # Install server
    install(TARGETS agar-server
        RUNTIME DESTINATION bin
    )

else()
    if(NOT Boost_FOUND)
        message(WARNING "Boost not found - server will not be built")
        message(STATUS "Install Boost: vcpkg install boost-asio boost-system boost-thread")
    endif()
endif()

# ==============================================================================
# Testing (optional)
# ==============================================================================

option(BUILD_TESTS "Build test suite" OFF)
if(BUILD_TESTS)
    enable_testing()
    if(EXISTS ${CMAKE_SOURCE_DIR}/tests/CMakeLists.txt)
        add_subdirectory(tests)
    else()
        message(WARNING "Tests directory exists but no CMakeLists.txt found")
    endif()
endif()

# Installation
install(TARGETS agar-client
    RUNTIME DESTINATION bin
)

# ==============================================================================
# Configuration Summary
# ==============================================================================

message(STATUS "")
message(STATUS "╔══════════════════════════════════════════════════════════════╗")
message(STATUS "║              Agar-lite Build Configuration                   ║")
message(STATUS "╠══════════════════════════════════════════════════════════════╣")
message(STATUS "║  Build type:      ${CMAKE_BUILD_TYPE}")
message(STATUS "║  C++ standard:    ${CMAKE_CXX_STANDARD}")
message(STATUS "╠══════════════════════════════════════════════════════════════╣")
message(STATUS "║  Client:")
message(STATUS "║    SDL2:          ${SDL2_FOUND}")
message(STATUS "║    ASIO:          ${ASIO_INCLUDE_DIR}")
message(STATUS "╠══════════════════════════════════════════════════════════════╣")
message(STATUS "║  Server:")
message(STATUS "║    Boost:         ${Boost_FOUND}")
if(Boost_FOUND)
message(STATUS "║    Boost version: ${Boost_VERSION}")
endif()
message(STATUS "║    OpenSSL:       ${OPENSSL_FOUND}")
if(OPENSSL_FOUND)
message(STATUS "║    OpenSSL ver:   ${OPENSSL_VERSION}")
message(STATUS "║    TLS support:   ENABLED")
else()
message(STATUS "║    TLS support:   DISABLED")
endif()
message(STATUS "╠══════════════════════════════════════════════════════════════╣")
message(STATUS "║  Tests:           ${BUILD_TESTS}")
message(STATUS "╚══════════════════════════════════════════════════════════════╝")
message(STATUS "")