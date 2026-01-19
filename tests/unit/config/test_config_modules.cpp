/**
 * @file test_config_modules.cpp
 * @brief Unit tests for configuration modules
 */

#include <catch2/catch_test_macros.hpp>
#include "src/config/config_parser.hpp"
#include "src/config/config_validator.hpp"
#include "src/config/config_storage.hpp"
#include <memory>

using namespace agar;

// ConfigParser Tests

TEST_F(ConfigModulesTest, ParseEmptyArgs) {
    int argc = 1;
    char* argv[] = {"test_program"};
    
    auto result = parser_->parse_args(argc, argv);
    
    ASSERT_TRUE(result.is_ok());
    EXPECT_TRUE(result.value().is_empty());
}

TEST_F(ConfigModulesTest, ParseBasicArgs) {
    int argc = 5;
    char* argv[] = {"test_program", "--port", "9090", "--bind", "127.0.0.1"};
    
    auto result = parser_->parse_args(argc, argv);
    
    ASSERT_TRUE(result.is_ok());
    
    const auto& data = result.value();
    auto port = data.get_value("network", "port");
    auto bind_addr = data.get_value("network", "bind_address");
    
    ASSERT_TRUE(port.has_value());
    ASSERT_TRUE(bind_addr.has_value());
    EXPECT_EQ(*port, "9090");
    EXPECT_EQ(*bind_addr, "127.0.0.1");
}

TEST_F(ConfigModulesTest, ParseInvalidArgs) {
    int argc = 2;
    char* argv[] = {"test_program", "--invalid-option"};
    
    auto result = parser_->parse_args(argc, argv);
    
    EXPECT_TRUE(result.is_error());
    EXPECT_EQ(result.error(), ConfigParseError::INVALID_ARGUMENT);
}

TEST_F(ConfigModulesTest, ParseEnvironmentVariables) {
    // Set environment variable for testing
    setenv("AGAR_PORT", "8888", 1);
    setenv("AGAR_BIND_ADDRESS", "0.0.0.0", 1);
    
    auto result = parser_->parse_environment();
    
    ASSERT_TRUE(result.is_ok());
    
    const auto& data = result.value();
    auto port = data.get_value("network", "port");
    auto bind_addr = data.get_value("network", "bind_address");
    
    ASSERT_TRUE(port.has_value());
    ASSERT_TRUE(bind_addr.has_value());
    EXPECT_EQ(*port, "8888");
    EXPECT_EQ(*bind_addr, "0.0.0.0");
    
    // Clean up
    unsetenv("AGAR_PORT");
    unsetenv("AGAR_BIND_ADDRESS");
}

TEST_F(ConfigModulesTest, ParseSimpleJSON) {
    std::string json = R"({
        "network": {
            "port": 8080,
            "bind_address": "localhost"
        },
        "world": {
            "width": 1000.0,
            "height": 1000.0
        }
    })";
    
    auto result = parser_->parse_json_string(json);
    
    ASSERT_TRUE(result.is_ok());
    
    const auto& data = result.value();
    auto port = data.get_value("network", "port");
    auto bind_addr = data.get_value("network", "bind_address");
    auto width = data.get_value("world", "width");
    
    ASSERT_TRUE(port.has_value());
    ASSERT_TRUE(bind_addr.has_value());
    ASSERT_TRUE(width.has_value());
    EXPECT_EQ(*port, "8080");
    EXPECT_EQ(*bind_addr, "localhost");
    EXPECT_EQ(*width, "1000.0");
}

// ConfigValidator Tests

TEST_F(ConfigModulesTest, ValidateEmptyConfig) {
    RawConfigData empty_data;
    
    auto result = validator_->validate_and_convert(empty_data);
    
    ASSERT_TRUE(result.is_ok());
    
    // Should get default values
    const auto& config = result.value();
    EXPECT_EQ(config.network.port, 8080);
    EXPECT_EQ(config.network.bind_address, "0.0.0.0");
    EXPECT_EQ(config.world.width, 2000.0f);
}

TEST_F(ConfigModulesTest, ValidateValidNetworkConfig) {
    RawConfigData data;
    data.set_value("network", "port", "9090");
    data.set_value("network", "bind_address", "127.0.0.1");
    data.set_value("network", "max_connections", "500");
    
    auto result = validator_->validate_and_convert(data);
    
    ASSERT_TRUE(result.is_ok());
    
    const auto& config = result.value();
    EXPECT_EQ(config.network.port, 9090);
    EXPECT_EQ(config.network.bind_address, "127.0.0.1");
    EXPECT_EQ(config.network.max_connections, 500u);
}

TEST_F(ConfigModulesTest, ValidateInvalidPort) {
    RawConfigData data;
    data.set_value("network", "port", "99999"); // Invalid port
    
    auto result = validator_->validate_and_convert(data);
    
    ASSERT_TRUE(result.is_error());
    
    const auto& errors = result.error();
    ASSERT_FALSE(errors.empty());
    EXPECT_EQ(errors[0].section, "network");
    EXPECT_EQ(errors[0].key, "port");
    EXPECT_EQ(errors[0].type, ConfigValidationError::OUT_OF_RANGE);
}

TEST_F(ConfigModulesTest, ValidateInvalidIPAddress) {
    RawConfigData data;
    data.set_value("network", "bind_address", "invalid.ip.address");
    
    auto result = validator_->validate_and_convert(data);
    
    ASSERT_TRUE(result.is_error());
    
    const auto& errors = result.error();
    ASSERT_FALSE(errors.empty());
    EXPECT_EQ(errors[0].section, "network");
    EXPECT_EQ(errors[0].key, "bind_address");
    EXPECT_EQ(errors[0].type, ConfigValidationError::INVALID_FORMAT);
}

