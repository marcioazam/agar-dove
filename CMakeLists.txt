cmake_minimum_required(VERSION 3.20)
project(agar-lite-server VERSION 1.0.0 LANGUAGES CXX)

# Set C++20 standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Set default build type to Release if not specified
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Compiler-specific flags
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    # Common flags for GCC and Clang
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-unused-parameter")
    
    # Debug flags
    set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -DDEBUG")
    
    # Release flags with optimization
    set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG -march=native")
    
    # RelWithDebInfo flags
    set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "-O2 -g -DNDEBUG")
    
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    # MSVC flags
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W4")
    set(CMAKE_CXX_FLAGS_DEBUG "/Od /Zi /DDEBUG")
    set(CMAKE_CXX_FLAGS_RELEASE "/O2 /DNDEBUG")
    set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "/O2 /Zi /DNDEBUG")
endif()

# Find required packages
find_package(Boost REQUIRED COMPONENTS system)
find_package(Threads REQUIRED)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/shared)
include_directories(${CMAKE_SOURCE_DIR}/server)
include_directories(${CMAKE_SOURCE_DIR}/include)
include_directories(${CMAKE_SOURCE_DIR}/src)

# Shared library for common utilities
file(GLOB_RECURSE SHARED_SOURCES "shared/*.cpp" "shared/*.hpp")
file(GLOB_RECURSE INFRASTRUCTURE_SOURCES "src/utils/*.cpp" "src/utils/*.hpp")
set(ALL_SHARED_SOURCES ${SHARED_SOURCES} ${INFRASTRUCTURE_SOURCES})

if(ALL_SHARED_SOURCES)
    add_library(agar-shared STATIC ${ALL_SHARED_SOURCES})
    target_link_libraries(agar-shared PUBLIC Boost::system Threads::Threads)
    target_include_directories(agar-shared PUBLIC 
        ${CMAKE_SOURCE_DIR}/shared
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/src
        ${Boost_INCLUDE_DIRS}
    )
endif()

# Server executable
file(GLOB_RECURSE SERVER_SOURCES "server/*.cpp" "server/*.hpp")
if(SERVER_SOURCES)
    add_executable(agar-lite-server ${SERVER_SOURCES})
    
    # Link libraries
    target_link_libraries(agar-lite-server PRIVATE 
        Boost::system 
        Threads::Threads
    )
    
    # Link shared library if it exists
    if(TARGET agar-shared)
        target_link_libraries(agar-lite-server PRIVATE agar-shared)
    endif()
    
    target_include_directories(agar-lite-server PRIVATE 
        ${CMAKE_SOURCE_DIR}/server
        ${CMAKE_SOURCE_DIR}/shared
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/src
        ${Boost_INCLUDE_DIRS}
    )
endif()

# Testing configuration
option(BUILD_TESTS "Build tests" ON)

if(BUILD_TESTS)
    # Find testing frameworks
    find_package(Catch2 QUIET)
    
    if(NOT Catch2_FOUND)
        # Download and build Catch2 if not found
        include(FetchContent)
        FetchContent_Declare(
            Catch2
            GIT_REPOSITORY https://github.com/catchorg/Catch2.git
            GIT_TAG v3.4.0
        )
        FetchContent_MakeAvailable(Catch2)
    endif()
    
    # Try to find RapidCheck for property-based testing
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(RAPIDCHECK QUIET rapidcheck)
    endif()
    
    if(NOT RAPIDCHECK_FOUND)
        # Download and build RapidCheck if not found
        include(FetchContent)
        FetchContent_Declare(
            rapidcheck
            GIT_REPOSITORY https://github.com/emil-e/rapidcheck.git
            GIT_TAG master
        )
        FetchContent_MakeAvailable(rapidcheck)
    endif()
    
    # Test executable
    file(GLOB_RECURSE TEST_SOURCES "tests/*.cpp" "tests/*.hpp")
    if(TEST_SOURCES)
        add_executable(agar-tests ${TEST_SOURCES})
        
        target_link_libraries(agar-tests PRIVATE 
            Catch2::Catch2WithMain
            rapidcheck
            Boost::system 
            Threads::Threads
        )
        
        # Link shared library if it exists
        if(TARGET agar-shared)
            target_link_libraries(agar-tests PRIVATE agar-shared)
        endif()
        
        target_include_directories(agar-tests PRIVATE 
            ${CMAKE_SOURCE_DIR}/tests
            ${CMAKE_SOURCE_DIR}/server
            ${CMAKE_SOURCE_DIR}/shared
            ${CMAKE_SOURCE_DIR}/include
            ${CMAKE_SOURCE_DIR}/src
            ${Boost_INCLUDE_DIRS}
        )
        
        # Enable testing
        enable_testing()
        add_test(NAME agar-unit-tests COMMAND agar-tests)
        
        # Add property-based test configuration
        add_test(NAME agar-property-tests COMMAND agar-tests "[property]")
    endif()
endif()

# Installation configuration
install(TARGETS agar-lite-server
    RUNTIME DESTINATION bin
)

# CPack configuration for packaging
set(CPACK_PACKAGE_NAME "agar-lite-server")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "High-performance multiplayer real-time game server")
set(CPACK_PACKAGE_VENDOR "Agar-lite Team")
include(CPack)

# Print configuration summary
message(STATUS "")
message(STATUS "Agar-lite Server Configuration Summary:")
message(STATUS "  Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "  Compiler: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "  Boost version: ${Boost_VERSION}")
message(STATUS "  Build tests: ${BUILD_TESTS}")
message(STATUS "")