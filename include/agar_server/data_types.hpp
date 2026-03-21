/**
 * @file data_types.hpp
 * @brief Server-side data types built on top of shared/types.hpp
 *
 * Re-exports canonical types (Vec2, BoundingBox, EntityType, ClientId) from
 * shared/types.hpp and adds server-specific structures:
 *   - GameConfig: runtime game configuration
 *   - EntityId: generational entity identifier for safe reuse
 *   - MessageType: high-level interface message types (NOT protocol wire types)
 *   - MessageHeader: interface-layer message header with sequence numbers
 *
 * @note Wire protocol message types are in shared/protocol.hpp and
 *       src/network/protocol/protocol.hpp. This file's MessageType enum
 *       is used only by the IMessage interface layer.
 */

#pragma once

// Canonical shared types (Vec2, BoundingBox, EntityType, ClientId, collision utils)
#include "../../shared/types.hpp"

#include <cstdint>
#include <string>
#include <chrono>

namespace agar {

// Vec2, BoundingBox, EntityType, ClientId are imported via shared/types.hpp

// ServerConfig is defined in server_config.hpp

/**
 * @brief Game world configuration for runtime parameters.
 *
 * Used by the IConfigurationManager interface. For the full server
 * config (network, security, etc.) see ServerConfig in server_config.hpp.
 */
struct GameConfig {
    float tick_rate = 60.0f;
    Vec2 world_size{1000.0f, 1000.0f};
    float max_player_speed = 100.0f;
    size_t max_entities = 1000;
    float pellet_spawn_rate = 10.0f; // pellets per second

    /**
     * @brief Validate configuration parameters.
     * @return true if all values are within acceptable ranges.
     */
    bool is_valid() const noexcept {
        return tick_rate > 0.0f && tick_rate <= 120.0f &&
               world_size.x > 0.0f && world_size.y > 0.0f &&
               max_player_speed > 0.0f &&
               max_entities > 0 && max_entities <= 100000 &&
               pellet_spawn_rate >= 0.0f;
    }
};

/**
 * @brief Unique entity identifier with generation counter for safe reuse.
 *
 * The generation field prevents stale references: when an ID slot is recycled,
 * the generation is bumped so old handles become invalid.
 */
struct EntityId {
    uint32_t id;
    uint32_t generation;

    EntityId() : id(0), generation(0) {}
    EntityId(uint32_t id, uint32_t generation) : id(id), generation(generation) {}

    bool operator==(const EntityId& other) const noexcept {
        return id == other.id && generation == other.generation;
    }

    bool operator!=(const EntityId& other) const noexcept {
        return !(*this == other);
    }

    bool operator<(const EntityId& other) const noexcept {
        if (id != other.id) return id < other.id;
        return generation < other.generation;
    }

    /** @brief A valid ID has a non-zero slot. */
    bool is_valid() const noexcept {
        return id != 0;
    }
};

/**
 * @brief High-level message types for the IMessage interface layer.
 *
 * These are NOT the wire protocol message types (see shared/protocol.hpp).
 * They represent logical server-side event categories used by the
 * INetworkServer / IMessage abstraction.
 */
enum class MessageType : uint8_t {
    CONNECT       = 1,
    DISCONNECT    = 2,
    PLAYER_UPDATE = 3,
    WORLD_STATE   = 4,
    GAME_EVENT    = 5,
    PING          = 6,
    PONG          = 7
};

/**
 * @brief Interface-layer message header with sequence numbers.
 *
 * Used by IMessage implementations for ordering and acknowledgment.
 * The wire protocol uses a different, more compact header — see
 * ProtocolHeader in src/network/protocol/protocol.hpp.
 */
struct MessageHeader {
    MessageType type;
    uint16_t length;
    uint32_t sequence;

    MessageHeader() : type(MessageType::PING), length(0), sequence(0) {}
    MessageHeader(MessageType type, uint16_t length, uint32_t sequence)
        : type(type), length(length), sequence(sequence) {}

    /** @brief Basic validity check. */
    bool is_valid() const noexcept {
        return length > 0 && length <= 65535 &&
               static_cast<uint8_t>(type) >= 1 && static_cast<uint8_t>(type) <= 7;
    }
};

} // namespace agar