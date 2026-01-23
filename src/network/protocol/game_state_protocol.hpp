/**
 * @file game_state_protocol.hpp
 * @brief Game state-related protocol definitions and operations
 * 
 * Contains message structures, validation, and serialization functions
 * for game state synchronization and entity updates.
 */

#pragma once

#include "protocol_core.hpp"
#include "../../../include/agar_server/vec2.hpp"
#include "../../../core/entities/entity.hpp"
#include <cstdint>
#include <vector>
#include <cstring>
#include <algorithm>

namespace agar {

// Game state protocol constants
constexpr uint16_t MAX_ENTITIES_PER_MESSAGE = 1000;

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
} __attribute__((packed));

/**
 * @brief Server snapshot delta message
 * 
 * Sent by server to communicate game state changes to clients.
 * Uses delta compression to only send changes since last update.
 * Variable-length message with entity arrays following the header.
 */
struct SnapshotDelta {
    MessageHeader header;
    uint32_t serverTick;        // Server tick number for synchronization
    EntityData playerState;     // Current player's complete state
    uint16_t addedCount;        // Number of entities added to AOI
    uint16_t removedCount;      // Number of entities removed from AOI
    uint16_t updatedCount;      // Number of entities updated in AOI
    
    // Variable-length data follows:
    // EntityData added[addedCount]      - New entities in AOI
    // uint32_t removedIds[removedCount] - IDs of entities removed from AOI
    // EntityData updated[updatedCount]  - Updated entities in AOI
} __attribute__((packed));

// Game state validation functions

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
 * @brief Validate snapshot delta message with comprehensive checks
 * @param delta Snapshot delta message to validate
 * @return true if message header and counts are valid
 */
inline bool validateSnapshotDelta(const SnapshotDelta& delta) {
    // Validate header
    if (!validateMessageHeader(delta.header, MessageType::SNAPSHOT_DELTA)) {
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

// Game state serialization functions

/**
 * @brief Serialize entity data
 * @param entity Entity to serialize
 * @param buffer Output buffer
 * @param bufferSize Size of output buffer
 * @return Number of bytes written, or 0 on error
 */
inline size_t serializeEntityData(const EntityData& entity, uint8_t* buffer, size_t bufferSize) {
    if (bufferSize < sizeof(EntityData) || !validateEntityData(entity)) {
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
        return 0;
    }
    
    // Calculate total message size
    size_t totalSize = sizeof(SnapshotDelta) + 
                      (delta.addedCount * sizeof(EntityData)) +
                      (delta.removedCount * sizeof(uint32_t)) +
                      (delta.updatedCount * sizeof(EntityData));
    
    if (bufferSize < totalSize || totalSize > MAX_MESSAGE_SIZE) {
        return 0;
    }
    
    size_t offset = 0;
    
    // Serialize header
    offset += serializeHeader(delta.header, buffer + offset, bufferSize - offset);
    if (offset == 0) {
        return 0;
    }
    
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

// Game state deserialization functions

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

// Game state utility functions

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
    delta.header.type = MessageType::SNAPSHOT_DELTA;
    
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