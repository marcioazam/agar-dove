cmake_minimum_required(VERSION 3.16)

# Test executable for protocol tests
add_executable(test_protocol
    test_protocol.cpp
)

# Test executable for math tests
add_executable(test_math
    test_math.cpp
)

# Test executable for main application tests
add_executable(test_main
    test_main.cpp
)

# Test executable for GameClient lifecycle tests
add_executable(test_game_client
    test_game_client.cpp
)

# Test executable for NetworkManager tests
add_executable(test_network
    test_network.cpp
    ../client/net.cpp
)

# Test executable for Network Validation Property tests
add_executable(test_network_validation_properties
    test_network_validation_properties.cpp
    ../client/net.cpp
)

# Test executable for Input Property tests
add_executable(test_input_properties
    test_input_properties.cpp
    ../client/input.cpp
)

# Test executable for Input Message Property tests
add_executable(test_input_message_properties
    test_input_message_properties.cpp
    ../client/input.cpp
)

# Test executable for Game State Property tests
add_executable(test_game_state_properties
    test_game_state_properties.cpp
    ../client/game-state.cpp
)

# Test executable for Interpolation Property tests
add_executable(test_interpolation_properties
    test_interpolation_properties.cpp
    ../client/game-state.cpp
)

# Test executable for Renderer tests
add_executable(test_renderer
    test_renderer.cpp
    ../client/render.cpp
)

# Test executable for Camera Property tests
add_executable(test_camera_properties
    test_camera_properties.cpp
    ../client/render.cpp
)

# Test executable for Circle Drawing Property tests
add_executable(test_circle_drawing_properties
    test_circle_drawing_properties.cpp
    ../client/render.cpp
)

# Test executable for Player Radius Property tests
add_executable(test_player_radius_properties
    test_player_radius_properties.cpp
    ../client/render.cpp
    ../client/game-state.cpp
)

# Test executable for Entity Culling Property tests
add_executable(test_entity_culling_properties
    test_entity_culling_properties.cpp
    ../client/render.cpp
    ../client/game-state.cpp
)

# Test executable for Integration tests
add_executable(test_integration_complete
    test_integration_complete.cpp
    ../client/net.cpp
    ../client/input.cpp
    ../client/game-state.cpp
    ../client/render.cpp
)

# Link with shared library
target_link_libraries(test_protocol PRIVATE agar-shared)
target_link_libraries(test_math PRIVATE agar-shared)
target_link_libraries(test_main PRIVATE agar-shared)
target_link_libraries(test_game_client PRIVATE agar-shared)
target_link_libraries(test_network PRIVATE agar-shared)
target_link_libraries(test_network_validation_properties PRIVATE agar-shared)
target_link_libraries(test_input_properties PRIVATE agar-shared)
target_link_libraries(test_input_message_properties PRIVATE agar-shared)
target_link_libraries(test_game_state_properties PRIVATE agar-shared)
target_link_libraries(test_interpolation_properties PRIVATE agar-shared)
target_link_libraries(test_renderer PRIVATE agar-shared)
target_link_libraries(test_camera_properties PRIVATE agar-shared)
target_link_libraries(test_circle_drawing_properties PRIVATE agar-shared)
target_link_libraries(test_player_radius_properties PRIVATE agar-shared)
target_link_libraries(test_entity_culling_properties PRIVATE agar-shared)
target_link_libraries(test_integration_complete PRIVATE agar-shared)

# Platform-specific libraries for network test
if(WIN32)
    target_link_libraries(test_network PRIVATE ws2_32 wsock32)
    target_link_libraries(test_network_validation_properties PRIVATE ws2_32 wsock32)
    target_link_libraries(test_integration_complete PRIVATE ws2_32 wsock32)
elseif(UNIX)
    target_link_libraries(test_network PRIVATE pthread)
    target_link_libraries(test_network_validation_properties PRIVATE pthread)
    target_link_libraries(test_integration_complete PRIVATE pthread)
endif()

# Set C++20 standard for tests
set_target_properties(test_protocol PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_math PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_main PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_game_client PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_network PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_network_validation_properties PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_input_properties PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_input_message_properties PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_game_state_properties PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_interpolation_properties PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_renderer PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_camera_properties PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_circle_drawing_properties PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_player_radius_properties PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_entity_culling_properties PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(test_integration_complete PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

# Add tests to CTest
add_test(NAME protocol_tests COMMAND test_protocol)
add_test(NAME math_tests COMMAND test_math)
add_test(NAME main_tests COMMAND test_main)
add_test(NAME game_client_tests COMMAND test_game_client)
add_test(NAME network_tests COMMAND test_network)
add_test(NAME network_validation_property_tests COMMAND test_network_validation_properties)
add_test(NAME input_property_tests COMMAND test_input_properties)
add_test(NAME input_message_property_tests COMMAND test_input_message_properties)
add_test(NAME game_state_property_tests COMMAND test_game_state_properties)
add_test(NAME interpolation_property_tests COMMAND test_interpolation_properties)
add_test(NAME renderer_tests COMMAND test_renderer)
add_test(NAME camera_property_tests COMMAND test_camera_properties)
add_test(NAME circle_drawing_property_tests COMMAND test_circle_drawing_properties)
add_test(NAME player_radius_property_tests COMMAND test_player_radius_properties)
add_test(NAME entity_culling_property_tests COMMAND test_entity_culling_properties)
add_test(NAME integration_tests COMMAND test_integration_complete)

# Set test properties
set_tests_properties(protocol_tests PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "All tests PASSED!"
)

set_tests_properties(math_tests PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "All tests PASSED!"
)

set_tests_properties(main_tests PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "All tests PASSED!"
)

set_tests_properties(game_client_tests PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "All tests PASSED!"
)

set_tests_properties(network_tests PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "All tests PASSED!"
)

set_tests_properties(network_validation_property_tests PROPERTIES
    TIMEOUT 60
    PASS_REGULAR_EXPRESSION "All property tests PASSED!"
)

set_tests_properties(input_property_tests PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "All tests PASSED!"
)

set_tests_properties(input_message_property_tests PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "All tests PASSED!"
)

set_tests_properties(game_state_property_tests PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "All tests PASSED!"
)

set_tests_properties(interpolation_property_tests PROPERTIES
    TIMEOUT 60
    PASS_REGULAR_EXPRESSION "All tests PASSED!"
)

set_tests_properties(renderer_tests PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "All tests passed"
)

set_tests_properties(camera_property_tests PROPERTIES
    TIMEOUT 60
    PASS_REGULAR_EXPRESSION "All property tests PASSED!"
)

set_tests_properties(circle_drawing_property_tests PROPERTIES
    TIMEOUT 60
    PASS_REGULAR_EXPRESSION "All property tests PASSED!"
)

set_tests_properties(player_radius_property_tests PROPERTIES
    TIMEOUT 60
    PASS_REGULAR_EXPRESSION "All property tests PASSED!"
)

set_tests_properties(entity_culling_property_tests PROPERTIES
    TIMEOUT 60
    PASS_REGULAR_EXPRESSION "All property tests PASSED!"
)

set_tests_properties(integration_tests PROPERTIES
    TIMEOUT 60
    PASS_REGULAR_EXPRESSION "All integration tests PASSED!"
)