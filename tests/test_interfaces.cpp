/**
 * @file test_interfaces.cpp
 * @brief Unit tests for fundamental interfaces
 * 
 * Tests the core interfaces for proper contract definition,
 * error handling, and dependency injection compatibility.
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_template_test_macros.hpp>
#include "agar_server/interfaces.hpp"
#include "agar_server/data_types.hpp"
#include "agar_server/result.hpp"
#include "agar_server/di_container.hpp"
#include <memory>
#include <vector>

using namespace agar;

// Mock implementations for testing

class MockEntity : public IEntity {
private:
    EntityId id_;
    Vec2 position_;
    float radius_;
    EntityType type_;
    bool valid_;

public:
    MockEntity(EntityId id, Vec2 pos, float radius, EntityType type)
        : id_(id), position_(pos), radius_(radius), type_(type), valid_(true) {}

    EntityId get_id() const override { return id_; }
    Vec2 get_position() const override { return position_; }
    void set_position(const Vec2& position) override { position_ = position; }
    float get_radius() const override { return radius_; }
    EntityType get_type() const override { return type_; }
    bool is_valid() const override { return valid_; }
    
    Result<void> update(float delta_time) override {
        if (!valid_) return error<void>("Entity is invalid");
        return ok();
    }
    
    void set_valid(bool valid) { valid_ = valid; }
};

class MockMessage : public IMessage {
private:
    MessageType type_;
    uint32_t sequence_;
    std::vector<uint8_t> data_;

public:
    MockMessage(MessageType type, uint32_t seq) : type_(type), sequence_(seq) {}

    MessageType get_type() const override { return type_; }
    uint32_t get_sequence() const override { return sequence_; }
    void set_sequence(uint32_t sequence) override { sequence_ = sequence; }
    
    Result<size_t> serialize(uint8_t* buffer, size_t buffer_size) const override {
        if (buffer_size < get_serialized_size()) {
            return error<size_t>("Buffer too small");
        }
        // Simple serialization for testing
        buffer[0] = static_cast<uint8_t>(type_);
        *reinterpret_cast<uint32_t*>(buffer + 1) = sequence_;
        return ok(static_cast<size_t>(5));
    }
    
    Result<void> deserialize(const uint8_t* buffer, size_t buffer_size) override {
        if (buffer_size < 5) return error<void>("Buffer too small");
        type_ = static_cast<MessageType>(buffer[0]);
        sequence_ = *reinterpret_cast<const uint32_t*>(buffer + 1);
        return ok();
    }
    
    size_t get_serialized_size() const override { return 5; }
    
    Result<void> validate() const override {
        if (static_cast<uint8_t>(type_) < 1 || static_cast<uint8_t>(type_) > 7) {
            return error<void>("Invalid message type");
        }
        return ok();
    }
};

class MockWorldManager : public IWorldManager {
private:
    std::vector<std::unique_ptr<IEntity>> entities_;
    BoundingBox world_bounds_;
    size_t max_entities_;

public:
    MockWorldManager(BoundingBox bounds, size_t max_entities = 1000)
        : world_bounds_(bounds), max_entities_(max_entities) {}

    Result<void> update(float delta_time) override {
        for (auto& entity : entities_) {
            auto result = entity->update(delta_time);
            if (result.is_error()) return result;
        }
        return ok();
    }
    
    Result<EntityId> add_entity(std::unique_ptr<IEntity> entity) override {
        if (!can_add_entity()) {
            return error<EntityId>("Maximum entities reached");
        }
        if (!entity || !entity->is_valid()) {
            return error<EntityId>("Invalid entity");
        }
        
        EntityId id = entity->get_id();
        entities_.push_back(std::move(entity));
        return ok(id);
    }
    
    Result<void> remove_entity(EntityId id) override {
        auto it = std::find_if(entities_.begin(), entities_.end(),
            [id](const auto& entity) { return entity->get_id() == id; });
        
        if (it == entities_.end()) {
            return error<void>("Entity not found");
        }
        
        entities_.erase(it);
        return ok();
    }
    
    std::vector<IEntity*> get_entities_in_area(const BoundingBox& area) override {
        std::vector<IEntity*> result;
        for (const auto& entity : entities_) {
            if (area.contains(entity->get_position())) {
                result.push_back(entity.get());
            }
        }
        return result;
    }
    
    IEntity* get_entity(EntityId id) override {
        auto it = std::find_if(entities_.begin(), entities_.end(),
            [id](const auto& entity) { return entity->get_id() == id; });
        return (it != entities_.end()) ? it->get() : nullptr;
    }
    
    std::vector<IEntity*> get_entities_by_type(EntityType type) override {
        std::vector<IEntity*> result;
        for (const auto& entity : entities_) {
            if (entity->get_type() == type) {
                result.push_back(entity.get());
            }
        }
        return result;
    }
    
    size_t get_entity_count() const override { return entities_.size(); }
    bool can_add_entity() const override { return entities_.size() < max_entities_; }
    BoundingBox get_world_bounds() const override { return world_bounds_; }
};

class MockNetworkServer : public INetworkServer {
private:
    bool running_;
    std::vector<ClientId> clients_;
    std::function<void(ClientId)> connection_callback_;
    std::function<void(ClientId)> disconnection_callback_;
    std::function<void(ClientId, const IMessage&)> message_callback_;

public:
    MockNetworkServer() : running_(false) {}

    Result<void> start(const ServerConfig& config) override {
        if (!config.is_valid()) return error<void>("Invalid configuration");
        running_ = true;
        return ok();
    }
    
    Result<void> stop() override {
        running_ = false;
        clients_.clear();
        return ok();
    }
    
    bool is_running() const override { return running_; }
    
    Result<void> broadcast_message(const IMessage& message) override {
        if (!running_) return error<void>("Server not running");
        auto validation = message.validate();
        if (validation.is_error()) return validation;
        return ok();
    }
    
    Result<void> send_to_client(ClientId client_id, const IMessage& message) override {
        if (!running_) return error<void>("Server not running");
        
        auto it = std::find(clients_.begin(), clients_.end(), client_id);
        if (it == clients_.end()) return error<void>("Client not found");
        
        auto validation = message.validate();
        if (validation.is_error()) return validation;
        return ok();
    }
    
    std::vector<ClientId> get_connected_clients() const override { return clients_; }
    size_t get_connection_count() const override { return clients_.size(); }
    
    Result<void> disconnect_client(ClientId client_id, const std::string& reason) override {
        auto it = std::find(clients_.begin(), clients_.end(), client_id);
        if (it == clients_.end()) return error<void>("Client not found");
        
        clients_.erase(it);
        if (disconnection_callback_) disconnection_callback_(client_id);
        return ok();
    }
    
    void set_connection_callback(std::function<void(ClientId)> callback) override {
        connection_callback_ = callback;
    }
    
    void set_disconnection_callback(std::function<void(ClientId)> callback) override {
        disconnection_callback_ = callback;
    }
    
    void set_message_callback(std::function<void(ClientId, const IMessage&)> callback) override {
        message_callback_ = callback;
    }
    
    // Test helper methods
    void simulate_client_connection(ClientId id) {
        clients_.push_back(id);
        if (connection_callback_) connection_callback_(id);
    }
};

class MockConfigurationManager : public IConfigurationManager {
private:
    bool loaded_;
    ServerConfig server_config_;
    GameConfig game_config_;
    std::string last_filename_;

public:
    MockConfigurationManager() : loaded_(false) {}

    Result<void> load_from_file(const std::string& filename) override {
        if (filename.empty()) return error<void>("Empty filename");
        
        // Simulate loading default configuration
        server_config_ = ServerConfig{};
        game_config_ = GameConfig{};
        last_filename_ = filename;
        loaded_ = true;
        return ok();
    }
    
    Result<void> load_from_args(int argc, char* argv[]) override {
        if (argc < 1) return error<void>("Invalid arguments");
        loaded_ = true;
        return ok();
    }
    
    Result<void> validate() const override {
        if (!loaded_) return error<void>("Configuration not loaded");
        if (!server_config_.is_valid()) return error<void>("Invalid server config");
        if (!game_config_.is_valid()) return error<void>("Invalid game config");
        return ok();
    }
    
    Result<ServerConfig> get_server_config() const override {
        if (!loaded_) return error<ServerConfig>("Configuration not loaded");
        return ok(server_config_);
    }
    
    Result<GameConfig> get_game_config() const override {
        if (!loaded_) return error<GameConfig>("Configuration not loaded");
        return ok(game_config_);
    }
    
    bool is_loaded() const override { return loaded_; }
    
    Result<void> reload() override {
        if (last_filename_.empty()) return error<void>("No previous source to reload");
        return load_from_file(last_filename_);
    }
    
    Result<void> save_to_file(const std::string& filename) const override {
        if (!loaded_) return error<void>("No configuration to save");
        if (filename.empty()) return error<void>("Empty filename");
        return ok();
    }
    
    std::string get_summary() const override {
        if (!loaded_) return "Configuration not loaded";
        return "Mock configuration loaded";
    }
};

// Test cases

TEST_CASE("Data types validation", "[interfaces][data_types]") {
    SECTION("Vec2 operations") {
        Vec2 v1(3.0f, 4.0f);
        Vec2 v2(1.0f, 2.0f);
        
        REQUIRE(v1.is_valid());
        REQUIRE(v1.length() == 5.0f);
        
        Vec2 sum = v1 + v2;
        REQUIRE(sum.x == 4.0f);
        REQUIRE(sum.y == 6.0f);
        
        Vec2 normalized = v1.normalized();
        REQUIRE(std::abs(normalized.length() - 1.0f) < 1e-6f);
    }
    
    SECTION("BoundingBox operations") {
        BoundingBox box(Vec2(0.0f, 0.0f), Vec2(10.0f, 10.0f));
        
        REQUIRE(box.contains(Vec2(5.0f, 5.0f)));
        REQUIRE_FALSE(box.contains(Vec2(15.0f, 5.0f)));
        
        Vec2 center = box.center();
        REQUIRE(center.x == 5.0f);
        REQUIRE(center.y == 5.0f);
    }
    
    SECTION("Configuration validation") {
        ServerConfig config;
        REQUIRE(config.is_valid());
        
        config.port = 0; // Invalid port
        REQUIRE_FALSE(config.is_valid());
        
        GameConfig game_config;
        REQUIRE(game_config.is_valid());
        
        game_config.tick_rate = -1.0f; // Invalid tick rate
        REQUIRE_FALSE(game_config.is_valid());
    }
    
    SECTION("EntityId operations") {
        EntityId id1(1, 0);
        EntityId id2(1, 0);
        EntityId id3(2, 0);
        
        REQUIRE(id1 == id2);
        REQUIRE(id1 != id3);
        REQUIRE(id1 < id3);
        REQUIRE(id1.is_valid());
        
        EntityId invalid;
        REQUIRE_FALSE(invalid.is_valid());
    }
}

TEST_CASE("Result pattern functionality", "[interfaces][result]") {
    SECTION("Successful results") {
        auto result = ok(42);
        REQUIRE(result.is_ok());
        REQUIRE_FALSE(result.is_error());
        REQUIRE(result.value() == 42);
        REQUIRE(static_cast<bool>(result));
    }
    
    SECTION("Error results") {
        auto result = error<int>("Something went wrong");
        REQUIRE_FALSE(result.is_ok());
        REQUIRE(result.is_error());
        REQUIRE(result.error() == "Something went wrong");
        REQUIRE_FALSE(static_cast<bool>(result));
    }
    
    SECTION("Void results") {
        auto success = ok();
        REQUIRE(success.is_ok());
        REQUIRE(static_cast<bool>(success));
        
        auto failure = error<void>("Failed operation");
        REQUIRE(failure.is_error());
        REQUIRE(failure.error() == "Failed operation");
        REQUIRE_FALSE(static_cast<bool>(failure));
    }
}

TEST_CASE("IEntity interface", "[interfaces][entity]") {
    EntityId id(1, 0);
    Vec2 position(10.0f, 20.0f);
    MockEntity entity(id, position, 5.0f, EntityType::PLAYER);
    
    SECTION("Basic properties") {
        REQUIRE(entity.get_id() == id);
        REQUIRE(entity.get_position() == position);
        REQUIRE(entity.get_radius() == 5.0f);
        REQUIRE(entity.get_type() == EntityType::PLAYER);
        REQUIRE(entity.is_valid());
    }
    
    SECTION("Position updates") {
        Vec2 new_pos(30.0f, 40.0f);
        entity.set_position(new_pos);
        REQUIRE(entity.get_position() == new_pos);
    }
    
    SECTION("Update operations") {
        auto result = entity.update(0.016f);
        REQUIRE(result.is_ok());
        
        entity.set_valid(false);
        result = entity.update(0.016f);
        REQUIRE(result.is_error());
    }
}

TEST_CASE("IMessage interface", "[interfaces][message]") {
    MockMessage message(MessageType::PLAYER_UPDATE, 123);
    
    SECTION("Basic properties") {
        REQUIRE(message.get_type() == MessageType::PLAYER_UPDATE);
        REQUIRE(message.get_sequence() == 123);
        
        message.set_sequence(456);
        REQUIRE(message.get_sequence() == 456);
    }
    
    SECTION("Serialization") {
        uint8_t buffer[10];
        auto result = message.serialize(buffer, sizeof(buffer));
        REQUIRE(result.is_ok());
        REQUIRE(result.value() == 5);
        
        // Test buffer too small
        result = message.serialize(buffer, 3);
        REQUIRE(result.is_error());
    }
    
    SECTION("Deserialization") {
        uint8_t buffer[5] = {3, 0x78, 0x56, 0x34, 0x12}; // Little endian 0x12345678
        auto result = message.deserialize(buffer, sizeof(buffer));
        REQUIRE(result.is_ok());
        REQUIRE(message.get_type() == MessageType::PLAYER_UPDATE);
        REQUIRE(message.get_sequence() == 0x12345678);
    }
    
    SECTION("Validation") {
        auto result = message.validate();
        REQUIRE(result.is_ok());
    }
}

TEST_CASE("IWorldManager interface", "[interfaces][world]") {
    BoundingBox world_bounds(Vec2(0.0f, 0.0f), Vec2(1000.0f, 1000.0f));
    MockWorldManager world_manager(world_bounds, 2); // Max 2 entities for testing
    
    SECTION("Basic properties") {
        REQUIRE(world_manager.get_entity_count() == 0);
        REQUIRE(world_manager.can_add_entity());
        REQUIRE(world_manager.get_world_bounds().min == world_bounds.min);
        REQUIRE(world_manager.get_world_bounds().max == world_bounds.max);
    }
    
    SECTION("Entity management") {
        EntityId id1(1, 0);
        auto entity1 = std::make_unique<MockEntity>(id1, Vec2(100.0f, 100.0f), 10.0f, EntityType::PLAYER);
        
        auto result = world_manager.add_entity(std::move(entity1));
        REQUIRE(result.is_ok());
        REQUIRE(result.value() == id1);
        REQUIRE(world_manager.get_entity_count() == 1);
        
        // Test entity retrieval
        IEntity* retrieved = world_manager.get_entity(id1);
        REQUIRE(retrieved != nullptr);
        REQUIRE(retrieved->get_id() == id1);
        
        // Test removal
        auto remove_result = world_manager.remove_entity(id1);
        REQUIRE(remove_result.is_ok());
        REQUIRE(world_manager.get_entity_count() == 0);
    }
    
    SECTION("Entity limits") {
        // Add maximum entities
        for (int i = 0; i < 2; ++i) {
            EntityId id(i + 1, 0);
            auto entity = std::make_unique<MockEntity>(id, Vec2(100.0f, 100.0f), 10.0f, EntityType::PLAYER);
            auto result = world_manager.add_entity(std::move(entity));
            REQUIRE(result.is_ok());
        }
        
        REQUIRE_FALSE(world_manager.can_add_entity());
        
        // Try to add one more
        EntityId id(3, 0);
        auto entity = std::make_unique<MockEntity>(id, Vec2(100.0f, 100.0f), 10.0f, EntityType::PLAYER);
        auto result = world_manager.add_entity(std::move(entity));
        REQUIRE(result.is_error());
    }
    
    SECTION("Spatial queries") {
        EntityId id1(1, 0);
        EntityId id2(2, 0);
        
        auto entity1 = std::make_unique<MockEntity>(id1, Vec2(100.0f, 100.0f), 10.0f, EntityType::PLAYER);
        auto entity2 = std::make_unique<MockEntity>(id2, Vec2(500.0f, 500.0f), 10.0f, EntityType::PELLET);
        
        world_manager.add_entity(std::move(entity1));
        world_manager.add_entity(std::move(entity2));
        
        // Query area containing only first entity
        BoundingBox query_area(Vec2(50.0f, 50.0f), Vec2(150.0f, 150.0f));
        auto entities = world_manager.get_entities_in_area(query_area);
        REQUIRE(entities.size() == 1);
        REQUIRE(entities[0]->get_id() == id1);
        
        // Query by type
        auto players = world_manager.get_entities_by_type(EntityType::PLAYER);
        REQUIRE(players.size() == 1);
        REQUIRE(players[0]->get_id() == id1);
        
        auto pellets = world_manager.get_entities_by_type(EntityType::PELLET);
        REQUIRE(pellets.size() == 1);
        REQUIRE(pellets[0]->get_id() == id2);
    }
}

TEST_CASE("INetworkServer interface", "[interfaces][network]") {
    MockNetworkServer server;
    
    SECTION("Server lifecycle") {
        REQUIRE_FALSE(server.is_running());
        
        ServerConfig config;
        auto result = server.start(config);
        REQUIRE(result.is_ok());
        REQUIRE(server.is_running());
        
        result = server.stop();
        REQUIRE(result.is_ok());
        REQUIRE_FALSE(server.is_running());
    }
    
    SECTION("Client management") {
        ServerConfig config;
        server.start(config);
        
        REQUIRE(server.get_connection_count() == 0);
        
        // Simulate client connection
        server.simulate_client_connection(1);
        REQUIRE(server.get_connection_count() == 1);
        
        auto clients = server.get_connected_clients();
        REQUIRE(clients.size() == 1);
        REQUIRE(clients[0] == 1);
        
        // Disconnect client
        auto result = server.disconnect_client(1, "Test disconnect");
        REQUIRE(result.is_ok());
        REQUIRE(server.get_connection_count() == 0);
    }
    
    SECTION("Message handling") {
        ServerConfig config;
        server.start(config);
        server.simulate_client_connection(1);
        
        MockMessage message(MessageType::PING, 123);
        
        // Send to specific client
        auto result = server.send_to_client(1, message);
        REQUIRE(result.is_ok());
        
        // Send to non-existent client
        result = server.send_to_client(999, message);
        REQUIRE(result.is_error());
        
        // Broadcast message
        result = server.broadcast_message(message);
        REQUIRE(result.is_ok());
    }
}

TEST_CASE("IConfigurationManager interface", "[interfaces][config]") {
    MockConfigurationManager config_manager;
    
    SECTION("Configuration lifecycle") {
        REQUIRE_FALSE(config_manager.is_loaded());
        
        auto result = config_manager.load_from_file("test_config.json");
        REQUIRE(result.is_ok());
        REQUIRE(config_manager.is_loaded());
        
        result = config_manager.validate();
        REQUIRE(result.is_ok());
    }
    
    SECTION("Configuration access") {
        config_manager.load_from_file("test_config.json");
        
        auto server_config = config_manager.get_server_config();
        REQUIRE(server_config.is_ok());
        REQUIRE(server_config.value().is_valid());
        
        auto game_config = config_manager.get_game_config();
        REQUIRE(game_config.is_ok());
        REQUIRE(game_config.value().is_valid());
        
        std::string summary = config_manager.get_summary();
        REQUIRE_FALSE(summary.empty());
    }
    
    SECTION("Error handling") {
        // Try to access config before loading
        auto server_config = config_manager.get_server_config();
        REQUIRE(server_config.is_error());
        
        auto validation = config_manager.validate();
        REQUIRE(validation.is_error());
        
        // Try to load with empty filename
        auto result = config_manager.load_from_file("");
        REQUIRE(result.is_error());
    }
}

TEST_CASE("Dependency injection compatibility", "[interfaces][di]") {
    DIContainer container;
    
    SECTION("Interface registration and resolution") {
        // Register mock implementations
        container.register_type<IWorldManager, MockWorldManager>();
        container.register_type<INetworkServer, MockNetworkServer>();
        container.register_type<IConfigurationManager, MockConfigurationManager>();
        
        // Resolve interfaces
        auto world_manager = container.resolve<IWorldManager>();
        REQUIRE(world_manager != nullptr);
        
        auto network_server = container.resolve<INetworkServer>();
        REQUIRE(network_server != nullptr);
        
        auto config_manager = container.resolve<IConfigurationManager>();
        REQUIRE(config_manager != nullptr);
        
        // Test that singletons return same instance
        auto world_manager2 = container.resolve<IWorldManager>();
        REQUIRE(world_manager.get() == world_manager2.get());
    }
    
    SECTION("Factory registration") {
        BoundingBox bounds(Vec2(0.0f, 0.0f), Vec2(1000.0f, 1000.0f));
        
        container.register_factory<IWorldManager>([bounds]() {
            return std::make_shared<MockWorldManager>(bounds, 500);
        });
        
        auto world_manager = container.resolve<IWorldManager>();
        REQUIRE(world_manager != nullptr);
        REQUIRE(world_manager->get_world_bounds().max.x == 1000.0f);
    }
}