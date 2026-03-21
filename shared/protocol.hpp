/**
 * @file protocol.hpp
 * @brief Wire protocol definitions for client-server communication.
 *
 * Contains all binary message structures, serialization/deserialization,
 * and validation utilities for the agar-dove network protocol.
 *
 * EntityType is imported from shared/types.hpp (single source of truth).
 * Legacy aliases (Player, Pellet) are provided for backward compatibility.
 *
 * @note Server-side protocol internals are in src/network/protocol/protocol.hpp.
 *       This file defines the SHARED wire format used by both client and server.
 */

#pragma once

#include "types.hpp"  // agar::EntityType, agar::Vec2, agar::BoundingBox

#include <cstdint>
#include <cstring>
#include <vector>
#include <array>
#include <algorithm>
#include <type_traits>
#include <string>
#include <cmath>
#ifdef _WIN32
#include <stdlib.h>  // For _byteswap_ushort
#endif

// Ensure no padding in protocol structures
#ifdef _MSC_VER
#pragma pack(push, 1)
#endif

namespace agar {
namespace protocol {

// Protocol version for compatibility checking
static constexpr uint16_t PROTOCOL_VERSION = 1;

// Message size limits for validation
static constexpr size_t MIN_MESSAGE_SIZE = 3; // ProtocolHeader is 3 bytes
static constexpr size_t MAX_MESSAGE_SIZE = 65536;
static constexpr size_t MAX_PLAYER_NAME_LENGTH = 31; // 32 bytes with null terminator
static constexpr size_t MAX_ENTITIES_PER_MESSAGE = 1000;

// Message types for client-server communication
enum class MessageType : uint8_t {
    JoinRequest = 1,
    JoinAccept = 2,
    Input = 3,
    SnapshotDelta = 4
};

// Protocol header - matches server format
struct MessageHeader {
    MessageType type;
    uint16_t length;  // Total message length including header
#ifdef _MSC_VER
};
#else
} __attribute__((packed));
#endif

// EntityType is now imported from shared/types.hpp (canonical definition).
// Re-export into protocol namespace with PascalCase aliases for backward compat.
using EntityType = ::agar::EntityType;

// Legacy aliases — existing client code uses protocol::EntityType::Player/Pellet.
// These constexpr values map to the canonical UPPER_CASE enum.
namespace EntityTypeAlias {
    inline constexpr EntityType Player = EntityType::PLAYER;
    inline constexpr EntityType Pellet = EntityType::PELLET;
} // namespace EntityTypeAlias

// Basic entity data structure - MUST match server's EntityData (no mass field)
struct EntityData {
    uint32_t id;
    EntityType type;
    float x, y;
    float radius;

    EntityData() : id(0), type(EntityType::PELLET), x(0.0f), y(0.0f), radius(0.0f) {}

    EntityData(uint32_t id_, EntityType type_, float x_, float y_, float radius_)
        : id(id_), type(type_), x(x_), y(y_), radius(radius_) {}

    // Validation
    bool isValid() const {
        return id > 0 &&
               radius >= 0.0f &&
               std::abs(x) <= 100000.0f &&
               std::abs(y) <= 100000.0f &&
               !std::isnan(x) && !std::isnan(y) &&
               !std::isnan(radius);
    }
};

// Client -> Server: Request to join the game
struct JoinRequest {
    MessageHeader header;
    char playerName[32];

    JoinRequest() {
        header.type = MessageType::JoinRequest;
        header.length = sizeof(JoinRequest);
        std::memset(playerName, 0, sizeof(playerName));
        setPlayerName("Player");
    }

    explicit JoinRequest(const std::string& name) {
        header.type = MessageType::JoinRequest;
        header.length = sizeof(JoinRequest);
        std::memset(playerName, 0, sizeof(playerName));
        setPlayerName(name);
    }

    void setPlayerName(const std::string& name) {
        size_t copyLen = (std::min)(name.length(), MAX_PLAYER_NAME_LENGTH);
        std::strncpy(playerName, name.c_str(), copyLen);
        playerName[MAX_PLAYER_NAME_LENGTH] = '\0'; // Ensure null termination
    }

