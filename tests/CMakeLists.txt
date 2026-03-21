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

# Test executable for Arena Allocator Property tests
add_executable(property_test_arena_allocator_efficiency
    property_test_arena_allocator_efficiency.cpp
)

# Test executable for Modern C++20 Feature Compliance Property tests
add_executable(property_test_modern_cpp20_compliance
    property_test_modern_cpp20_compliance.cpp
)

# Test executable for Sub-Millisecond Latency Property tests
add_executable(property_test_sub_millisecond_latency
    property_test_sub_millisecond_latency.cpp
)

# Simple standalone latency test
add_executable(simple_latency_test
    simple_latency_test.cpp
)

# Test executable for Comprehensive Security Scanning Property tests
add_executable(property_test_comprehensive_security_scanning
    property_test_comprehensive_security_scanning.cpp
)

# Test executable for Performance Regression Detection Property tests
add_executable(property_test_performance_regression_detection
    property_test_performance_regression_detection.cpp
)

# Test executable for Multi-Platform Build Consistency Property tests
add_executable(property_test_multi_platform_build_consistency
    property_test_multi_platform_build_consistency.cpp
)

# Test executable for Automated Deployment Progression Property tests
add_executable(property_test_automated_deployment_progression
    property_test_automated_deployment_progression.cpp
)

# Test executable for Container Platform Scalability Property tests
add_executable(property_test_container_platform_scalability
    property_test_container_platform_scalability.cpp
)

# Test executable for Comprehensive Observability Collection Property tests
add_executable(property_test_comprehensive_observability_collection
    property_test_comprehensive_observability_collection.cpp
)

# Test executable for Automated Alerting and Escalation Property tests
add_executable(property_test_automated_alerting_escalation
    property_test_automated_alerting_escalation.cpp
)

# Test executable for Data Retention and Archival Property tests
add_executable(property_test_data_retention_archival
    property_test_data_retention_archival.cpp
)

# Test executable for Secrets Management Integration Property tests
add_executable(property_test_secrets_management_integration
    property_test_secrets_management_integration.cpp
)

