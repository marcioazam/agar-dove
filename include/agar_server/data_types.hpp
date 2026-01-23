/**
 * @file data_types.hpp
 * @brief Core data types and structures for the agar server
 * 
 * Defines fundamental data structures used throughout the server,
 * including geometric types, configuration structures, and entity types.
 */

#pragma once

#include "vec2.hpp"
#include <cstdint>
#include <string>
#include <chrono>

namespace agar {

/**
 * @brief Axis-aligned bounding box for spatial queries
 */
struct BoundingBox {
    Vec2 min;
    Vec2 max;
    
    BoundingBox() = default;
    BoundingBox(const Vec2& min, const Vec2& max) : min(min), max(max) {}
    
    /**
     * @brief Check if point is inside the bounding box
     */
    bool contains(const Vec2& point) const noexcept {
        return point.x >= min.x && point.x <= max.x &&
               point.y >= min.y && point.y <= max.y;
    }
    
    /**
     * @brief Check if this box intersects with another
     */
    bool intersects(const BoundingBox& other) const noexcept {
        return !(other.min.x > max.x || other.max.x < min.x ||
                 other.min.y > max.y || other.max.y < min.y);
    }
    
    /**
     * @brief Get the center point of the bounding box
     */
    Vec2 center() const noexcept {
        return Vec2((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
    }
    
    /**
     * @brief Get the size (width, height) of the bounding box
     */
    Vec2 size() const noexcept {
        return Vec2(max.x - min.x, max.y - min.y);
    }
};

/**
 * @brief Server network configuration
 */
struct ServerConfig {
    std::string host = "localhost";
    uint16_t port = 8080;
    size_t max_connections = 100;
    std::chrono::milliseconds connection_timeout{30000};
    size_t buffer_size = 4096;
    bool enable_compression = false;
    
    /**
     * @brief Validate configuration parameters
     */
    bool is_valid() const noexcept {
        return port > 0 && port < 65536 &&
               max_connections > 0 && max_connections <= 10000 &&
               connection_timeout.count() > 0 &&
               buffer_size >= 512 && buffer_size <= 1048576; // 512B to 1MB
    }
};

/**
 * @brief Game world configuration
 */
struct GameConfig {
    float tick_rate = 60.0f;
    Vec2 world_size{1000.0f, 1000.0f};
    float max_player_speed = 100.0f;
    size_t max_entities = 1000;
    float pellet_spawn_rate = 10.0f; // pellets per second
    
    /**
     * @brief Validate configuration parameters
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
 * @brief Entity type enumeration
 */
enum class EntityType : uint8_t {
    PLAYER = 1,
    PELLET = 2,
    OBSTACLE = 3
};

/**
 * @brief Unique entity identifier with generation for safe reuse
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
    
    /**
     * @brief Check if this is a valid entity ID
     */
    bool is_valid() const noexcept {
        return id != 0;
    }
};

/**
 * @brief Client connection identifier
 */
using ClientId = uint32_t;

/**
 * @brief Message type enumeration for network protocol
 */
enum class MessageType : uint8_t {
    CONNECT = 1,
    DISCONNECT = 2,
    PLAYER_UPDATE = 3,
    WORLD_STATE = 4,
    GAME_EVENT = 5,
    PING = 6,
    PONG = 7
};

/**
 * @brief Network message header
 */
struct MessageHeader {
    MessageType type;
    uint16_t length;
    uint32_t sequence;
    
    MessageHeader() : type(MessageType::PING), length(0), sequence(0) {}
    MessageHeader(MessageType type, uint16_t length, uint32_t sequence)
        : type(type), length(length), sequence(sequence) {}
    
    /**
     * @brief Validate message header
     */
    bool is_valid() const noexcept {
        return length > 0 && length <= 65535 &&
               static_cast<uint8_t>(type) >= 1 && static_cast<uint8_t>(type) <= 7;
    }
};

} // namespace agar