    std::string getPlayerName() const {
        return std::string(playerName);
    }

    // Get serialized size
    static constexpr size_t getSize() {
        return sizeof(JoinRequest);
    }

    // Validation
    bool isValid() const {
        return header.type == MessageType::JoinRequest &&
               header.length == sizeof(JoinRequest) &&
               playerName[31] == '\0'; // Ensure null termination
    }
#ifdef _MSC_VER
};
#else
} __attribute__((packed));
#endif

// Server -> Client: Accept join request
// MUST match server's format: header(3) + playerId(4) + worldWidth(2) + worldHeight(2) = 11 bytes
struct JoinAccept {
    MessageHeader header;
    uint32_t playerId;
    uint16_t worldWidth;
    uint16_t worldHeight;

    JoinAccept() : playerId(0), worldWidth(0), worldHeight(0) {
        header.type = MessageType::JoinAccept;
        header.length = sizeof(JoinAccept);
    }

    JoinAccept(uint32_t id, uint16_t width, uint16_t height)
        : playerId(id), worldWidth(width), worldHeight(height) {
        header.type = MessageType::JoinAccept;
        header.length = sizeof(JoinAccept);
    }

    // Get serialized size (must be 11 bytes to match server)
    static constexpr size_t getSize() {
        return 11; // 3 header + 4 playerId + 2 width + 2 height
    }

    // Validation
    bool isValid() const {
        return header.type == MessageType::JoinAccept &&
               playerId > 0 &&
               worldWidth > 0 &&
               worldHeight > 0;
    }
#ifdef _MSC_VER
};
#else
} __attribute__((packed));
#endif

// Client -> Server: Player input
struct InputMessage {
    MessageHeader header;
    uint32_t sequenceNumber;
    float directionX, directionY;

    InputMessage() : sequenceNumber(0),
                     directionX(0.0f), directionY(0.0f) {
        header.type = MessageType::Input;
        header.length = sizeof(InputMessage);
    }

    InputMessage(uint32_t seq, float dx, float dy)
        : sequenceNumber(seq), directionX(dx), directionY(dy) {
        header.type = MessageType::Input;
        header.length = sizeof(InputMessage);
    }

    // Get serialized size
    static constexpr size_t getSize() {
        return sizeof(InputMessage);
    }

    // Validation
    bool isValid() const {
        if (header.type != MessageType::Input) return false;

        // Check for NaN values
        if (std::isnan(directionX) || std::isnan(directionY)) return false;

        // Check direction vector magnitude (should be <= 1.0 for normalized vector)
        float magnitude = std::sqrt(directionX * directionX + directionY * directionY);
        return magnitude <= 1.01f; // Allow small floating-point error
    }

    // Normalize direction vector
    void normalize() {
        float magnitude = std::sqrt(directionX * directionX + directionY * directionY);
        if (magnitude > 0.0f) {
            directionX /= magnitude;
            directionY /= magnitude;
        }
    }
};

// Server -> Client: Game state update - MUST match server's SnapshotDelta format
struct SnapshotDelta {
    MessageHeader header;
    uint32_t serverTick;        // Server uses 32-bit tick
    EntityData playerState;     // Your player's state
    uint16_t addedCount;
    uint16_t removedCount;
    uint16_t updatedCount;

    // Variable-length data (client-side only, not serialized in fixed part)
    std::vector<EntityData> added;
    std::vector<uint32_t> removed;
    std::vector<EntityData> updated;

    SnapshotDelta() : serverTick(0), addedCount(0), removedCount(0), updatedCount(0) {
        header.type = MessageType::SnapshotDelta;
        header.length = 0;
    }

    // Calculate total serialized size
    size_t getSerializedSize() const {
        return sizeof(MessageHeader) + sizeof(uint32_t) + sizeof(EntityData) +
               3 * sizeof(uint16_t) +
               addedCount * sizeof(EntityData) +
               removedCount * sizeof(uint32_t) +
               updatedCount * sizeof(EntityData);
    }

