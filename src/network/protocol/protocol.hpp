/**
 * @file protocol.hpp
 * @brief Server-side binary protocol: message structures, serialization, validation.
 *
 * This file contains server-side protocol definitions used by the network layer.
 * Fundamental types (Vec2, EntityType, BoundingBox) come from shared/types.hpp
 * via the include chain. Entity classes come from core/entities/entity.hpp.
 *
 * The SHARED wire format (used by both client and server) is in shared/protocol.hpp.
 * This file extends it with server-specific validation and serialization utilities.
 */

#pragma once

#include "shared/types.hpp"
#include "core/entities/entity.hpp"
#include <cstdint>
#include <vector>
#include <cstring>
#include <algorithm>
#include <limits>
#include <type_traits>
#include <iostream> // For debug logging

namespace agar {

// Protocol constants
constexpr uint16_t PROTOCOL_VERSION = 1;
constexpr uint16_t MAX_MESSAGE_SIZE = 65535;
constexpr uint16_t MAX_PLAYER_NAME_LENGTH = 31; // 32 bytes including null terminator
constexpr uint16_t MAX_ENTITIES_PER_MESSAGE = 1000;

/**
 * @brief Message type enumeration for protocol identification
 */
enum class ProtocolMessageType : uint8_t {
    JOIN_REQUEST = 1,
    JOIN_ACCEPT = 2,
    INPUT = 3,
    SNAPSHOT_DELTA = 4
};


// Cross-platform packed struct support
#ifdef _MSC_VER
#pragma pack(push, 1)
#endif

/**
 * @brief Common message header for all protocol messages
 *
 * All messages start with this header to identify type and size.
 */
struct ProtocolHeader {
    ProtocolMessageType type;
    uint16_t length; // Total message length including header
#ifndef _MSC_VER
} __attribute__((packed));
#else
};
#endif


/**
 * @brief Client join request message
 * 
 * Sent by clients when connecting to request joining the game.
 * Contains player name for identification.
 */
struct JoinRequest {
    ProtocolHeader header;
    char playerName[32]; // Null-terminated player name
#ifndef _MSC_VER
} __attribute__((packed));
#else
};
#endif

/**
 * @brief Server join acceptance response
 * 
 * Sent by server in response to successful join request.
 * Provides client with their assigned player ID and world dimensions.
 */
struct JoinAccept {
    ProtocolHeader header;
    uint32_t playerId;     // Assigned unique player ID
    uint16_t worldWidth;   // World width in units
    uint16_t worldHeight;  // World height in units
#ifndef _MSC_VER
} __attribute__((packed));
#else
};
#endif

/**
 * @brief Client input message for player movement
 * 
 * Sent by clients to communicate movement intentions.
 * Contains sequence number for ordering and normalized direction vector.
 */
struct Input {
    ProtocolHeader header;
    uint32_t sequence;  // Input sequence number for ordering
    float deltaX;       // Normalized X direction (-1.0 to 1.0)
    float deltaY;       // Normalized Y direction (-1.0 to 1.0)
#ifndef _MSC_VER
} __attribute__((packed));
#else
};
#endif

/**
 * @brief Entity data for network transmission
 * 
 * Compact representation of entity state for network messages.
 * Used in snapshot delta messages to communicate entity information.
 */
struct EntityData {
    uint32_t id;        // Unique entity identifier
    EntityType type;    // Entity type (player/pellet)
    float x, y;         // Position coordinates
    float radius;       // Entity radius for collision detection
#ifndef _MSC_VER
} __attribute__((packed));
#else
};
#endif

/**
 * @brief Server snapshot delta message
 * 
 * Sent by server to communicate game state changes to clients.
 * Uses delta compression to only send changes since last update.
 * Variable-length message with entity arrays following the header.
 */
struct SnapshotDelta {
    ProtocolHeader header;
    uint32_t serverTick;        // Server tick number for synchronization
    EntityData playerState;     // Current player's complete state
    uint16_t addedCount;        // Number of entities added to AOI
    uint16_t removedCount;      // Number of entities removed from AOI
    uint16_t updatedCount;      // Number of entities updated in AOI
    
    // Variable-length data follows:
    // EntityData added[addedCount]      - New entities in AOI
    // uint32_t removedIds[removedCount] - IDs of entities removed from AOI
    // EntityData updated[updatedCount]  - Updated entities in AOI
#ifndef _MSC_VER
} __attribute__((packed));
#else
};
#endif

#ifdef _MSC_VER
#pragma pack(pop)
#endif

// Endianness handling utilities

/**
 * @brief Convert 16-bit value to network byte order (big-endian)
 * @param value Host byte order value
 * @return Network byte order value
 */
inline uint16_t hostToNetwork16(uint16_t value) {
    return ((value & 0xFF) << 8) | ((value >> 8) & 0xFF);
}

/**
 * @brief Convert 32-bit value to network byte order (big-endian)
 * @param value Host byte order value
 * @return Network byte order value
 */
inline uint32_t hostToNetwork32(uint32_t value) {
    return ((value & 0xFF) << 24) | 
           (((value >> 8) & 0xFF) << 16) | 
           (((value >> 16) & 0xFF) << 8) | 
           ((value >> 24) & 0xFF);
}

