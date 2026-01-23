#pragma once

#include <cstdint>
#include <cstring>
#include <vector>
#include <array>
#include <algorithm>
#include <type_traits>
#include <string>
#include <cmath>

namespace agar {
namespace protocol {

// Protocol version for compatibility checking
static constexpr uint16_t PROTOCOL_VERSION = 1;

// Message size limits for validation
static constexpr size_t MIN_MESSAGE_SIZE = 4;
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

// Entity types in the game world
enum class EntityType : uint8_t {
    Pellet = 1,
    Player = 2
};

// Basic entity data structure
struct EntityData {
    uint32_t id;
    EntityType type;
    float x, y;
    float radius;
    float mass;
    
    EntityData() : id(0), type(EntityType::Pellet), x(0.0f), y(0.0f), radius(0.0f), mass(0.0f) {}
    
    EntityData(uint32_t id_, EntityType type_, float x_, float y_, float radius_, float mass_)
        : id(id_), type(type_), x(x_), y(y_), radius(radius_), mass(mass_) {}
    
    // Validation
    bool isValid() const {
        return id > 0 && 
               radius >= 0.0f && 
               mass >= 0.0f &&
               std::abs(x) <= 100000.0f && 
               std::abs(y) <= 100000.0f &&
               !std::isnan(x) && !std::isnan(y) && 
               !std::isnan(radius) && !std::isnan(mass);
    }
};

// Client -> Server: Request to join the game
struct JoinRequest {
    MessageType type = MessageType::JoinRequest;
    std::array<char, 32> playerName;
    
    JoinRequest() {
        playerName.fill(0);
        setPlayerName("Player");
    }
    
    explicit JoinRequest(const std::string& name) {
        playerName.fill(0);
        setPlayerName(name);
    }
    
    void setPlayerName(const std::string& name) {
        size_t copyLen = (std::min)(name.length(), MAX_PLAYER_NAME_LENGTH);
        std::strncpy(playerName.data(), name.c_str(), copyLen);
        playerName[MAX_PLAYER_NAME_LENGTH] = '\0'; // Ensure null termination
    }
    
    std::string getPlayerName() const {
        return std::string(playerName.data());
    }
    
    // Get serialized size
    static constexpr size_t getSize() {
        return sizeof(MessageType) + 32;
    }
    
    // Validation
    bool isValid() const {
        return type == MessageType::JoinRequest && 
               playerName[31] == '\0'; // Ensure null termination
    }
};

// Server -> Client: Accept join request
struct JoinAccept {
    MessageType type = MessageType::JoinAccept;
    uint32_t playerId;
    float worldMinX, worldMinY, worldMaxX, worldMaxY;
    
    JoinAccept() : type(MessageType::JoinAccept), playerId(0), 
                   worldMinX(0.0f), worldMinY(0.0f), worldMaxX(0.0f), worldMaxY(0.0f) {}
    
    JoinAccept(uint32_t id, float minX, float minY, float maxX, float maxY)
        : type(MessageType::JoinAccept), playerId(id), 
          worldMinX(minX), worldMinY(minY), worldMaxX(maxX), worldMaxY(maxY) {}
    
    // Get serialized size
    static constexpr size_t getSize() {
        return sizeof(MessageType) + sizeof(uint32_t) + 4 * sizeof(float);
    }
    
    // Validation
    bool isValid() const {
        return type == MessageType::JoinAccept && 
               playerId > 0 &&
               worldMaxX > worldMinX && 
               worldMaxY > worldMinY &&
               !std::isnan(worldMinX) && !std::isnan(worldMinY) &&
               !std::isnan(worldMaxX) && !std::isnan(worldMaxY);
    }
};

// Client -> Server: Player input
struct InputMessage {
    MessageType type = MessageType::Input;
    uint32_t sequenceNumber;
    float directionX, directionY;
    
    InputMessage() : type(MessageType::Input), sequenceNumber(0), 
                     directionX(0.0f), directionY(0.0f) {}
    
    InputMessage(uint32_t seq, float dx, float dy)
        : type(MessageType::Input), sequenceNumber(seq), directionX(dx), directionY(dy) {}
    
    // Get serialized size
    static constexpr size_t getSize() {
        return sizeof(MessageType) + sizeof(uint32_t) + 2 * sizeof(float);
    }
    