    // Update counts from vectors
    void updateCounts() {
        addedCount = static_cast<uint16_t>((std::min)(added.size(), static_cast<size_t>(UINT16_MAX)));
        removedCount = static_cast<uint16_t>((std::min)(removed.size(), static_cast<size_t>(UINT16_MAX)));
        updatedCount = static_cast<uint16_t>((std::min)(updated.size(), static_cast<size_t>(UINT16_MAX)));
    }

    // Validation
    bool isValid() const {
        if (header.type != MessageType::SnapshotDelta) return false;

        // Check entity limits
        if (addedCount > MAX_ENTITIES_PER_MESSAGE ||
            removedCount > MAX_ENTITIES_PER_MESSAGE ||
            updatedCount > MAX_ENTITIES_PER_MESSAGE) {
            return false;
        }

        return true;
    }
};

// Network byte order utilities - portable implementation
inline uint16_t hostToNetwork16(uint16_t value) {
    // Manual byte swap for portability
    return static_cast<uint16_t>(((value & 0xFF) << 8) | ((value >> 8) & 0xFF));
}

inline uint16_t networkToHost16(uint16_t value) {
    // Same operation - swap bytes
    return static_cast<uint16_t>(((value & 0xFF) << 8) | ((value >> 8) & 0xFF));
}

// Fixed protocol sizes (must match server)
static constexpr size_t HEADER_SIZE = 3;           // 1 byte type + 2 bytes length
static constexpr size_t JOIN_REQUEST_SIZE = 35;    // 3 header + 32 playerName
static constexpr size_t JOIN_ACCEPT_SIZE = 11;     // 3 header + 4 playerId + 2 width + 2 height
static constexpr size_t INPUT_MESSAGE_SIZE = 15;   // 3 header + 4 seq + 4 dirX + 4 dirY

// Message validation utilities
class MessageValidator {
public:
    static bool validateMessageType(uint8_t type) {
        return type >= static_cast<uint8_t>(MessageType::JoinRequest) &&
               type <= static_cast<uint8_t>(MessageType::SnapshotDelta);
    }

    static bool validateMessageSize(size_t size, MessageType type) {
        if (size < MIN_MESSAGE_SIZE || size > MAX_MESSAGE_SIZE) {
            return false;
        }

        switch (type) {
            case MessageType::JoinRequest:
                return size == JOIN_REQUEST_SIZE;
            case MessageType::JoinAccept:
                return size == JOIN_ACCEPT_SIZE;
            case MessageType::Input:
                return size == INPUT_MESSAGE_SIZE;
            case MessageType::SnapshotDelta:
                // Variable size, check minimum for server format
                // Server sends: Header(3) + uint32_t tick(4) + EntityData(17, no mass) + counts(6) = 30 bytes min
                return size >= 30;
            default:
                return false;
        }
    }

    static bool validateEntityId(uint32_t id) {
        return id > 0 && id <= UINT32_MAX;
    }

    static bool validateCoordinate(float coord) {
        return !std::isnan(coord) && !std::isinf(coord) && std::abs(coord) <= 100000.0f;
    }
};

// Serialization utilities
class MessageSerializer {
public:
    // Specialized serialization for JoinRequest (with network byte order)
    static std::vector<uint8_t> serialize(const JoinRequest& message) {
        std::vector<uint8_t> buffer(JOIN_REQUEST_SIZE);
        size_t offset = 0;

        // Type (1 byte)
        buffer[offset++] = static_cast<uint8_t>(message.header.type);

        // Length in network byte order (2 bytes) - use fixed size
        uint16_t netLength = hostToNetwork16(static_cast<uint16_t>(JOIN_REQUEST_SIZE));
        std::memcpy(buffer.data() + offset, &netLength, sizeof(uint16_t));
        offset += sizeof(uint16_t);

        // Player name (32 bytes)
        std::memcpy(buffer.data() + offset, message.playerName, 32);

        return buffer;
    }