/**
 * @brief Convert float to network byte order
 * @param value Host byte order float
 * @return Network byte order float
 */
inline float hostToNetworkFloat(float value) {
    static_assert(sizeof(float) == sizeof(uint32_t), "Float must be 32-bit");
    uint32_t intValue;
    std::memcpy(&intValue, &value, sizeof(uint32_t));
    intValue = hostToNetwork32(intValue);
    float result;
    std::memcpy(&result, &intValue, sizeof(float));
    return result;
}

/**
 * @brief Convert 16-bit value from network byte order to host
 * @param value Network byte order value
 * @return Host byte order value
 */
inline uint16_t networkToHost16(uint16_t value) {
    return hostToNetwork16(value); // Same operation for 16-bit
}

/**
 * @brief Convert 32-bit value from network byte order to host
 * @param value Network byte order value
 * @return Host byte order value
 */
inline uint32_t networkToHost32(uint32_t value) {
    return hostToNetwork32(value); // Same operation for 32-bit
}

/**
 * @brief Convert float from network byte order to host
 * @param value Network byte order float
 * @return Host byte order float
 */
inline float networkToHostFloat(float value) {
    return hostToNetworkFloat(value); // Same operation for float
}

// Input validation and sanitization functions

/**
 * @brief Validate floating-point value for NaN and infinity
 * @param value Floating-point value to validate
 * @return true if value is finite and valid
 */
inline bool validateFloatValue(float value) {
    return std::isfinite(value) && !std::isnan(value);
}

/**
 * @brief Sanitize floating-point value by replacing invalid values with default
 * @param value Value to sanitize
 * @param defaultValue Default value to use if input is invalid
 * @return Sanitized value
 */
inline float sanitizeFloatValue(float value, float defaultValue = 0.0f) {
    if (!validateFloatValue(value)) {
        return defaultValue;
    }
    return value;
}

/**
 * @brief Validate and clamp floating-point value to specified range
 * @param value Value to validate and clamp
 * @param minValue Minimum allowed value
 * @param maxValue Maximum allowed value
 * @return Clamped value, or NaN if input was invalid
 */
inline float validateAndClampFloat(float value, float minValue, float maxValue) {
    if (!validateFloatValue(value)) {
        return std::numeric_limits<float>::quiet_NaN();
    }
    return std::clamp(value, minValue, maxValue);
}

/**
 * @brief Validate vector components for NaN and infinity
 * @param vec Vector to validate
 * @return true if all components are finite and valid
 */
inline bool validateVector(const Vec2& vec) {
    return validateFloatValue(vec.x) && validateFloatValue(vec.y);
}

/**
 * @brief Sanitize vector by replacing invalid components with zero
 * @param vec Vector to sanitize
 * @return Sanitized vector with valid components
 */
inline Vec2 sanitizeVector(const Vec2& vec) {
    return Vec2(
        sanitizeFloatValue(vec.x, 0.0f),
        sanitizeFloatValue(vec.y, 0.0f)
    );
}

/**
 * @brief Validate and normalize movement vector with range checking
 * @param vec Input vector to validate and normalize
 * @param maxMagnitude Maximum allowed magnitude before normalization
 * @return Normalized vector, or zero vector if input was invalid
 */
inline Vec2 validateAndNormalizeMovement(const Vec2& vec, float maxMagnitude = 1.0f) {
    // First validate components
    if (!validateVector(vec)) {
        return Vec2(0.0f, 0.0f);
    }
    
    // Check if magnitude is reasonable
    float magnitude = vec.length();
    if (!validateFloatValue(magnitude) || magnitude > maxMagnitude * 1000.0f) {
        return Vec2(0.0f, 0.0f);
    }
    
    // Normalize if magnitude is greater than max allowed
    if (magnitude > maxMagnitude) {
        return vec.normalized();
    }
    
    return vec;
}

/**
 * @brief Validate position coordinates within world bounds
 * @param position Position to validate
 * @param worldMin Minimum world coordinates
 * @param worldMax Maximum world coordinates
 * @return true if position is valid and within bounds
 */
inline bool validatePosition(const Vec2& position, const Vec2& worldMin, const Vec2& worldMax) {
    if (!validateVector(position)) {
        return false;
    }
    
    return position.x >= worldMin.x && position.x <= worldMax.x &&
           position.y >= worldMin.y && position.y <= worldMax.y;
}

/**
 * @brief Sanitize position by clamping to world bounds
 * @param position Position to sanitize
 * @param worldMin Minimum world coordinates
 * @param worldMax Maximum world coordinates
 * @return Sanitized position within world bounds
 */
inline Vec2 sanitizePosition(const Vec2& position, const Vec2& worldMin, const Vec2& worldMax) {
    Vec2 sanitized = sanitizeVector(position);
    return sanitized.clamped(worldMin, worldMax);
}

/**
 * @brief Validate radius value
 * @param radius Radius to validate
 * @param minRadius Minimum allowed radius
 * @param maxRadius Maximum allowed radius
 * @return true if radius is valid and within bounds
 */
