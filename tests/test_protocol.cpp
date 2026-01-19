/**
 * @file test_protocol.cpp
 * @brief Unit tests for protocol message structures and serialization
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "../shared/protocol.hpp"
#include <vector>
#include <cstring>

using namespace agar;

TEST_CASE("Protocol message header validation", "[protocol]") {
    SECTION("Valid message headers") {
        MessageHeader header;
        header.type = MessageType::JOIN_REQUEST;
        header.length = sizeof(JoinRequest);
        
        REQUIRE(validateMessageHeader(header));
        REQUIRE(validateMessageHeader(header, MessageType::JOIN_REQUEST));
    }
    
    SECTION("Invalid message type") {
        MessageHeader header;
        header.type = static_cast<MessageType>(0);
        header.length = sizeof(JoinRequest);
        
        REQUIRE_FALSE(validateMessageHeader(header));
        
        header.type = static_cast<MessageType>(255);
        REQUIRE_FALSE(validateMessageHeader(header));
    }
    
    SECTION("Invalid message length") {
        MessageHeader header;
        header.type = MessageType::JOIN_REQUEST;
        header.length = 0;
        
        REQUIRE_FALSE(validateMessageHeader(header));
        
        header.length = MAX_MESSAGE_SIZE + 1;
        REQUIRE_FALSE(validateMessageHeader(header));
    }
    
    SECTION("Wrong expected type") {
        MessageHeader header;
        header.type = MessageType::JOIN_REQUEST;
        header.length = sizeof(JoinRequest);
        
        REQUIRE_FALSE(validateMessageHeader(header, MessageType::INPUT));
    }
}

TEST_CASE("JoinRequest message validation and serialization", "[protocol]") {
    SECTION("Valid join request") {
        JoinRequest request = createJoinRequest("TestPlayer");
        
        REQUIRE(validateJoinRequest(request));
        REQUIRE(request.header.type == MessageType::JOIN_REQUEST);
        REQUIRE(request.header.length == sizeof(JoinRequest));
        REQUIRE(std::string(request.playerName) == "TestPlayer");
    }
    
    SECTION("Empty player name") {
        JoinRequest request = {};
        request.header.type = MessageType::JOIN_REQUEST;
        request.header.length = sizeof(JoinRequest);
        std::strcpy(request.playerName, "");
        
        REQUIRE_FALSE(validateJoinRequest(request));
    }
    
    SECTION("Player name without null terminator") {
        JoinRequest request = {};
        request.header.type = MessageType::JOIN_REQUEST;
        request.header.length = sizeof(JoinRequest);
        std::memset(request.playerName, 'A', 32);
        
        REQUIRE_FALSE(validateJoinRequest(request));
    }
    
    SECTION("Serialization round-trip") {
        JoinRequest original = createJoinRequest("TestPlayer123");
        uint8_t buffer[sizeof(JoinRequest)];
        
        size_t written = serializeJoinRequest(original, buffer, sizeof(buffer));
        REQUIRE(written == sizeof(JoinRequest));
        
        JoinRequest deserialized;
        size_t read = deserializeJoinRequest(buffer, sizeof(buffer), deserialized);
        REQUIRE(read == sizeof(JoinRequest));
        
        REQUIRE(deserialized.header.type == original.header.type);
        REQUIRE(deserialized.header.length == original.header.length);
        REQUIRE(std::string(deserialized.playerName) == std::string(original.playerName));
    }
    
    SECTION("Long player name truncation") {
        std::string longName(50, 'X');
        JoinRequest request = createJoinRequest(longName);
        
        REQUIRE(validateJoinRequest(request));
        REQUIRE(std::strlen(request.playerName) <= MAX_PLAYER_NAME_LENGTH);
    }
}

TEST_CASE("JoinAccept message serialization", "[protocol]") {
    SECTION("Serialization round-trip") {
        JoinAccept original = createJoinAccept(12345, 3000, 3000);
        uint8_t buffer[sizeof(JoinAccept)];
        
        size_t written = serializeJoinAccept(original, buffer, sizeof(buffer));
        REQUIRE(written == sizeof(JoinAccept));
        
        JoinAccept deserialized;
        size_t read = deserializeJoinAccept(buffer, sizeof(buffer), deserialized);
        REQUIRE(read == sizeof(JoinAccept));
        
        REQUIRE(deserialized.header.type == MessageType::JOIN_ACCEPT);
        REQUIRE(deserialized.playerId == 12345);
        REQUIRE(deserialized.worldWidth == 3000);
        REQUIRE(deserialized.worldHeight == 3000);
    }
    
    SECTION("Endianness handling") {
        JoinAccept accept = createJoinAccept(0x12345678, 0x1234, 0x5678);
        uint8_t buffer[sizeof(JoinAccept)];
        
        size_t written = serializeJoinAccept(accept, buffer, sizeof(buffer));
        REQUIRE(written == sizeof(JoinAccept));
        
        JoinAccept deserialized;
        size_t read = deserializeJoinAccept(buffer, sizeof(buffer), deserialized);
        REQUIRE(read == sizeof(JoinAccept));
        
        REQUIRE(deserialized.playerId == 0x12345678);
        REQUIRE(deserialized.worldWidth == 0x1234);
        REQUIRE(deserialized.worldHeight == 0x5678);
    }
}

TEST_CASE("Input message validation and serialization", "[protocol]") {
    SECTION("Valid input message") {
        Vec2 direction(0.5f, -0.8f);
        Input input = createInput(100, direction);
        
        REQUIRE(validateInput(input));
        REQUIRE(input.header.type == MessageType::INPUT);
        REQUIRE(input.sequence == 100);
        REQUIRE(input.deltaX == Catch::Approx(0.5303f).epsilon(0.01f)); // Normalized
        REQUIRE(input.deltaY == Catch::Approx(-0.8485f).epsilon(0.01f)); // Normalized
    }
    
    SECTION("Invalid input with NaN") {
        Input input = {};
        input.header.type = MessageType::INPUT;
        input.header.length = sizeof(Input);
        input.sequence = 1;
        input.deltaX = std::numeric_limits<float>::quiet_NaN();
        input.deltaY = 0.5f;
        
        REQUIRE_FALSE(validateInput(input));
    }
    
    SECTION("Invalid input with infinity") {
        Input input = {};
        input.header.type = MessageType::INPUT;
        input.header.length = sizeof(Input);
        input.sequence = 1;
        input.deltaX = 0.5f;
        input.deltaY = std::numeric_limits<float>::infinity();
        
        REQUIRE_FALSE(validateInput(input));
    }
    
    SECTION("Input with large values gets normalized") {
        Vec2 direction(100.0f, -200.0f);
        Input input = createInput(50, direction);
        
        REQUIRE(validateInput(input));
        REQUIRE(std::abs(input.deltaX) <= 1.0f);
        REQUIRE(std::abs(input.deltaY) <= 1.0f);
    }
    
    SECTION("Serialization round-trip") {
        Vec2 direction(0.6f, 0.8f);
        Input original = createInput(999, direction);
        uint8_t buffer[sizeof(Input)];
        
        size_t written = serializeInput(original, buffer, sizeof(buffer));
        REQUIRE(written == sizeof(Input));
        
        Input deserialized;
        size_t read = deserializeInput(buffer, sizeof(buffer), deserialized);
        REQUIRE(read == sizeof(Input));
        
        REQUIRE(deserialized.header.type == MessageType::INPUT);
        REQUIRE(deserialized.sequence == 999);
        REQUIRE(deserialized.deltaX == Catch::Approx(original.deltaX).epsilon(0.001f));
        REQUIRE(deserialized.deltaY == Catch::Approx(original.deltaY).epsilon(0.001f));
    }
}

TEST_CASE("EntityData validation and serialization", "[protocol]") {
    SECTION("Valid player entity data") {
        EntityData entity = {};
        entity.id = 123;
        entity.type = EntityType::PLAYER;
        entity.x = 100.5f;
        entity.y = -200.3f;
        entity.radius = 15.0f;
        
        REQUIRE(validateEntityData(entity));
    }
    
    SECTION("Valid pellet entity data") {
        EntityData entity = {};
        entity.id = 456;
        entity.type = EntityType::PELLET;
        entity.x = 50.0f;
        entity.y = 75.0f;
        entity.radius = 3.0f;
        
        REQUIRE(validateEntityData(entity));
    }
    
    SECTION("Invalid entity type") {
        EntityData entity = {};
        entity.id = 123;
        entity.type = static_cast<EntityType>(99);
        entity.x = 100.0f;
        entity.y = 200.0f;
        entity.radius = 10.0f;
        
        REQUIRE_FALSE(validateEntityData(entity));
    }
    
    SECTION("Invalid coordinates") {
        EntityData entity = {};
        entity.id = 123;
        entity.type = EntityType::PLAYER;
        entity.x = std::numeric_limits<float>::quiet_NaN();
        entity.y = 200.0f;
        entity.radius = 10.0f;
        
        REQUIRE_FALSE(validateEntityData(entity));
    }
    
    SECTION("Invalid radius") {
        EntityData entity = {};
        entity.id = 123;
        entity.type = EntityType::PLAYER;
        entity.x = 100.0f;
        entity.y = 200.0f;
        entity.radius = -5.0f;
        
        REQUIRE_FALSE(validateEntityData(entity));
        
        entity.radius = 0.0f;
        REQUIRE_FALSE(validateEntityData(entity));
    }
    
    SECTION("Serialization round-trip") {
        EntityData original = {};
        original.id = 0x12345678;
        original.type = EntityType::PLAYER;
        original.x = 123.456f;
        original.y = -789.012f;
        original.radius = 25.5f;
        
        uint8_t buffer[sizeof(EntityData)];
        size_t written = serializeEntityData(original, buffer, sizeof(buffer));
        REQUIRE(written == sizeof(EntityData));
        
        EntityData deserialized;
        size_t read = deserializeEntityData(buffer, sizeof(buffer), deserialized);
        REQUIRE(read == sizeof(EntityData));
        
        REQUIRE(deserialized.id == original.id);
        REQUIRE(deserialized.type == original.type);
        REQUIRE(deserialized.x == Catch::Approx(original.x).epsilon(0.001f));
        REQUIRE(deserialized.y == Catch::Approx(original.y).epsilon(0.001f));
        REQUIRE(deserialized.radius == Catch::Approx(original.radius).epsilon(0.001f));
    }
}

TEST_CASE("SnapshotDelta message serialization", "[protocol]") {
    SECTION("Empty snapshot delta") {
        EntityData playerState = {};
        playerState.id = 1;
        playerState.type = EntityType::PLAYER;
        playerState.x = 100.0f;
        playerState.y = 200.0f;
        playerState.radius = 20.0f;
        
        SnapshotDelta delta = createSnapshotDelta(500, playerState, 0, 0, 0);
        
        std::vector<EntityData> added;
        std::vector<uint32_t> removed;
        std::vector<EntityData> updated;
        
        uint8_t buffer[1024];
        size_t written = serializeSnapshotDelta(delta, added, removed, updated, buffer, sizeof(buffer));
        
        REQUIRE(written == sizeof(SnapshotDelta));
        REQUIRE(written > 0);
    }
    
    SECTION("Snapshot delta with entities") {
        EntityData playerState = {};
        playerState.id = 1;
        playerState.type = EntityType::PLAYER;
        playerState.x = 100.0f;
        playerState.y = 200.0f;
        playerState.radius = 20.0f;
        
        // Create test entities
        std::vector<EntityData> added;
        EntityData pellet = {};
        pellet.id = 2;
        pellet.type = EntityType::PELLET;
        pellet.x = 150.0f;
        pellet.y = 250.0f;
        pellet.radius = 3.0f;
        added.push_back(pellet);
        
        std::vector<uint32_t> removed = {999, 888};
        
        std::vector<EntityData> updated;
        EntityData updatedPlayer = {};
        updatedPlayer.id = 3;
        updatedPlayer.type = EntityType::PLAYER;
        updatedPlayer.x = 300.0f;
        updatedPlayer.y = 400.0f;
        updatedPlayer.radius = 25.0f;
        updated.push_back(updatedPlayer);
        
        SnapshotDelta delta = createSnapshotDelta(750, playerState, 
                                                 static_cast<uint16_t>(added.size()),
                                                 static_cast<uint16_t>(removed.size()),
                                                 static_cast<uint16_t>(updated.size()));
        
        uint8_t buffer[1024];
        size_t written = serializeSnapshotDelta(delta, added, removed, updated, buffer, sizeof(buffer));
        
        REQUIRE(written > sizeof(SnapshotDelta));
        
        // Verify the message can be partially deserialized (header and fixed fields)
        MessageHeader header;
        size_t headerBytes = deserializeHeader(buffer, written, header);
        REQUIRE(headerBytes > 0);
        REQUIRE(header.type == MessageType::SNAPSHOT_DELTA);
        REQUIRE(header.length == written);
    }
    
    SECTION("Count mismatch validation") {
        EntityData playerState = {};
        playerState.id = 1;
        playerState.type = EntityType::PLAYER;
        playerState.x = 100.0f;
        playerState.y = 200.0f;
        playerState.radius = 20.0f;
        
        SnapshotDelta delta = createSnapshotDelta(100, playerState, 1, 0, 0); // Says 1 added
        
        std::vector<EntityData> added; // But empty vector
        std::vector<uint32_t> removed;
        std::vector<EntityData> updated;
        
        uint8_t buffer[1024];
        size_t written = serializeSnapshotDelta(delta, added, removed, updated, buffer, sizeof(buffer));
        
        REQUIRE(written == 0); // Should fail due to count mismatch
    }
}

TEST_CASE("Endianness conversion functions", "[protocol]") {
    SECTION("16-bit endianness conversion") {
        uint16_t original = 0x1234;
        uint16_t network = hostToNetwork16(original);
        uint16_t restored = networkToHost16(network);
        
        REQUIRE(restored == original);
        
        // On little-endian systems, network should be byte-swapped
        // On big-endian systems, network should be the same
        // We can't assume the host endianness, but round-trip should work
    }
    
    SECTION("32-bit endianness conversion") {
        uint32_t original = 0x12345678;
        uint32_t network = hostToNetwork32(original);
        uint32_t restored = networkToHost32(network);
        
        REQUIRE(restored == original);
    }
    
    SECTION("Float endianness conversion") {
        float original = 123.456f;
        float network = hostToNetworkFloat(original);
        float restored = networkToHostFloat(network);
        
        REQUIRE(restored == Catch::Approx(original).epsilon(0.001f));
    }
    
    SECTION("Special float values") {
        float values[] = {0.0f, -0.0f, 1.0f, -1.0f, 
                         std::numeric_limits<float>::infinity(),
                         -std::numeric_limits<float>::infinity()};
        
        for (float original : values) {
            float network = hostToNetworkFloat(original);
            float restored = networkToHostFloat(network);
            
            if (std::isinf(original)) {
                REQUIRE(std::isinf(restored));
                REQUIRE((original > 0) == (restored > 0));
            } else {
                REQUIRE(restored == Catch::Approx(original).epsilon(0.001f));
            }
        }
    }
}

TEST_CASE("Message creation utilities", "[protocol]") {
    SECTION("Create join request") {
        JoinRequest request = createJoinRequest("Player1");
        
        REQUIRE(request.header.type == MessageType::JOIN_REQUEST);
        REQUIRE(request.header.length == sizeof(JoinRequest));
        REQUIRE(std::string(request.playerName) == "Player1");
        REQUIRE(validateJoinRequest(request));
    }
    
    SECTION("Create join accept") {
        JoinAccept accept = createJoinAccept(42, 1000, 2000);
        
        REQUIRE(accept.header.type == MessageType::JOIN_ACCEPT);
        REQUIRE(accept.header.length == sizeof(JoinAccept));
        REQUIRE(accept.playerId == 42);
        REQUIRE(accept.worldWidth == 1000);
        REQUIRE(accept.worldHeight == 2000);
    }
    
    SECTION("Create input with normalization") {
        Vec2 direction(3.0f, 4.0f); // Length = 5
        Input input = createInput(123, direction);
        
        REQUIRE(input.header.type == MessageType::INPUT);
        REQUIRE(input.header.length == sizeof(Input));
        REQUIRE(input.sequence == 123);
        REQUIRE(validateInput(input));
        
        // Should be normalized
        float length = std::sqrt(input.deltaX * input.deltaX + input.deltaY * input.deltaY);
        REQUIRE(length == Catch::Approx(1.0f).epsilon(0.01f));
    }
    
    SECTION("Create entity data from entity") {
        Player player(456, Vec2(100.0f, 200.0f), 25.0f);
        EntityData data = createEntityData(player);
        
        REQUIRE(data.id == 456);
        REQUIRE(data.type == EntityType::PLAYER);
        REQUIRE(data.x == 100.0f);
        REQUIRE(data.y == 200.0f);
        REQUIRE(data.radius == player.getRadius());
        REQUIRE(validateEntityData(data));
    }
}

TEST_CASE("Enhanced input validation and sanitization", "[protocol][validation]") {
    SECTION("NaN detection in input") {
        Input input = {};
        input.header.type = MessageType::INPUT;
        input.header.length = sizeof(Input);
        input.sequence = 1;
        input.deltaX = std::numeric_limits<float>::quiet_NaN();
        input.deltaY = 0.5f;
        
        REQUIRE_FALSE(validateInput(input));
    }
    
    SECTION("Infinity detection in input") {
        Input input = {};
        input.header.type = MessageType::INPUT;
        input.header.length = sizeof(Input);
        input.sequence = 1;
        input.deltaX = 0.5f;
        input.deltaY = std::numeric_limits<float>::infinity();
        
        REQUIRE_FALSE(validateInput(input));
    }
    
    SECTION("Input sanitization") {
        Input input = {};
        input.header.type = MessageType::INPUT;
        input.header.length = sizeof(Input);
        input.sequence = 1;
        input.deltaX = 100.0f;  // Large value
        input.deltaY = -200.0f; // Large value
        
        REQUIRE(sanitizeInput(input));
        REQUIRE(validateInput(input));
        REQUIRE(std::abs(input.deltaX) <= 1.0f);
        REQUIRE(std::abs(input.deltaY) <= 1.0f);
    }
    
    SECTION("Very small vector validation") {
        Input input = {};
        input.header.type = MessageType::INPUT;
        input.header.length = sizeof(Input);
        input.sequence = 1;
        input.deltaX = 1e-7f;  // Very small value
        input.deltaY = 1e-7f;  // Very small value
        
        REQUIRE_FALSE(validateInput(input));
    }
}

TEST_CASE("Enhanced entity data validation", "[protocol][validation]") {
    SECTION("Entity ID validation") {
        EntityData entity = {};
        entity.id = 0; // Invalid ID
        entity.type = EntityType::PLAYER;
        entity.x = 100.0f;
        entity.y = 200.0f;
        entity.radius = 10.0f;
        
        REQUIRE_FALSE(validateEntityData(entity));
    }
    
    SECTION("Position validation with world bounds") {
        EntityData entity = {};
        entity.id = 123;
        entity.type = EntityType::PLAYER;
        entity.x = 60000.0f; // Outside default world bounds
        entity.y = 200.0f;
        entity.radius = 10.0f;
        
        REQUIRE_FALSE(validateEntityData(entity));
    }
    
    SECTION("Type-specific radius validation") {
        EntityData pellet = {};
        pellet.id = 456;
        pellet.type = EntityType::PELLET;
        pellet.x = 100.0f;
        pellet.y = 200.0f;
        pellet.radius = 0.1f; // Too small for pellet
        
        REQUIRE_FALSE(validateEntityData(pellet));
        
        pellet.radius = 15.0f; // Too large for pellet
        REQUIRE_FALSE(validateEntityData(pellet));
        
        pellet.radius = 3.0f; // Valid for pellet
        REQUIRE(validateEntityData(pellet));
    }
    
    SECTION("Entity data sanitization") {
        EntityData entity = {};
        entity.id = 123;
        entity.type = EntityType::PLAYER;
        entity.x = std::numeric_limits<float>::quiet_NaN();
        entity.y = 200.0f;
        entity.radius = -5.0f; // Invalid radius
        
        Vec2 worldMin(-1000.0f, -1000.0f);
        Vec2 worldMax(1000.0f, 1000.0f);
        
        REQUIRE(sanitizeEntityData(entity, worldMin, worldMax));
        REQUIRE(validateEntityData(entity, worldMin, worldMax));
        REQUIRE(entity.x == 0.0f); // NaN replaced with 0
        REQUIRE(entity.radius > 0.0f); // Invalid radius replaced
    }
}

TEST_CASE("Floating-point validation utilities", "[protocol][validation]") {
    SECTION("Float value validation") {
        REQUIRE(validateFloatValue(123.456f));
        REQUIRE(validateFloatValue(0.0f));
        REQUIRE(validateFloatValue(-123.456f));
        
        REQUIRE_FALSE(validateFloatValue(std::numeric_limits<float>::quiet_NaN()));
        REQUIRE_FALSE(validateFloatValue(std::numeric_limits<float>::infinity()));
        REQUIRE_FALSE(validateFloatValue(-std::numeric_limits<float>::infinity()));
    }
    
    SECTION("Float sanitization") {
        REQUIRE(sanitizeFloatValue(123.456f) == 123.456f);
        REQUIRE(sanitizeFloatValue(std::numeric_limits<float>::quiet_NaN()) == 0.0f);
        REQUIRE(sanitizeFloatValue(std::numeric_limits<float>::infinity(), 42.0f) == 42.0f);
    }
    
    SECTION("Float validation and clamping") {
        REQUIRE(validateAndClampFloat(5.0f, 0.0f, 10.0f) == 5.0f);
        REQUIRE(validateAndClampFloat(15.0f, 0.0f, 10.0f) == 10.0f);
        REQUIRE(validateAndClampFloat(-5.0f, 0.0f, 10.0f) == 0.0f);
        
        float result = validateAndClampFloat(std::numeric_limits<float>::quiet_NaN(), 0.0f, 10.0f);
        REQUIRE(std::isnan(result));
    }
}

TEST_CASE("Vector validation utilities", "[protocol][validation]") {
    SECTION("Vector validation") {
        REQUIRE(validateVector(Vec2(1.0f, 2.0f)));
        REQUIRE(validateVector(Vec2(0.0f, 0.0f)));
        
        REQUIRE_FALSE(validateVector(Vec2(std::numeric_limits<float>::quiet_NaN(), 2.0f)));
        REQUIRE_FALSE(validateVector(Vec2(1.0f, std::numeric_limits<float>::infinity())));
    }
    
    SECTION("Vector sanitization") {
        Vec2 valid = sanitizeVector(Vec2(1.0f, 2.0f));
        REQUIRE(valid.x == 1.0f);
        REQUIRE(valid.y == 2.0f);
        
        Vec2 sanitized = sanitizeVector(Vec2(std::numeric_limits<float>::quiet_NaN(), 
                                           std::numeric_limits<float>::infinity()));
        REQUIRE(sanitized.x == 0.0f);
        REQUIRE(sanitized.y == 0.0f);
    }
    
    SECTION("Movement vector validation and normalization") {
        Vec2 normal = validateAndNormalizeMovement(Vec2(0.6f, 0.8f));
        REQUIRE(normal.x == Catch::Approx(0.6f).epsilon(0.01f));
        REQUIRE(normal.y == Catch::Approx(0.8f).epsilon(0.01f));
        
        Vec2 large = validateAndNormalizeMovement(Vec2(100.0f, 200.0f));
        float magnitude = large.length();
        REQUIRE(magnitude == Catch::Approx(1.0f).epsilon(0.01f));
        
        Vec2 invalid = validateAndNormalizeMovement(Vec2(std::numeric_limits<float>::quiet_NaN(), 1.0f));
        REQUIRE(invalid.x == 0.0f);
        REQUIRE(invalid.y == 0.0f);
    }
}

TEST_CASE("String validation", "[protocol][validation]") {
    SECTION("Valid strings") {
        char validName[] = "TestPlayer";
        REQUIRE(validateString(validName, sizeof(validName)));
    }
    
    SECTION("Empty string") {
        char emptyName[] = "";
        REQUIRE_FALSE(validateString(emptyName, sizeof(emptyName)));
    }
    
    SECTION("Whitespace-only string") {
        char whitespace[] = "   \t  ";
        REQUIRE_FALSE(validateString(whitespace, sizeof(whitespace)));
    }
    
    SECTION("String without null terminator") {
        char noNull[5] = {'T', 'e', 's', 't', 'X'};
        REQUIRE_FALSE(validateString(noNull, sizeof(noNull)));
    }
    
    SECTION("Null pointer") {
        REQUIRE_FALSE(validateString(nullptr, 10));
    }
}

TEST_CASE("Rate limiting validation", "[protocol][validation]") {
    SECTION("Valid rate limiting") {
        uint64_t lastTime = 1000;
        uint64_t currentTime = 1020;
        uint64_t minInterval = 16;
        
        REQUIRE(validateRateLimit(lastTime, currentTime, minInterval));
    }
    
    SECTION("Rate limited") {
        uint64_t lastTime = 1000;
        uint64_t currentTime = 1010;
        uint64_t minInterval = 16;
        
        REQUIRE_FALSE(validateRateLimit(lastTime, currentTime, minInterval));
    }
    
    SECTION("Clock went backwards") {
        uint64_t lastTime = 1000;
        uint64_t currentTime = 900;
        uint64_t minInterval = 16;
        
        REQUIRE(validateRateLimit(lastTime, currentTime, minInterval));
    }
}

TEST_CASE("Message size validation", "[protocol][validation]") {
    SECTION("Valid message size") {
        REQUIRE(validateMessageSize(100, 200));
        REQUIRE(validateMessageSize(MAX_MESSAGE_SIZE, MAX_MESSAGE_SIZE));
    }
    
    SECTION("Invalid message sizes") {
        REQUIRE_FALSE(validateMessageSize(0, 100));
        REQUIRE_FALSE(validateMessageSize(200, 100));
        REQUIRE_FALSE(validateMessageSize(MAX_MESSAGE_SIZE + 1, MAX_MESSAGE_SIZE + 100));
    }
}

TEST_CASE("Buffer overflow protection", "[protocol]") {
    SECTION("Serialize to small buffer") {
        JoinRequest request = createJoinRequest("Test");
        uint8_t smallBuffer[10]; // Too small
        
        size_t written = serializeJoinRequest(request, smallBuffer, sizeof(smallBuffer));
        REQUIRE(written == 0);
    }
    
    SECTION("Deserialize from small buffer") {
        uint8_t smallBuffer[10] = {0}; // Too small
        JoinRequest request;
        
        size_t read = deserializeJoinRequest(smallBuffer, sizeof(smallBuffer), request);
        REQUIRE(read == 0);
    }
    
    SECTION("Message size limits") {
        // Test that we respect MAX_MESSAGE_SIZE
        EntityData playerState = {};
        playerState.id = 1;
        playerState.type = EntityType::PLAYER;
        playerState.x = 0.0f;
        playerState.y = 0.0f;
        playerState.radius = 10.0f;
        
        // Try to create a message that would exceed MAX_MESSAGE_SIZE
        uint16_t tooManyEntities = MAX_ENTITIES_PER_MESSAGE + 1;
        SnapshotDelta delta = createSnapshotDelta(1, playerState, tooManyEntities, 0, 0);
        
        // The message length should be clamped to MAX_MESSAGE_SIZE
        REQUIRE(delta.header.length <= MAX_MESSAGE_SIZE);
    }
}