# Test executable for Vulnerability Management Workflow Property tests
add_executable(property_test_vulnerability_management_workflow
    property_test_vulnerability_management_workflow.cpp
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
target_link_libraries(property_test_arena_allocator_efficiency PRIVATE agar-shared)

# Link Modern C++20 test with shared library only
target_link_libraries(property_test_modern_cpp20_compliance PRIVATE agar-shared)

# Link Sub-Millisecond Latency test with server library if available
if(TARGET agar-server-lib)
    target_link_libraries(property_test_sub_millisecond_latency PRIVATE agar-server-lib)
else()
    target_link_libraries(property_test_sub_millisecond_latency PRIVATE agar-shared)
endif()

# Simple latency test doesn't need any external dependencies
target_link_libraries(simple_latency_test PRIVATE)

# Security scanning test uses filesystem and doesn't need game libraries
target_link_libraries(property_test_comprehensive_security_scanning PRIVATE)

# Performance regression test uses filesystem and doesn't need game libraries
target_link_libraries(property_test_performance_regression_detection PRIVATE)

# Multi-platform build consistency test uses filesystem and doesn't need game libraries
target_link_libraries(property_test_multi_platform_build_consistency PRIVATE)

# Automated deployment progression test uses filesystem and doesn't need game libraries
target_link_libraries(property_test_automated_deployment_progression PRIVATE)

# Container platform scalability test uses filesystem and doesn't need game libraries
target_link_libraries(property_test_container_platform_scalability PRIVATE)

# Comprehensive observability collection test uses monitoring libraries
if(TARGET agar-server-lib)
    target_link_libraries(property_test_comprehensive_observability_collection PRIVATE agar-server-lib)
else()
    target_link_libraries(property_test_comprehensive_observability_collection PRIVATE agar-shared)
endif()

# Automated alerting escalation test uses filesystem and doesn't need game libraries
target_link_libraries(property_test_automated_alerting_escalation PRIVATE)

# Data retention archival test uses filesystem and doesn't need game libraries
target_link_libraries(property_test_data_retention_archival PRIVATE)

# Secrets management integration test uses filesystem and doesn't need game libraries
target_link_libraries(property_test_secrets_management_integration PRIVATE)

# Vulnerability management workflow test uses filesystem and doesn't need game libraries
target_link_libraries(property_test_vulnerability_management_workflow PRIVATE)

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

set_target_properties(property_test_arena_allocator_efficiency PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(property_test_modern_cpp20_compliance PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(property_test_sub_millisecond_latency PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(simple_latency_test PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(property_test_comprehensive_security_scanning PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(property_test_performance_regression_detection PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(property_test_multi_platform_build_consistency PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(property_test_automated_deployment_progression PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(property_test_container_platform_scalability PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(property_test_comprehensive_observability_collection PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(property_test_automated_alerting_escalation PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(property_test_data_retention_archival PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(property_test_secrets_management_integration PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

set_target_properties(property_test_vulnerability_management_workflow PROPERTIES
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
add_test(NAME arena_allocator_efficiency_tests COMMAND property_test_arena_allocator_efficiency)
add_test(NAME modern_cpp20_compliance_tests COMMAND property_test_modern_cpp20_compliance)
add_test(NAME sub_millisecond_latency_tests COMMAND property_test_sub_millisecond_latency)
add_test(NAME simple_latency_test COMMAND simple_latency_test)
add_test(NAME comprehensive_security_scanning_tests COMMAND property_test_comprehensive_security_scanning)
add_test(NAME performance_regression_detection_tests COMMAND property_test_performance_regression_detection)
add_test(NAME multi_platform_build_consistency_tests COMMAND property_test_multi_platform_build_consistency)
add_test(NAME automated_deployment_progression_tests COMMAND property_test_automated_deployment_progression)
add_test(NAME container_platform_scalability_tests COMMAND property_test_container_platform_scalability)
add_test(NAME comprehensive_observability_collection_tests COMMAND property_test_comprehensive_observability_collection)
add_test(NAME automated_alerting_escalation_tests COMMAND property_test_automated_alerting_escalation)
add_test(NAME data_retention_archival_tests COMMAND property_test_data_retention_archival)
add_test(NAME secrets_management_integration_tests COMMAND property_test_secrets_management_integration)
add_test(NAME vulnerability_management_workflow_tests COMMAND property_test_vulnerability_management_workflow)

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

set_tests_properties(arena_allocator_efficiency_tests PROPERTIES
    TIMEOUT 120
    PASS_REGULAR_EXPRESSION "All tests passed"
)

set_tests_properties(modern_cpp20_compliance_tests PROPERTIES
    TIMEOUT 120
    PASS_REGULAR_EXPRESSION "All tests PASSED!"
)

set_tests_properties(sub_millisecond_latency_tests PROPERTIES
    TIMEOUT 180
    PASS_REGULAR_EXPRESSION "Property 3 VERIFIED"
)

set_tests_properties(simple_latency_test PROPERTIES
    TIMEOUT 60
    PASS_REGULAR_EXPRESSION "All sub-millisecond latency property tests PASSED"
)

set_tests_properties(comprehensive_security_scanning_tests PROPERTIES
    TIMEOUT 120
    PASS_REGULAR_EXPRESSION "All tests passed"
)

set_tests_properties(performance_regression_detection_tests PROPERTIES
    TIMEOUT 120
    PASS_REGULAR_EXPRESSION "All tests passed"
)

set_tests_properties(multi_platform_build_consistency_tests PROPERTIES
    TIMEOUT 180
    PASS_REGULAR_EXPRESSION "All tests passed"
)

set_tests_properties(automated_deployment_progression_tests PROPERTIES
    TIMEOUT 120
    PASS_REGULAR_EXPRESSION "All tests passed"
)

set_tests_properties(container_platform_scalability_tests PROPERTIES
    TIMEOUT 60
    PASS_REGULAR_EXPRESSION "All tests passed"
)

set_tests_properties(comprehensive_observability_collection_tests PROPERTIES
    TIMEOUT 120
    PASS_REGULAR_EXPRESSION "All tests passed"
)

set_tests_properties(automated_alerting_escalation_tests PROPERTIES
    TIMEOUT 120
    PASS_REGULAR_EXPRESSION "All tests passed"
)

set_tests_properties(data_retention_archival_tests PROPERTIES
    TIMEOUT 120
    PASS_REGULAR_EXPRESSION "All tests passed"
)

set_tests_properties(secrets_management_integration_tests PROPERTIES
    TIMEOUT 120
    PASS_REGULAR_EXPRESSION "All tests passed"
)

set_tests_properties(vulnerability_management_workflow_tests PROPERTIES
    TIMEOUT 120
    PASS_REGULAR_EXPRESSION "All tests passed"
)