inline bool validateRadius(float radius, float minRadius = 0.1f, float maxRadius = 1000.0f) {
    return validateFloatValue(radius) && radius >= minRadius && radius <= maxRadius;
}

/**
 * @brief Sanitize radius by clamping to valid range
 * @param radius Radius to sanitize
 * @param minRadius Minimum allowed radius
 * @param maxRadius Maximum allowed radius
 * @param defaultRadius Default radius if input is invalid
 * @return Sanitized radius within valid range
 */
inline float sanitizeRadius(float radius, float minRadius = 0.1f, float maxRadius = 1000.0f, float defaultRadius = 1.0f) {
    if (!validateFloatValue(radius)) {
        return defaultRadius;
    }
    return std::clamp(radius, minRadius, maxRadius);
}

/**
 * @brief Validate string for null termination and content
 * @param str String buffer to validate
 * @param maxLength Maximum length including null terminator
 * @return true if string is properly null-terminated and has content
 */
inline bool validateString(const char* str, size_t maxLength) {
    if (!str) {
        return false;
    }
    
    bool hasNullTerminator = false;
    bool hasContent = false;
    
    for (size_t i = 0; i < maxLength; ++i) {
        if (str[i] == '\0') {
            hasNullTerminator = true;
            break;
        }
        if (str[i] != ' ' && str[i] != '\t' && str[i] != '\n' && str[i] != '\r') {
            hasContent = true;
        }
    }
    
    return hasNullTerminator && hasContent;
}

/**
 * @brief Validate sequence number for reasonable range
 * @param sequence Sequence number to validate
 * @return true if sequence number is within reasonable range
 */
inline bool validateSequenceNumber(uint32_t sequence) {
    // Allow full uint32_t range, but check for wraparound issues
    // This is mainly to catch obviously invalid values
    return true; // All uint32_t values are valid for sequence numbers
}

/**
 * @brief Validate entity ID for non-zero value
 * @param entityId Entity ID to validate
 * @return true if entity ID is valid (non-zero)
 */
inline bool validateEntityId(uint32_t entityId) {
    return entityId != 0; // Zero is reserved as invalid ID
}

/**
 * @brief Validate world dimensions
 * @param width World width
 * @param height World height
 * @return true if dimensions are valid
 */
inline bool validateWorldDimensions(uint16_t width, uint16_t height) {
    constexpr uint16_t MIN_WORLD_SIZE = 100;
    constexpr uint16_t MAX_WORLD_SIZE = 32000;
    
    return width >= MIN_WORLD_SIZE && width <= MAX_WORLD_SIZE &&
           height >= MIN_WORLD_SIZE && height <= MAX_WORLD_SIZE;
}

/**
 * @brief Validate tick number for reasonable range
 * @param tick Server tick number
 * @return true if tick number is valid
 */
inline bool validateTickNumber(uint32_t tick) {
    // Allow full uint32_t range for tick numbers
    return true;
}

/**
 * @brief Validate entity count for message limits
 * @param count Number of entities
 * @return true if count is within message limits
 */
inline bool validateEntityCount(uint16_t count) {
    return count <= MAX_ENTITIES_PER_MESSAGE;
}

// Message validation functions

/**
 * @brief Validate message header
 * @param header Message header to validate
 * @param expectedType Expected message type (optional)
 * @return true if header is valid
 */
inline bool validateMessageHeader(const ProtocolHeader& header,
                                 ProtocolMessageType expectedType = static_cast<ProtocolMessageType>(0)) {
    // Check message type is valid
    if (static_cast<uint8_t>(header.type) < 1 ||
        static_cast<uint8_t>(header.type) > 4) {
        return false;
    }

    // Check expected type if specified
    if (expectedType != static_cast<ProtocolMessageType>(0) &&
        header.type != expectedType) {
        return false;
    }

    // Check message length is reasonable
    if (header.length < sizeof(ProtocolHeader) ||
        header.length > MAX_MESSAGE_SIZE) {
        return false;
    }

    return true;
}

/**
 * @brief Validate input message data with comprehensive checks
 * @param input Input message to validate
 * @return true if input data is valid
 */
inline bool validateInput(const Input& input) {
    // Validate header
    if (!validateMessageHeader(input.header, ProtocolMessageType::INPUT)) {
        return false;
    }
    
    // Check message size
    if (input.header.length != sizeof(Input)) {
        return false;
    }
    
    // Validate sequence number
    if (!validateSequenceNumber(input.sequence)) {
        return false;
    }
    
    // Validate direction vector components for NaN/infinity
    if (!validateFloatValue(input.deltaX) || !validateFloatValue(input.deltaY)) {
        return false;
    }
    
    // Check direction vector is within reasonable range
    if (std::abs(input.deltaX) > 1.0f || std::abs(input.deltaY) > 1.0f) {
        return false;
    }
    
    // Additional validation: check for extremely small values that might cause issues
    Vec2 direction(input.deltaX, input.deltaY);
    float magnitude = direction.length();
    if (validateFloatValue(magnitude) && magnitude > 0.0f && magnitude < 1e-6f) {
        // Very small non-zero vectors might indicate precision issues
        return false;
    }
    
    return true;
}