    // Specialized serialization for InputMessage (with network byte order)
    static std::vector<uint8_t> serialize(const InputMessage& message) {
        std::vector<uint8_t> buffer(INPUT_MESSAGE_SIZE);
        size_t offset = 0;

        // Type (1 byte)
        buffer[offset++] = static_cast<uint8_t>(message.header.type);

        // Length in network byte order (2 bytes) - use fixed size
        uint16_t netLength = hostToNetwork16(static_cast<uint16_t>(INPUT_MESSAGE_SIZE));
        std::memcpy(buffer.data() + offset, &netLength, sizeof(uint16_t));
        offset += sizeof(uint16_t);

        // Sequence number (4 bytes)
        std::memcpy(buffer.data() + offset, &message.sequenceNumber, sizeof(uint32_t));
        offset += sizeof(uint32_t);

        // Direction (8 bytes)
        std::memcpy(buffer.data() + offset, &message.directionX, sizeof(float));
        offset += sizeof(float);
        std::memcpy(buffer.data() + offset, &message.directionY, sizeof(float));

        return buffer;
    }

    // Generic serialization for other trivially copyable types
    template<typename T>
    static std::vector<uint8_t> serialize(const T& message) {
        static_assert(std::is_trivially_copyable_v<T>, "Message must be trivially copyable");

        std::vector<uint8_t> buffer(sizeof(T));
        std::memcpy(buffer.data(), &message, sizeof(T));
        return buffer;
    }
    
    // Deserialize message from byte buffer
    template<typename T>
    static bool deserialize(const std::vector<uint8_t>& buffer, T& message) {
        static_assert(std::is_trivially_copyable_v<T>, "Message must be trivially copyable");
        
        if (buffer.size() != sizeof(T)) {
            return false;
        }
        
        std::memcpy(&message, buffer.data(), sizeof(T));
        return true;
    }
    
