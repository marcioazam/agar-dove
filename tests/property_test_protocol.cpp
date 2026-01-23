/**
 * @file property_test_protocol.cpp
 * @brief Property-based tests for protocol message serialization using RapidCheck
 * 
 * **Feature: agar-lite-server, Property 13: Message Serialization Round-trip**
 * **Validates: Requirements 8.5**
 * 
 * This file contains property-based tests that verify all protocol messages can be
 * serialized to binary format and then deserialized back to the original message
 * without data loss. Tests cover all message types with endianness handling.
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../src/network/protocol/protocol.hpp"
#include <vector>
#include <cstring>
#include <limits>
#include <algorithm>

using namespace agar;

// Custom generators for protocol messages and related types
namespace rc {

// Generator for valid player names (null-terminated, non-empty)
Gen<std::string> validPlayerName() {
    return gen::suchThat(
        gen::string<std::string>().with(gen::inRange('A', 'Z'), gen::inRange('a', 'z'), gen::inRange('0', '9')),
        [](const std::string& name) {
            return !name.empty() && name.length() <= MAX_PLAYER_NAME_LENGTH;
        }
    );
}

// Generator for valid entity IDs (non-zero)
Gen<uint32_t> validEntityId() {
    return gen::inRange<uint32_t>(1, std::numeric_limits<uint32_t>::max());
}

// Generator for valid world dimensions
Gen<uint16_t> validWorldDimension() {
    return gen::inRange<uint16_t>(100, 10000);
}

// Generator for valid sequence numbers
Gen<uint32_t> validSequence() {
    return gen::arbitrary<uint32_t>();
}

// Generator for valid normalized direction components
Gen<float> validDirectionComponent() {
    return gen::inRange(-1.0f, 1.0f);
}

// Generator for valid coordinates
Gen<float> validCoordinate() {
    return gen::inRange(-10000.0f, 10000.0f);
}

// Generator for valid radius values
Gen<float> validRadius() {
    return gen::inRange(0.1f, 1000.0f);
}

// Generator for valid server tick
Gen<uint32_t> validServerTick() {
    return gen::arbitrary<uint32_t>();
}

// Generator for valid entity counts
Gen<uint16_t> validEntityCount() {
    return gen::inRange<uint16_t>(0, 100); // Keep reasonable for testing
}

// Generator for EntityType
template<>
struct Arbitrary<EntityType> {
    static Gen<EntityType> arbitrary() {
        return gen::element(EntityType::PLAYER, EntityType::PELLET);
    }
};

// Generator for EntityData
template<>
struct Arbitrary<EntityData> {
    static Gen<EntityData> arbitrary() {
        return gen::apply([](uint32_t id, EntityType type, float x, float y, float radius) {
            EntityData entity = {};
            entity.id = id;
            entity.type = type;
            entity.x = x;
            entity.y = y;
            entity.radius = radius;
            return entity;
        }, validEntityId(), gen::arbitrary<EntityType>(), 
           validCoordinate(), validCoordinate(), validRadius());
    }
};

// Generator for JoinRequest
template<>
struct Arbitrary<JoinRequest> {
    static Gen<JoinRequest> arbitrary() {
        return gen::map(validPlayerName(), [](const std::string& name) {
            return createJoinRequest(name);
        });
    }
};

// Generator for JoinAccept
template<>
struct Arbitrary<JoinAccept> {
    static Gen<JoinAccept> arbitrary() {
        return gen::apply([](uint32_t playerId, uint16_t width, uint16_t height) {
            return createJoinAccept(playerId, width, height);
        }, validEntityId(), validWorldDimension(), validWorldDimension());
    }
};

// Generator for Input
template<>
struct Arbitrary<Input> {
    static Gen<Input> arbitrary() {
        return gen::apply([](uint32_t sequence, float deltaX, float deltaY) {
            Input input = {};
            input.header.type = MessageType::INPUT;
            input.header.length = sizeof(Input);
            input.sequence = sequence;
            input.deltaX = deltaX;
            input.deltaY = deltaY;
            return input;
        }, validSequence(), validDirectionComponent(), validDirectionComponent());
    }
};

} // namespace rc

TEST_CASE("Property 13: Message Serialization Round-trip", "[property][protocol]") {
    
    SECTION("JoinRequest serialization round-trip preserves all data") {
        rc::check("JoinRequest round-trip", [](const JoinRequest& original) {
            RC_PRE(validateJoinRequest(original));
            
            // Serialize
            uint8_t buffer[sizeof(JoinRequest)];
            size_t written = serializeJoinRequest(original, buffer, sizeof(buffer));
            RC_ASSERT(written == sizeof(JoinRequest));
            
            // Deserialize
            JoinRequest deserialized;
            size_t read = deserializeJoinRequest(buffer, sizeof(buffer), deserialized);
            RC_ASSERT(read == sizeof(JoinRequest));
            
            // Verify all fields match
            RC_ASSERT(deserialized.header.type == original.header.type);
            RC_ASSERT(deserialized.header.length == original.header.length);
            RC_ASSERT(std::string(deserialized.playerName) == std::string(original.playerName));
        });
    }
    
    SECTION("JoinAccept serialization round-trip preserves all data") {
        rc::check("JoinAccept round-trip", [](const JoinAccept& original) {
            // Serialize
            uint8_t buffer[sizeof(JoinAccept)];
            size_t written = serializeJoinAccept(original, buffer, sizeof(buffer));
            RC_ASSERT(written == sizeof(JoinAccept));
            
            // Deserialize
            JoinAccept deserialized;
            size_t read = deserializeJoinAccept(buffer, sizeof(buffer), deserialized);
            RC_ASSERT(read == sizeof(JoinAccept));
            
            // Verify all fields match
            RC_ASSERT(deserialized.header.type == original.header.type);
            RC_ASSERT(deserialized.header.length == original.header.length);
            RC_ASSERT(deserialized.playerId == original.playerId);
            RC_ASSERT(deserialized.worldWidth == original.worldWidth);
            RC_ASSERT(deserialized.worldHeight == original.worldHeight);
        });
    }
    
    SECTION("Input serialization round-trip preserves all data") {
        rc::check("Input round-trip", [](const Input& original) {
            RC_PRE(validateInput(original));
            
            // Serialize
            uint8_t buffer[sizeof(Input)];
            size_t written = serializeInput(original, buffer, sizeof(buffer));
            RC_ASSERT(written == sizeof(Input));
            
            // Deserialize
            Input deserialized;
            size_t read = deserializeInput(buffer, sizeof(buffer), deserialized);
            RC_ASSERT(read == sizeof(Input));
            
            // Verify all fields match
            RC_ASSERT(deserialized.header.type == original.header.type);
            RC_ASSERT(deserialized.header.length == original.header.length);
            RC_ASSERT(deserialized.sequence == original.sequence);
            RC_ASSERT(std::abs(deserialized.deltaX - original.deltaX) < 1e-6f);
            RC_ASSERT(std::abs(deserialized.deltaY - original.deltaY) < 1e-6f);
        });
    }
    
    SECTION("EntityData serialization round-trip preserves all data") {
        rc::check("EntityData round-trip", [](const EntityData& original) {
            RC_PRE(validateEntityData(original));
            
            // Serialize
            uint8_t buffer[sizeof(EntityData)];
            size_t written = serializeEntityData(original, buffer, sizeof(buffer));
            RC_ASSERT(written == sizeof(EntityData));
            
            // Deserialize
            EntityData deserialized;
            size_t read = deserializeEntityData(buffer, sizeof(buffer), deserialized);
            RC_ASSERT(read == sizeof(EntityData));
            
            // Verify all fields match
            RC_ASSERT(deserialized.id == original.id);
            RC_ASSERT(deserialized.type == original.type);
            RC_ASSERT(std::abs(deserialized.x - original.x) < 1e-6f);
            RC_ASSERT(std::abs(deserialized.y - original.y) < 1e-6f);
            RC_ASSERT(std::abs(deserialized.radius - original.radius) < 1e-6f);
        });
    }
    
    SECTION("SnapshotDelta serialization round-trip preserves all data") {
        rc::check("SnapshotDelta round-trip", []() {
            // Generate test data
            uint32_t serverTick = *rc::gen::validServerTick();
            EntityData playerState = *rc::gen::arbitrary<EntityData>();
            
            // Generate reasonable counts for testing
            uint16_t addedCount = *rc::gen::inRange<uint16_t>(0, 5);
            uint16_t removedCount = *rc::gen::inRange<uint16_t>(0, 5);
            uint16_t updatedCount = *rc::gen::inRange<uint16_t>(0, 5);
            
            // Generate entity arrays
            std::vector<EntityData> addedEntities;
            for (uint16_t i = 0; i < addedCount; ++i) {
                addedEntities.push_back(*rc::gen::arbitrary<EntityData>());
            }
            
            std::vector<uint32_t> removedIds;
            for (uint16_t i = 0; i < removedCount; ++i) {
                removedIds.push_back(*rc::gen::validEntityId());
            }
            
            std::vector<EntityData> updatedEntities;
            for (uint16_t i = 0; i < updatedCount; ++i) {
                updatedEntities.push_back(*rc::gen::arbitrary<EntityData>());
            }
            
            // Create snapshot delta
            SnapshotDelta original = createSnapshotDelta(serverTick, playerState, 
                                                        addedCount, removedCount, updatedCount);
            
            // Serialize
            uint8_t buffer[4096]; // Large buffer for variable-length message
            size_t written = serializeSnapshotDelta(original, addedEntities, removedIds, 
                                                   updatedEntities, buffer, sizeof(buffer));
            RC_ASSERT(written > 0);
            RC_ASSERT(written >= sizeof(SnapshotDelta));
            
            // Verify header can be deserialized
            MessageHeader header;
            size_t headerBytes = deserializeHeader(buffer, written, header);
            RC_ASSERT(headerBytes > 0);
            RC_ASSERT(header.type == MessageType::SNAPSHOT_DELTA);
            RC_ASSERT(header.length == written);
            
            // Verify fixed fields can be extracted
            size_t offset = sizeof(MessageHeader);
            
            // Extract server tick
            uint32_t networkTick;
            std::memcpy(&networkTick, buffer + offset, sizeof(uint32_t));
            uint32_t deserializedTick = networkToHost32(networkTick);
            RC_ASSERT(deserializedTick == serverTick);
            offset += sizeof(uint32_t);
            
            // Extract player state
            EntityData deserializedPlayerState;
            size_t entityBytes = deserializeEntityData(buffer + offset, written - offset, deserializedPlayerState);
            RC_ASSERT(entityBytes > 0);
            RC_ASSERT(deserializedPlayerState.id == playerState.id);
            RC_ASSERT(deserializedPlayerState.type == playerState.type);
            RC_ASSERT(std::abs(deserializedPlayerState.x - playerState.x) < 1e-6f);
            RC_ASSERT(std::abs(deserializedPlayerState.y - playerState.y) < 1e-6f);
            RC_ASSERT(std::abs(deserializedPlayerState.radius - playerState.radius) < 1e-6f);
            offset += entityBytes;
            
            // Extract counts
            uint16_t networkAddedCount, networkRemovedCount, networkUpdatedCount;
            std::memcpy(&networkAddedCount, buffer + offset, sizeof(uint16_t));
            offset += sizeof(uint16_t);
            std::memcpy(&networkRemovedCount, buffer + offset, sizeof(uint16_t));
            offset += sizeof(uint16_t);
            std::memcpy(&networkUpdatedCount, buffer + offset, sizeof(uint16_t));
            offset += sizeof(uint16_t);
            
            RC_ASSERT(networkToHost16(networkAddedCount) == addedCount);
            RC_ASSERT(networkToHost16(networkRemovedCount) == removedCount);
            RC_ASSERT(networkToHost16(networkUpdatedCount) == updatedCount);
            
            // Verify added entities
            for (uint16_t i = 0; i < addedCount; ++i) {
                EntityData deserializedEntity;
                entityBytes = deserializeEntityData(buffer + offset, written - offset, deserializedEntity);
                RC_ASSERT(entityBytes > 0);
                RC_ASSERT(deserializedEntity.id == addedEntities[i].id);
                RC_ASSERT(deserializedEntity.type == addedEntities[i].type);
                RC_ASSERT(std::abs(deserializedEntity.x - addedEntities[i].x) < 1e-6f);
                RC_ASSERT(std::abs(deserializedEntity.y - addedEntities[i].y) < 1e-6f);
                RC_ASSERT(std::abs(deserializedEntity.radius - addedEntities[i].radius) < 1e-6f);
                offset += entityBytes;
            }
            
            // Verify removed IDs
            for (uint16_t i = 0; i < removedCount; ++i) {
                uint32_t networkId;
                std::memcpy(&networkId, buffer + offset, sizeof(uint32_t));
                uint32_t deserializedId = networkToHost32(networkId);
                RC_ASSERT(deserializedId == removedIds[i]);
                offset += sizeof(uint32_t);
            }
            
            // Verify updated entities
            for (uint16_t i = 0; i < updatedCount; ++i) {
                EntityData deserializedEntity;
                entityBytes = deserializeEntityData(buffer + offset, written - offset, deserializedEntity);
                RC_ASSERT(entityBytes > 0);
                RC_ASSERT(deserializedEntity.id == updatedEntities[i].id);
                RC_ASSERT(deserializedEntity.type == updatedEntities[i].type);
                RC_ASSERT(std::abs(deserializedEntity.x - updatedEntities[i].x) < 1e-6f);
                RC_ASSERT(std::abs(deserializedEntity.y - updatedEntities[i].y) < 1e-6f);
                RC_ASSERT(std::abs(deserializedEntity.radius - updatedEntities[i].radius) < 1e-6f);
                offset += entityBytes;
            }
            
            // Verify we consumed exactly the expected number of bytes
            RC_ASSERT(offset == written);
        });
    }
    
    SECTION("Endianness handling preserves data integrity") {
        rc::check("Endianness conversion round-trip", []() {
            // Test 16-bit values
            uint16_t original16 = *rc::gen::arbitrary<uint16_t>();
            uint16_t network16 = hostToNetwork16(original16);
            uint16_t restored16 = networkToHost16(network16);
            RC_ASSERT(restored16 == original16);
            
            // Test 32-bit values
            uint32_t original32 = *rc::gen::arbitrary<uint32_t>();
            uint32_t network32 = hostToNetwork32(original32);
            uint32_t restored32 = networkToHost32(network32);
            RC_ASSERT(restored32 == original32);
            
            // Test float values (excluding NaN and infinity)
            float originalFloat = *rc::gen::inRange(-1000000.0f, 1000000.0f);
            RC_PRE(std::isfinite(originalFloat));
            
            float networkFloat = hostToNetworkFloat(originalFloat);
            float restoredFloat = networkToHostFloat(networkFloat);
            RC_ASSERT(std::abs(restoredFloat - originalFloat) < 1e-6f);
        });
    }
    
    SECTION("Message header serialization is consistent") {
        rc::check("Message header consistency", []() {
            MessageType type = *rc::gen::element(MessageType::JOIN_REQUEST, MessageType::JOIN_ACCEPT, 
                                               MessageType::INPUT, MessageType::SNAPSHOT_DELTA);
            uint16_t length = *rc::gen::inRange<uint16_t>(sizeof(MessageHeader), MAX_MESSAGE_SIZE);
            
            MessageHeader original;
            original.type = type;
            original.length = length;
            
            // Serialize header
            uint8_t buffer[sizeof(MessageHeader)];
            size_t written = serializeHeader(original, buffer, sizeof(buffer));
            RC_ASSERT(written == sizeof(MessageHeader));
            
            // Deserialize header
            MessageHeader deserialized;
            size_t read = deserializeHeader(buffer, sizeof(buffer), deserialized);
            RC_ASSERT(read == sizeof(MessageHeader));
            
            // Verify fields match
            RC_ASSERT(deserialized.type == original.type);
            RC_ASSERT(deserialized.length == original.length);
        });
    }
    
    SECTION("Serialization handles edge case values correctly") {
        rc::check("Edge case values", []() {
            // Test with maximum values
            JoinAccept maxAccept = createJoinAccept(std::numeric_limits<uint32_t>::max(), 
                                                   std::numeric_limits<uint16_t>::max(),
                                                   std::numeric_limits<uint16_t>::max());
            
            uint8_t buffer[sizeof(JoinAccept)];
            size_t written = serializeJoinAccept(maxAccept, buffer, sizeof(buffer));
            RC_ASSERT(written == sizeof(JoinAccept));
            
            JoinAccept deserialized;
            size_t read = deserializeJoinAccept(buffer, sizeof(buffer), deserialized);
            RC_ASSERT(read == sizeof(JoinAccept));
            
            RC_ASSERT(deserialized.playerId == std::numeric_limits<uint32_t>::max());
            RC_ASSERT(deserialized.worldWidth == std::numeric_limits<uint16_t>::max());
            RC_ASSERT(deserialized.worldHeight == std::numeric_limits<uint16_t>::max());
        });
        
        rc::check("Zero values", []() {
            // Test with minimum/zero values
            JoinAccept zeroAccept = createJoinAccept(0, 0, 0);
            
            uint8_t buffer[sizeof(JoinAccept)];
            size_t written = serializeJoinAccept(zeroAccept, buffer, sizeof(buffer));
            RC_ASSERT(written == sizeof(JoinAccept));
            
            JoinAccept deserialized;
            size_t read = deserializeJoinAccept(buffer, sizeof(buffer), deserialized);
            RC_ASSERT(read == sizeof(JoinAccept));
            
            RC_ASSERT(deserialized.playerId == 0);
            RC_ASSERT(deserialized.worldWidth == 0);
            RC_ASSERT(deserialized.worldHeight == 0);
        });
    }
    
    SECTION("Serialization fails gracefully with invalid input") {
        rc::check("Invalid message rejection", []() {
            // Test invalid JoinRequest (no null terminator)
            JoinRequest invalidRequest = {};
            invalidRequest.header.type = MessageType::JOIN_REQUEST;
            invalidRequest.header.length = sizeof(JoinRequest);
            std::memset(invalidRequest.playerName, 'A', 32); // No null terminator
            
            uint8_t buffer[sizeof(JoinRequest)];
            size_t written = serializeJoinRequest(invalidRequest, buffer, sizeof(buffer));
            RC_ASSERT(written == 0); // Should fail validation
        });
        
        rc::check("Invalid Input rejection", []() {
            // Test invalid Input (NaN values)
            Input invalidInput = {};
            invalidInput.header.type = MessageType::INPUT;
            invalidInput.header.length = sizeof(Input);
            invalidInput.sequence = 1;
            invalidInput.deltaX = std::numeric_limits<float>::quiet_NaN();
            invalidInput.deltaY = 0.5f;
            
            uint8_t buffer[sizeof(Input)];
            size_t written = serializeInput(invalidInput, buffer, sizeof(buffer));
            RC_ASSERT(written == 0); // Should fail validation
        });
        
        rc::check("Invalid EntityData rejection", []() {
            // Test invalid EntityData (negative radius)
            EntityData invalidEntity = {};
            invalidEntity.id = 1;
            invalidEntity.type = EntityType::PLAYER;
            invalidEntity.x = 100.0f;
            invalidEntity.y = 200.0f;
            invalidEntity.radius = -5.0f; // Invalid
            
            uint8_t buffer[sizeof(EntityData)];
            size_t written = serializeEntityData(invalidEntity, buffer, sizeof(buffer));
            RC_ASSERT(written == 0); // Should fail validation
        });
    }
    
    SECTION("Buffer size validation prevents overflow") {
        rc::check("Buffer overflow protection", [](const JoinRequest& request) {
            RC_PRE(validateJoinRequest(request));
            
            // Try to serialize to a buffer that's too small
            uint8_t smallBuffer[10];
            size_t written = serializeJoinRequest(request, smallBuffer, sizeof(smallBuffer));
            RC_ASSERT(written == 0); // Should fail due to insufficient buffer size
        });
        
        rc::check("Deserialization buffer validation", []() {
            // Try to deserialize from a buffer that's too small
            uint8_t smallBuffer[10] = {0};
            JoinRequest request;
            size_t read = deserializeJoinRequest(smallBuffer, sizeof(smallBuffer), request);
            RC_ASSERT(read == 0); // Should fail due to insufficient buffer size
        });
    }
}