/**
 * @brief Validate join request message with comprehensive checks
 * @param request Join request to validate
 * @return true if request is valid
 */
inline bool validateJoinRequest(const JoinRequest& request) {
    // Validate header
    if (!validateMessageHeader(request.header, ProtocolMessageType::JOIN_REQUEST)) {
        return false;
    }
    
    // Check message size
    if (request.header.length != sizeof(JoinRequest)) {
        return false;
    }
    
    // Validate player name using comprehensive string validation
    if (!validateString(request.playerName, 32)) {
        return false;
    }
    
    return true;
}

/**
 * @brief Validate entity data with comprehensive checks
 * @param entity Entity data to validate
 * @param worldMin Minimum world coordinates (optional)
 * @param worldMax Maximum world coordinates (optional)
 * @return true if entity data is valid
 */
inline bool validateEntityData(const EntityData& entity, 
                              const Vec2& worldMin = Vec2(-50000.0f, -50000.0f),
                              const Vec2& worldMax = Vec2(50000.0f, 50000.0f)) {
    // Validate entity ID
    if (!validateEntityId(entity.id)) {
        return false;
    }
    
    // Check entity type is valid
    if (entity.type != EntityType::PLAYER && entity.type != EntityType::PELLET) {
        return false;
    }
    
    // Validate position coordinates
    Vec2 position(entity.x, entity.y);
    if (!validateVector(position)) {
        return false;
    }
    
    // Check position is within reasonable world bounds
    if (!validatePosition(position, worldMin, worldMax)) {
        return false;
    }
    
    // Validate radius with type-specific constraints
    float minRadius = (entity.type == EntityType::PELLET) ? 0.5f : 1.0f;
    float maxRadius = (entity.type == EntityType::PELLET) ? 10.0f : 1000.0f;
    
    if (!validateRadius(entity.radius, minRadius, maxRadius)) {
        return false;
    }
    
    return true;
}

/**
 * @brief Validate join accept message with comprehensive checks
 * @param accept Join accept message to validate
 * @return true if message is valid
 */
inline bool validateJoinAccept(const JoinAccept& accept) {
    // Validate header
    if (!validateMessageHeader(accept.header, ProtocolMessageType::JOIN_ACCEPT)) {
        return false;
    }
    
    // Check message size
    if (accept.header.length != sizeof(JoinAccept)) {
        return false;
    }
    
    // Validate player ID
    if (!validateEntityId(accept.playerId)) {
        return false;
    }
    
    // Validate world dimensions
    if (!validateWorldDimensions(accept.worldWidth, accept.worldHeight)) {
        return false;
    }
    
    return true;
}

/**
 * @brief Validate snapshot delta message with comprehensive checks
 * @param delta Snapshot delta message to validate
 * @return true if message header and counts are valid
 */
inline bool validateSnapshotDelta(const SnapshotDelta& delta) {
    // Validate header
    if (!validateMessageHeader(delta.header, ProtocolMessageType::SNAPSHOT_DELTA)) {
        return false;
    }
    
    // Validate tick number
    if (!validateTickNumber(delta.serverTick)) {
        return false;
    }
    
    // Validate player state
    if (!validateEntityData(delta.playerState)) {
        return false;
    }
    
    // Validate entity counts
    if (!validateEntityCount(delta.addedCount) ||
        !validateEntityCount(delta.removedCount) ||
        !validateEntityCount(delta.updatedCount)) {
        return false;
    }
    
    // Calculate expected message size
    size_t expectedSize = sizeof(SnapshotDelta) + 
                         (delta.addedCount * sizeof(EntityData)) +
                         (delta.removedCount * sizeof(uint32_t)) +
                         (delta.updatedCount * sizeof(EntityData));
    
    if (expectedSize > MAX_MESSAGE_SIZE || delta.header.length != expectedSize) {
        return false;
    }
    
    return true;
}

/**
 * @brief Sanitize input message by normalizing and validating direction vector
 * @param input Input message to sanitize (modified in place)
 * @return true if sanitization was successful
 */
inline bool sanitizeInput(Input& input) {
    // Validate basic structure first
    if (!validateMessageHeader(input.header, ProtocolMessageType::INPUT) ||
        input.header.length != sizeof(Input)) {
        return false;
    }
    
    // Sanitize direction vector
    Vec2 direction(input.deltaX, input.deltaY);
    Vec2 sanitized = validateAndNormalizeMovement(direction, 1.0f);
    
    input.deltaX = sanitized.x;
    input.deltaY = sanitized.y;
    
    return true;
}

/**
 * @brief Sanitize entity data by clamping values to valid ranges
 * @param entity Entity data to sanitize (modified in place)
 * @param worldMin Minimum world coordinates
 * @param worldMax Maximum world coordinates
 * @return true if sanitization was successful
 */