    // Specialized deserialization for SnapshotDelta from server format
    // Server sends: Header(3) + serverTick(4) + playerState(17) + counts(6) + variable arrays
    static bool deserializeSnapshotDelta(const uint8_t* buffer, size_t bufferSize, SnapshotDelta& message) {
        // Minimum size: header + tick + playerState + counts
        constexpr size_t FIXED_SIZE = 3 + 4 + 17 + 6;  // 30 bytes
        if (bufferSize < FIXED_SIZE) {
            return false;
        }

        size_t offset = 0;

        // Deserialize header
        message.header.type = static_cast<MessageType>(buffer[offset++]);
        if (message.header.type != MessageType::SnapshotDelta) {
            return false;
        }

        uint16_t netLength;
        std::memcpy(&netLength, buffer + offset, sizeof(uint16_t));
        message.header.length = networkToHost16(netLength);
        offset += sizeof(uint16_t);

        // Deserialize serverTick (network byte order)
        uint32_t netTick;
        std::memcpy(&netTick, buffer + offset, sizeof(uint32_t));
        message.serverTick = networkToHost16(static_cast<uint16_t>(netTick >> 16)) << 16 |
                             networkToHost16(static_cast<uint16_t>(netTick & 0xFFFF));
        // Actually use proper 32-bit conversion
        message.serverTick = ((netTick & 0xFF) << 24) | (((netTick >> 8) & 0xFF) << 16) |
                             (((netTick >> 16) & 0xFF) << 8) | ((netTick >> 24) & 0xFF);
        offset += sizeof(uint32_t);

        // Deserialize playerState (EntityData: 17 bytes)
        uint32_t netId;
        std::memcpy(&netId, buffer + offset, sizeof(uint32_t));
        message.playerState.id = ((netId & 0xFF) << 24) | (((netId >> 8) & 0xFF) << 16) |
                                  (((netId >> 16) & 0xFF) << 8) | ((netId >> 24) & 0xFF);
        offset += sizeof(uint32_t);

        message.playerState.type = static_cast<EntityType>(buffer[offset++]);

        // Deserialize floats (network byte order)
        auto deserializeFloat = [](const uint8_t* buf) -> float {
            uint32_t netVal;
            std::memcpy(&netVal, buf, sizeof(uint32_t));
            uint32_t hostVal = ((netVal & 0xFF) << 24) | (((netVal >> 8) & 0xFF) << 16) |
                               (((netVal >> 16) & 0xFF) << 8) | ((netVal >> 24) & 0xFF);
            float result;
            std::memcpy(&result, &hostVal, sizeof(float));
            return result;
        };

        message.playerState.x = deserializeFloat(buffer + offset);
        offset += sizeof(float);
        message.playerState.y = deserializeFloat(buffer + offset);
        offset += sizeof(float);
        message.playerState.radius = deserializeFloat(buffer + offset);
        offset += sizeof(float);

        // Deserialize counts (network byte order)
        uint16_t netAdded, netRemoved, netUpdated;
        std::memcpy(&netAdded, buffer + offset, sizeof(uint16_t));
        message.addedCount = networkToHost16(netAdded);
        offset += sizeof(uint16_t);

        std::memcpy(&netRemoved, buffer + offset, sizeof(uint16_t));
        message.removedCount = networkToHost16(netRemoved);
        offset += sizeof(uint16_t);

        std::memcpy(&netUpdated, buffer + offset, sizeof(uint16_t));
        message.updatedCount = networkToHost16(netUpdated);
        offset += sizeof(uint16_t);

        // Validate counts
        if (message.addedCount > MAX_ENTITIES_PER_MESSAGE ||
            message.removedCount > MAX_ENTITIES_PER_MESSAGE ||
            message.updatedCount > MAX_ENTITIES_PER_MESSAGE) {
            return false;
        }

        // Calculate expected size
        size_t expectedSize = FIXED_SIZE +
                              message.addedCount * 17 +      // EntityData = 17 bytes
                              message.removedCount * 4 +     // uint32_t = 4 bytes
                              message.updatedCount * 17;     // EntityData = 17 bytes

        if (bufferSize < expectedSize) {
            return false;
        }

        // Deserialize added entities
        message.added.resize(message.addedCount);
        for (uint16_t i = 0; i < message.addedCount; ++i) {
            uint32_t entId;
            std::memcpy(&entId, buffer + offset, sizeof(uint32_t));
            message.added[i].id = ((entId & 0xFF) << 24) | (((entId >> 8) & 0xFF) << 16) |
                                   (((entId >> 16) & 0xFF) << 8) | ((entId >> 24) & 0xFF);
            offset += sizeof(uint32_t);

            message.added[i].type = static_cast<EntityType>(buffer[offset++]);
            message.added[i].x = deserializeFloat(buffer + offset);
            offset += sizeof(float);
            message.added[i].y = deserializeFloat(buffer + offset);
            offset += sizeof(float);
            message.added[i].radius = deserializeFloat(buffer + offset);
            offset += sizeof(float);
        }

        // Deserialize removed IDs
        message.removed.resize(message.removedCount);
        for (uint16_t i = 0; i < message.removedCount; ++i) {
            uint32_t remId;
            std::memcpy(&remId, buffer + offset, sizeof(uint32_t));
            message.removed[i] = ((remId & 0xFF) << 24) | (((remId >> 8) & 0xFF) << 16) |
                                  (((remId >> 16) & 0xFF) << 8) | ((remId >> 24) & 0xFF);
            offset += sizeof(uint32_t);
        }

        // Deserialize updated entities
        message.updated.resize(message.updatedCount);
        for (uint16_t i = 0; i < message.updatedCount; ++i) {
            uint32_t entId;
            std::memcpy(&entId, buffer + offset, sizeof(uint32_t));
            message.updated[i].id = ((entId & 0xFF) << 24) | (((entId >> 8) & 0xFF) << 16) |
                                     (((entId >> 16) & 0xFF) << 8) | ((entId >> 24) & 0xFF);
            offset += sizeof(uint32_t);

            message.updated[i].type = static_cast<EntityType>(buffer[offset++]);
            message.updated[i].x = deserializeFloat(buffer + offset);
            offset += sizeof(float);
            message.updated[i].y = deserializeFloat(buffer + offset);
            offset += sizeof(float);
            message.updated[i].radius = deserializeFloat(buffer + offset);
            offset += sizeof(float);
        }

        return true;
    }
};

} // namespace protocol
} // namespace agar

#ifdef _MSC_VER
#pragma pack(pop)
#endif