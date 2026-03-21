cmake_minimum_required(VERSION 3.16)

# Main benchmarks executable
add_executable(benchmarks
    main_benchmarks.cpp
    latency_benchmarks.cpp
    throughput_benchmarks.cpp
    memory_benchmarks.cpp
)

# Link with shared library
target_link_libraries(benchmarks PRIVATE agar-shared)

# Set C++20 standard for benchmarks
set_target_properties(benchmarks PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

# Optimization flags for benchmarks
if(MSVC)
    target_compile_options(benchmarks PRIVATE /O2 /DNDEBUG)
else()
    target_compile_options(benchmarks PRIVATE -O3 -DNDEBUG -march=native)
endif()

# Platform-specific libraries
if(WIN32)
    target_link_libraries(benchmarks PRIVATE ws2_32 wsock32)
elseif(UNIX)
    target_link_libraries(benchmarks PRIVATE pthread)
endif()