inline bool sanitizeEntityData(EntityData& entity, 
                              const Vec2& worldMin = Vec2(-50000.0f, -50000.0f),
                              const Vec2& worldMax = Vec2(50000.0f, 50000.0f)) {
    // Validate entity ID (cannot be sanitized if invalid)
    if (!validateEntityId(entity.id)) {
        return false;
    }
    
    // Validate entity type (cannot be sanitized if invalid)
    if (entity.type != EntityType::PLAYER && entity.type != EntityType::PELLET) {
        return false;
    }
    
    // Sanitize position
    Vec2 position(entity.x, entity.y);
    Vec2 sanitizedPos = sanitizePosition(position, worldMin, worldMax);
    entity.x = sanitizedPos.x;
    entity.y = sanitizedPos.y;
    
    // Sanitize radius based on entity type
    float minRadius = (entity.type == EntityType::PELLET) ? 0.5f : 1.0f;
    float maxRadius = (entity.type == EntityType::PELLET) ? 10.0f : 1000.0f;
    float defaultRadius = (entity.type == EntityType::PELLET) ? 3.0f : 10.0f;
    
    entity.radius = sanitizeRadius(entity.radius, minRadius, maxRadius, defaultRadius);
    
    return true;
}

/**
 * @brief Rate limiting validation helper
 * @param lastMessageTime Time of last message from this client
 * @param currentTime Current time
 * @param minInterval Minimum interval between messages in milliseconds
 * @return true if message is not rate limited
 */
inline bool validateRateLimit(uint64_t lastMessageTime, uint64_t currentTime, uint64_t minInterval = 16) {
    if (currentTime < lastMessageTime) {
        // Clock went backwards, allow message but log warning
        return true;
    }
    
    return (currentTime - lastMessageTime) >= minInterval;
}

/**
 * @brief Validate message size against buffer capacity
 * @param messageSize Size of message to validate
 * @param bufferSize Available buffer size
 * @return true if message fits in buffer
 */
inline bool validateMessageSize(size_t messageSize, size_t bufferSize) {
    return messageSize > 0 && messageSize <= bufferSize && messageSize <= MAX_MESSAGE_SIZE;
}

// Message serialization functions

/**
 * @brief Serialize message header to network format
 * @param header Header to serialize
 * @param buffer Output buffer
 * @param bufferSize Size of output buffer
 * @return Number of bytes written, or 0 on error
 */
inline size_t serializeHeader(const ProtocolHeader& header, uint8_t* buffer, size_t bufferSize) {
    if (bufferSize < sizeof(ProtocolHeader)) {
        return 0;
    }

    buffer[0] = static_cast<uint8_t>(header.type);
    uint16_t networkLength = hostToNetwork16(header.length);
    std::memcpy(buffer + 1, &networkLength, sizeof(uint16_t));

    return sizeof(ProtocolHeader);
}

/**
 * @brief Serialize join request message
 * @param request Join request to serialize
 * @param buffer Output buffer
 * @param bufferSize Size of output buffer
 * @return Number of bytes written, or 0 on error
 */
inline size_t serializeJoinRequest(const JoinRequest& request, uint8_t* buffer, size_t bufferSize) {
    if (bufferSize < sizeof(JoinRequest) || !validateJoinRequest(request)) {
        return 0;
    }
    
    // Serialize header
    size_t offset = serializeHeader(request.header, buffer, bufferSize);
    if (offset == 0) {
        return 0;
    }
    
    // Copy player name
    std::memcpy(buffer + offset, request.playerName, 32);
    
    return sizeof(JoinRequest);
}

/**
 * @brief Serialize join accept message
 * @param accept Join accept to serialize
 * @param buffer Output buffer
 * @param bufferSize Size of output buffer
 * @return Number of bytes written, or 0 on error
 */