// ConfigStorage Tests

TEST_F(ConfigModulesTest, StorageInitiallyEmpty) {
    EXPECT_FALSE(storage_->is_loaded());
    
    auto result = storage_->get_config();
    EXPECT_TRUE(result.is_error());
    EXPECT_EQ(result.error(), ConfigStorageError::NOT_LOADED);
}

TEST_F(ConfigModulesTest, StoreAndRetrieveConfig) {
    CompleteServerConfig config;
    config.load_defaults();
    config.network.port = 9090;
    config.world.width = 1500.0f;
    
    auto store_result = storage_->store_config(config);
    ASSERT_TRUE(store_result.is_ok());
    
    EXPECT_TRUE(storage_->is_loaded());
    
    auto get_result = storage_->get_config();
    ASSERT_TRUE(get_result.is_ok());
    
    const auto& retrieved_config = get_result.value();
    EXPECT_EQ(retrieved_config.network.port, 9090);
    EXPECT_EQ(retrieved_config.world.width, 1500.0f);
}

TEST_F(ConfigModulesTest, GetServerConfigSubset) {
    CompleteServerConfig config;
    config.load_defaults();
    config.network.port = 7777;
    config.network.bind_address = "192.168.1.1";
    
    auto store_result = storage_->store_config(config);
    ASSERT_TRUE(store_result.is_ok());
    
    auto server_config_result = storage_->get_server_config();
    ASSERT_TRUE(server_config_result.is_ok());
    
    const auto& server_config = server_config_result.value();
    EXPECT_EQ(server_config.port, 7777);
    EXPECT_EQ(server_config.host, "192.168.1.1");
}

TEST_F(ConfigModulesTest, GetGameConfigSubset) {
    CompleteServerConfig config;
    config.load_defaults();
    config.game_tick.tick_rate = 30;
    config.world.width = 3000.0f;
    config.world.height = 2000.0f;
    
    auto store_result = storage_->store_config(config);
    ASSERT_TRUE(store_result.is_ok());
    
    auto game_config_result = storage_->get_game_config();
    ASSERT_TRUE(game_config_result.is_ok());
    
    const auto& game_config = game_config_result.value();
    EXPECT_EQ(game_config.tick_rate, 30.0f);
    EXPECT_EQ(game_config.world_size.x, 3000.0f);
    EXPECT_EQ(game_config.world_size.y, 2000.0f);
}

TEST_F(ConfigModulesTest, ConfigChangeCallback) {
    bool callback_called = false;
    CompleteServerConfig callback_config;
    
    auto callback_id = storage_->register_change_callback(
        [&callback_called, &callback_config](const CompleteServerConfig& config) {
            callback_called = true;
            callback_config = config;
        }
    );
    
    CompleteServerConfig config;
    config.load_defaults();
    config.network.port = 5555;
    
    auto store_result = storage_->store_config(config);
    ASSERT_TRUE(store_result.is_ok());
    
    EXPECT_TRUE(callback_called);
    EXPECT_EQ(callback_config.network.port, 5555);
    
    // Unregister callback
    auto unregister_result = storage_->unregister_change_callback(callback_id);
    EXPECT_TRUE(unregister_result.is_ok());
}

// Integration Tests

TEST_F(ConfigModulesTest, EndToEndConfigurationFlow) {
    // Create configuration manager with our modules
    auto config_manager = std::make_unique<ConfigurationManager>(
        std::move(parser_),
        std::move(validator_),
        std::move(storage_)
    );
    
    // Simulate command line arguments
    int argc = 7;
    char* argv[] = {
        "test_program",
        "--port", "8888",
        "--world-width", "1500",
        "--tick-rate", "25"
    };
    
    auto load_result = config_manager->load_from_args(argc, argv);
    ASSERT_TRUE(load_result.is_ok());
    
    EXPECT_TRUE(config_manager->is_loaded());
    
    // Get server configuration
    auto server_config_result = config_manager->get_server_config();
    ASSERT_TRUE(server_config_result.is_ok());
    
    const auto& server_config = server_config_result.value();
    EXPECT_EQ(server_config.port, 8888);
    
    // Get game configuration
    auto game_config_result = config_manager->get_game_config();
    ASSERT_TRUE(game_config_result.is_ok());
    
    const auto& game_config = game_config_result.value();
    EXPECT_EQ(game_config.tick_rate, 25.0f);
    EXPECT_EQ(game_config.world_size.x, 1500.0f);
    
    // Test summary
    std::string summary = config_manager->get_summary();
    EXPECT_FALSE(summary.empty());
    EXPECT_NE(summary.find("Port: 8888"), std::string::npos);
}

TEST_F(ConfigModulesTest, ConfigurationValidationErrors) {
    auto config_manager = std::make_unique<ConfigurationManager>(
        std::move(parser_),
        std::move(validator_),
        std::move(storage_)
    );
    
    // Simulate invalid command line arguments
    int argc = 3;
    char* argv[] = {
        "test_program",
        "--port", "99999" // Invalid port
    };
    
    auto load_result = config_manager->load_from_args(argc, argv);
    EXPECT_TRUE(load_result.is_error());
    
    // Should contain validation error information
    std::string error_msg = load_result.error();
    EXPECT_NE(error_msg.find("validation failed"), std::string::npos);
    EXPECT_NE(error_msg.find("port"), std::string::npos);
}

} // namespace agar