    // Validation
    bool isValid() const {
        if (type != MessageType::Input) return false;
        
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

// Server -> Client: Game state update
struct SnapshotDelta {
    MessageType type = MessageType::SnapshotDelta;
    uint64_t serverTick;
    EntityData yourState;
    uint16_t addedCount;
    uint16_t removedCount;
    uint16_t updatedCount;
    
    // Variable-length data (not part of the struct itself)
    std::vector<EntityData> added;
    std::vector<uint32_t> removed;
    std::vector<EntityData> updated;
    
    SnapshotDelta() : type(MessageType::SnapshotDelta), serverTick(0), 
                      addedCount(0), removedCount(0), updatedCount(0) {}
    
    // Calculate total serialized size
    size_t getSerializedSize() const {
        return sizeof(MessageType) + sizeof(uint64_t) + sizeof(EntityData) + 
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
        if (type != MessageType::SnapshotDelta) return false;
        if (!yourState.isValid()) return false;
        
        // Check counts match vector sizes
        if (addedCount != added.size() || 
            removedCount != removed.size() || 
            updatedCount != updated.size()) {
            return false;
        }
        
        // Check entity limits
        if (addedCount > MAX_ENTITIES_PER_MESSAGE ||
            removedCount > MAX_ENTITIES_PER_MESSAGE ||
            updatedCount > MAX_ENTITIES_PER_MESSAGE) {
            return false;
        }
        
        // Validate all entities
        for (const auto& entity : added) {
            if (!entity.isValid()) return false;
        }
        for (const auto& entity : updated) {
            if (!entity.isValid()) return false;
        }
        for (const auto& id : removed) {
            if (id == 0) return false;
        }
        
        return true;
    }
};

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
                return size == JoinRequest::getSize();
            case MessageType::JoinAccept:
                return size == JoinAccept::getSize();
            case MessageType::Input:
                return size == InputMessage::getSize();
            case MessageType::SnapshotDelta:
                // Variable size, just check minimum
                return size >= sizeof(MessageType) + sizeof(uint64_t) + sizeof(EntityData) + 3 * sizeof(uint16_t);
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
    // Serialize message to byte buffer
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
    
    // Specialized serialization for SnapshotDelta (variable length)
    static std::vector<uint8_t> serialize(const SnapshotDelta& message) {
        size_t totalSize = message.getSerializedSize();
        std::vector<uint8_t> buffer(totalSize);
        
        size_t offset = 0;
        
        // Serialize fixed part
        std::memcpy(buffer.data() + offset, &message.type, sizeof(MessageType));
        offset += sizeof(MessageType);
        
        std::memcpy(buffer.data() + offset, &message.serverTick, sizeof(uint64_t));
        offset += sizeof(uint64_t);
        
        std::memcpy(buffer.data() + offset, &message.yourState, sizeof(EntityData));
        offset += sizeof(EntityData);
        
        std::memcpy(buffer.data() + offset, &message.addedCount, sizeof(uint16_t));
        offset += sizeof(uint16_t);
        
        std::memcpy(buffer.data() + offset, &message.removedCount, sizeof(uint16_t));
        offset += sizeof(uint16_t);
        
        std::memcpy(buffer.data() + offset, &message.updatedCount, sizeof(uint16_t));
        offset += sizeof(uint16_t);
        
        // Serialize variable-length arrays
        if (!message.added.empty()) {
            std::memcpy(buffer.data() + offset, message.added.data(), 
                       message.addedCount * sizeof(EntityData));
            offset += message.addedCount * sizeof(EntityData);
        }
        
        if (!message.removed.empty()) {
            std::memcpy(buffer.data() + offset, message.removed.data(), 
                       message.removedCount * sizeof(uint32_t));
            offset += message.removedCount * sizeof(uint32_t);
        }
        
        if (!message.updated.empty()) {
            std::memcpy(buffer.data() + offset, message.updated.data(), 
                       message.updatedCount * sizeof(EntityData));
        }
        
        return buffer;
    }
    
    // Specialized deserialization for SnapshotDelta
    static bool deserialize(const std::vector<uint8_t>& buffer, SnapshotDelta& message) {
        if (buffer.size() < sizeof(MessageType) + sizeof(uint64_t) + sizeof(EntityData) + 3 * sizeof(uint16_t)) {
            return false;
        }
        
        size_t offset = 0;
        
        // Deserialize fixed part
        std::memcpy(&message.type, buffer.data() + offset, sizeof(MessageType));
        offset += sizeof(MessageType);
        
        if (message.type != MessageType::SnapshotDelta) {
            return false;
        }
        
        std::memcpy(&message.serverTick, buffer.data() + offset, sizeof(uint64_t));
        offset += sizeof(uint64_t);
        
        std::memcpy(&message.yourState, buffer.data() + offset, sizeof(EntityData));
        offset += sizeof(EntityData);
        
        std::memcpy(&message.addedCount, buffer.data() + offset, sizeof(uint16_t));
        offset += sizeof(uint16_t);
        
        std::memcpy(&message.removedCount, buffer.data() + offset, sizeof(uint16_t));
        offset += sizeof(uint16_t);
        
        std::memcpy(&message.updatedCount, buffer.data() + offset, sizeof(uint16_t));
        offset += sizeof(uint16_t);
        
        // Validate counts
        if (message.addedCount > MAX_ENTITIES_PER_MESSAGE ||
            message.removedCount > MAX_ENTITIES_PER_MESSAGE ||
            message.updatedCount > MAX_ENTITIES_PER_MESSAGE) {
            return false;
        }
        
        // Check if buffer has enough data for all arrays
        size_t expectedSize = offset + 
                             message.addedCount * sizeof(EntityData) +
                             message.removedCount * sizeof(uint32_t) +
                             message.updatedCount * sizeof(EntityData);
        
        if (buffer.size() != expectedSize) {
            return false;
        }
        
        // Deserialize variable-length arrays
        message.added.resize(message.addedCount);
        if (message.addedCount > 0) {
            std::memcpy(message.added.data(), buffer.data() + offset, 
                       message.addedCount * sizeof(EntityData));
            offset += message.addedCount * sizeof(EntityData);
        }
        
        message.removed.resize(message.removedCount);
        if (message.removedCount > 0) {
            std::memcpy(message.removed.data(), buffer.data() + offset, 
                       message.removedCount * sizeof(uint32_t));
            offset += message.removedCount * sizeof(uint32_t);
        }
        
        message.updated.resize(message.updatedCount);
        if (message.updatedCount > 0) {
            std::memcpy(message.updated.data(), buffer.data() + offset, 
                       message.updatedCount * sizeof(EntityData));
        }
        
        return message.isValid();
    }
};

} // namespace protocol
} // namespace agar