inline size_t serializeJoinAccept(const JoinAccept& accept, uint8_t* buffer, size_t bufferSize) {
    if (bufferSize < sizeof(JoinAccept)) {
        return 0;
    }
    
    // Serialize header
    size_t offset = serializeHeader(accept.header, buffer, bufferSize);
    if (offset == 0) {
        return 0;
    }
    
    // Serialize fields in network byte order
    uint32_t networkPlayerId = hostToNetwork32(accept.playerId);
    uint16_t networkWidth = hostToNetwork16(accept.worldWidth);
    uint16_t networkHeight = hostToNetwork16(accept.worldHeight);
    
    std::memcpy(buffer + offset, &networkPlayerId, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    std::memcpy(buffer + offset, &networkWidth, sizeof(uint16_t));
    offset += sizeof(uint16_t);
    std::memcpy(buffer + offset, &networkHeight, sizeof(uint16_t));
    
    return sizeof(JoinAccept);
}

/**
 * @brief Serialize input message
 * @param input Input to serialize
 * @param buffer Output buffer
 * @param bufferSize Size of output buffer
 * @return Number of bytes written, or 0 on error
 */
inline size_t serializeInput(const Input& input, uint8_t* buffer, size_t bufferSize) {
    if (bufferSize < sizeof(Input) || !validateInput(input)) {
        return 0;
    }
    
    // Serialize header
    size_t offset = serializeHeader(input.header, buffer, bufferSize);
    if (offset == 0) {
        return 0;
    }
    
    // Serialize fields in network byte order
    uint32_t networkSequence = hostToNetwork32(input.sequence);
    float networkDeltaX = hostToNetworkFloat(input.deltaX);
    float networkDeltaY = hostToNetworkFloat(input.deltaY);
    
    std::memcpy(buffer + offset, &networkSequence, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    std::memcpy(buffer + offset, &networkDeltaX, sizeof(float));
    offset += sizeof(float);
    std::memcpy(buffer + offset, &networkDeltaY, sizeof(float));
    
    return sizeof(Input);
}

/**
 * @brief Serialize entity data
 * @param entity Entity to serialize
 * @param buffer Output buffer
 * @param bufferSize Size of output buffer
 * @return Number of bytes written, or 0 on error
 */
inline size_t serializeEntityData(const EntityData& entity, uint8_t* buffer, size_t bufferSize) {
    if (bufferSize < sizeof(EntityData)) {
        std::cerr << "[DEBUG ENTITY] Buffer too small: " << bufferSize << " < " << sizeof(EntityData) << std::endl;
        return 0;
    }
    if (!validateEntityData(entity)) {
        std::cerr << "[DEBUG ENTITY] Validation failed: id=" << entity.id
                  << " type=" << (int)entity.type
                  << " pos=(" << entity.x << "," << entity.y << ")"
                  << " radius=" << entity.radius << std::endl;
        return 0;
    }
    
    size_t offset = 0;
    
    // Serialize fields in network byte order
    uint32_t networkId = hostToNetwork32(entity.id);
    uint8_t networkType = static_cast<uint8_t>(entity.type);
    float networkX = hostToNetworkFloat(entity.x);
    float networkY = hostToNetworkFloat(entity.y);
    float networkRadius = hostToNetworkFloat(entity.radius);
    
    std::memcpy(buffer + offset, &networkId, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    std::memcpy(buffer + offset, &networkType, sizeof(uint8_t));
    offset += sizeof(uint8_t);
    std::memcpy(buffer + offset, &networkX, sizeof(float));
    offset += sizeof(float);
    std::memcpy(buffer + offset, &networkY, sizeof(float));
    offset += sizeof(float);
    std::memcpy(buffer + offset, &networkRadius, sizeof(float));
    
    return sizeof(EntityData);
}

/**
 * @brief Serialize snapshot delta message
 * @param delta Snapshot delta to serialize
 * @param addedEntities Vector of added entities
 * @param removedIds Vector of removed entity IDs
 * @param updatedEntities Vector of updated entities
 * @param buffer Output buffer
 * @param bufferSize Size of output buffer
 * @return Number of bytes written, or 0 on error
 */
inline size_t serializeSnapshotDelta(const SnapshotDelta& delta,
                                    const std::vector<EntityData>& addedEntities,
                                    const std::vector<uint32_t>& removedIds,
                                    const std::vector<EntityData>& updatedEntities,
                                    uint8_t* buffer, size_t bufferSize) {
    // Validate counts match vector sizes
    if (delta.addedCount != addedEntities.size() ||
        delta.removedCount != removedIds.size() ||
        delta.updatedCount != updatedEntities.size()) {
        std::cerr << "[DEBUG SNAP] Count mismatch: added=" << delta.addedCount << "/" << addedEntities.size()
                  << " removed=" << delta.removedCount << "/" << removedIds.size()
                  << " updated=" << delta.updatedCount << "/" << updatedEntities.size() << std::endl;
        return 0;
    }

    // Calculate total message size
    size_t totalSize = sizeof(SnapshotDelta) +
                      (delta.addedCount * sizeof(EntityData)) +
                      (delta.removedCount * sizeof(uint32_t)) +
                      (delta.updatedCount * sizeof(EntityData));

    if (bufferSize < totalSize || totalSize > MAX_MESSAGE_SIZE) {
        std::cerr << "[DEBUG SNAP] Buffer size issue: need=" << totalSize << " have=" << bufferSize << std::endl;
        return 0;
    }

    size_t offset = 0;

    // Serialize header
    offset += serializeHeader(delta.header, buffer + offset, bufferSize - offset);
    if (offset == 0) {
        std::cerr << "[DEBUG SNAP] serializeHeader failed" << std::endl;
        return 0;
    }

    // Debug: print header bytes
    std::cerr << "[DEBUG SNAP] Header bytes: [" << std::hex
              << (int)buffer[0] << ", " << (int)buffer[1] << ", " << (int)buffer[2]
              << "] len=" << std::dec << delta.header.length << std::endl;
    
    // Serialize fixed fields
    uint32_t networkTick = hostToNetwork32(delta.serverTick);
    std::memcpy(buffer + offset, &networkTick, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    
    // Serialize player state
    size_t entityBytes = serializeEntityData(delta.playerState, buffer + offset, bufferSize - offset);
    if (entityBytes == 0) {
        return 0;
    }
    offset += entityBytes;
    
    // Serialize counts
    uint16_t networkAddedCount = hostToNetwork16(delta.addedCount);
    uint16_t networkRemovedCount = hostToNetwork16(delta.removedCount);
    uint16_t networkUpdatedCount = hostToNetwork16(delta.updatedCount);
    
    std::memcpy(buffer + offset, &networkAddedCount, sizeof(uint16_t));
    offset += sizeof(uint16_t);
    std::memcpy(buffer + offset, &networkRemovedCount, sizeof(uint16_t));
    offset += sizeof(uint16_t);
    std::memcpy(buffer + offset, &networkUpdatedCount, sizeof(uint16_t));
    offset += sizeof(uint16_t);
    
    // Serialize added entities
    for (const auto& entity : addedEntities) {
        entityBytes = serializeEntityData(entity, buffer + offset, bufferSize - offset);
        if (entityBytes == 0) {
            return 0;
        }
        offset += entityBytes;
    }
    
    // Serialize removed IDs
    for (uint32_t id : removedIds) {
        uint32_t networkId = hostToNetwork32(id);
        std::memcpy(buffer + offset, &networkId, sizeof(uint32_t));
        offset += sizeof(uint32_t);
    }
    
    // Serialize updated entities
    for (const auto& entity : updatedEntities) {
        entityBytes = serializeEntityData(entity, buffer + offset, bufferSize - offset);
        if (entityBytes == 0) {
            return 0;
        }
        offset += entityBytes;
    }
    
    return offset;
}

// Message deserialization functions

/**
 * @brief Deserialize message header from network format
 * @param buffer Input buffer
 * @param bufferSize Size of input buffer
 * @param header Output header
 * @return Number of bytes read, or 0 on error
 */
inline size_t deserializeHeader(const uint8_t* buffer, size_t bufferSize, ProtocolHeader& header) {
    if (bufferSize < sizeof(ProtocolHeader)) {
        return 0;
    }

    header.type = static_cast<ProtocolMessageType>(buffer[0]);
    uint16_t networkLength;
    std::memcpy(&networkLength, buffer + 1, sizeof(uint16_t));
    header.length = networkToHost16(networkLength);

    if (!validateMessageHeader(header)) {
        return 0;
    }

    return sizeof(ProtocolHeader);
}

/**
 * @brief Deserialize join request message
 * @param buffer Input buffer
 * @param bufferSize Size of input buffer
 * @param request Output join request
 * @return Number of bytes read, or 0 on error
 */
inline size_t deserializeJoinRequest(const uint8_t* buffer, size_t bufferSize, JoinRequest& request) {
    if (bufferSize < sizeof(JoinRequest)) {
        return 0;
    }
    
    // Deserialize header
    size_t offset = deserializeHeader(buffer, bufferSize, request.header);
    if (offset == 0 || request.header.type != ProtocolMessageType::JOIN_REQUEST) {
        return 0;
    }
    
    // Copy player name
    std::memcpy(request.playerName, buffer + offset, 32);
    
    if (!validateJoinRequest(request)) {
        return 0;
    }
    
    return sizeof(JoinRequest);
}

/**
 * @brief Deserialize join accept message
 * @param buffer Input buffer
 * @param bufferSize Size of input buffer
 * @param accept Output join accept
 * @return Number of bytes read, or 0 on error
 */
inline size_t deserializeJoinAccept(const uint8_t* buffer, size_t bufferSize, JoinAccept& accept) {
    if (bufferSize < sizeof(JoinAccept)) {
        return 0;
    }
    
    // Deserialize header
    size_t offset = deserializeHeader(buffer, bufferSize, accept.header);
    if (offset == 0 || accept.header.type != ProtocolMessageType::JOIN_ACCEPT) {
        return 0;
    }
    
    // Deserialize fields from network byte order
    uint32_t networkPlayerId;
    uint16_t networkWidth, networkHeight;
    
    std::memcpy(&networkPlayerId, buffer + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    std::memcpy(&networkWidth, buffer + offset, sizeof(uint16_t));
    offset += sizeof(uint16_t);
    std::memcpy(&networkHeight, buffer + offset, sizeof(uint16_t));
    
    accept.playerId = networkToHost32(networkPlayerId);
    accept.worldWidth = networkToHost16(networkWidth);
    accept.worldHeight = networkToHost16(networkHeight);
    
    return sizeof(JoinAccept);
}

/**
 * @brief Deserialize input message
 * @param buffer Input buffer
 * @param bufferSize Size of input buffer
 * @param input Output input
 * @return Number of bytes read, or 0 on error
 */
inline size_t deserializeInput(const uint8_t* buffer, size_t bufferSize, Input& input) {
    if (bufferSize < sizeof(Input)) {
        return 0;
    }
    
    // Deserialize header
    size_t offset = deserializeHeader(buffer, bufferSize, input.header);
    if (offset == 0 || input.header.type != ProtocolMessageType::INPUT) {
        return 0;
    }
    
    // Deserialize fields from network byte order
    uint32_t networkSequence;
    float networkDeltaX, networkDeltaY;
    
    std::memcpy(&networkSequence, buffer + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    std::memcpy(&networkDeltaX, buffer + offset, sizeof(float));
    offset += sizeof(float);
    std::memcpy(&networkDeltaY, buffer + offset, sizeof(float));
    
    input.sequence = networkToHost32(networkSequence);
    input.deltaX = networkToHostFloat(networkDeltaX);
    input.deltaY = networkToHostFloat(networkDeltaY);
    
    if (!validateInput(input)) {
        return 0;
    }
    
    return sizeof(Input);
}

/**
 * @brief Deserialize entity data
 * @param buffer Input buffer
 * @param bufferSize Size of input buffer
 * @param entity Output entity
 * @return Number of bytes read, or 0 on error
 */
inline size_t deserializeEntityData(const uint8_t* buffer, size_t bufferSize, EntityData& entity) {
    if (bufferSize < sizeof(EntityData)) {
        return 0;
    }
    
    size_t offset = 0;
    
    // Deserialize fields from network byte order
    uint32_t networkId;
    uint8_t networkType;
    float networkX, networkY, networkRadius;
    
    std::memcpy(&networkId, buffer + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    std::memcpy(&networkType, buffer + offset, sizeof(uint8_t));
    offset += sizeof(uint8_t);
    std::memcpy(&networkX, buffer + offset, sizeof(float));
    offset += sizeof(float);
    std::memcpy(&networkY, buffer + offset, sizeof(float));
    offset += sizeof(float);
    std::memcpy(&networkRadius, buffer + offset, sizeof(float));
    
    entity.id = networkToHost32(networkId);
    entity.type = static_cast<EntityType>(networkType);
    entity.x = networkToHostFloat(networkX);
    entity.y = networkToHostFloat(networkY);
    entity.radius = networkToHostFloat(networkRadius);
    
    if (!validateEntityData(entity)) {
        return 0;
    }
    
    return sizeof(EntityData);
}

// Utility functions for message creation

/**
 * @brief Create a join request message
 * @param playerName Player name (will be truncated if too long)
 * @return Initialized join request message
 */
inline JoinRequest createJoinRequest(const std::string& playerName) {
    JoinRequest request = {};
    request.header.type = ProtocolMessageType::JOIN_REQUEST;
    request.header.length = sizeof(JoinRequest);
    
    // Copy player name with null termination
    size_t nameLength = std::min(playerName.length(), static_cast<size_t>(MAX_PLAYER_NAME_LENGTH));
    std::strncpy(request.playerName, playerName.c_str(), nameLength);
    request.playerName[nameLength] = '\0';
    
    return request;
}

/**
 * @brief Create a join accept message
 * @param playerId Assigned player ID
 * @param worldWidth World width
 * @param worldHeight World height
 * @return Initialized join accept message
 */
inline JoinAccept createJoinAccept(uint32_t playerId, uint16_t worldWidth, uint16_t worldHeight) {
    JoinAccept accept = {};
    accept.header.type = ProtocolMessageType::JOIN_ACCEPT;
    accept.header.length = sizeof(JoinAccept);
    accept.playerId = playerId;
    accept.worldWidth = worldWidth;
    accept.worldHeight = worldHeight;
    
    return accept;
}

/**
 * @brief Create an input message with comprehensive validation and normalization
 * @param sequence Input sequence number
 * @param direction Movement direction (will be validated and normalized)
 * @return Initialized input message with sanitized direction
 */
inline Input createInput(uint32_t sequence, const Vec2& direction) {
    Input input = {};
    input.header.type = ProtocolMessageType::INPUT;
    input.header.length = sizeof(Input);
    input.sequence = sequence;
    
    // Validate and normalize direction vector with comprehensive checks
    Vec2 sanitizedDir = validateAndNormalizeMovement(direction, 1.0f);
    
    input.deltaX = sanitizedDir.x;
    input.deltaY = sanitizedDir.y;
    
    return input;
}

/**
 * @brief Create entity data from an entity
 * @param entity Entity to convert
 * @return EntityData structure
 */
inline EntityData createEntityData(const Entity& entity) {
    EntityData data = {};
    data.id = entity.getId();
    data.type = entity.getType();
    data.x = entity.getPosition().x;
    data.y = entity.getPosition().y;
    data.radius = entity.getRadius();
    
    return data;
}

/**
 * @brief Create a snapshot delta message header
 * @param serverTick Current server tick
 * @param playerState Current player state
 * @param addedCount Number of added entities
 * @param removedCount Number of removed entities
 * @param updatedCount Number of updated entities
 * @return Initialized snapshot delta message
 */
inline SnapshotDelta createSnapshotDelta(uint32_t serverTick, const EntityData& playerState,
                                        uint16_t addedCount, uint16_t removedCount, uint16_t updatedCount) {
    SnapshotDelta delta = {};
    delta.header.type = ProtocolMessageType::SNAPSHOT_DELTA;
    
    // Calculate total message size
    size_t totalSize = sizeof(SnapshotDelta) + 
                      (addedCount * sizeof(EntityData)) +
                      (removedCount * sizeof(uint32_t)) +
                      (updatedCount * sizeof(EntityData));
    
    delta.header.length = static_cast<uint16_t>(std::min(totalSize, static_cast<size_t>(MAX_MESSAGE_SIZE)));
    delta.serverTick = serverTick;
    delta.playerState = playerState;
    delta.addedCount = addedCount;
    delta.removedCount = removedCount;
    delta.updatedCount = updatedCount;
    
    return delta;
}

} // namespace agar