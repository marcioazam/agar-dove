/**
 * @file protocol_handler.hpp
 * @brief Protocol message processing and validation
 * 
 * Handles message serialization, deserialization, validation,
 * and routing for the network protocol.
 */

#pragma once

#include "agar_server/interfaces.hpp"
#include "agar_server/result.hpp"
#include "agar_server/data_types.hpp"
#include "network/protocol/protocol.hpp"
#include <vector>
#include <functional>
#include <memory>

namespace agar {

/**
 * @brief Safe memcpy with bounds checking to prevent buffer overflows
 * @param dest Destination buffer
 * @param dest_size Size of destination buffer
 * @param src Source buffer
 * @param src_size Number of bytes to copy
 * @return true if copy succeeded, false if bounds violated
 */
inline bool safe_memcpy(void* dest, size_t dest_size, const void* src, size_t src_size) {
    if (dest == nullptr || src == nullptr) {
        return false;
    }
    if (src_size > dest_size) {
        // Buffer overflow would occur
        return false;
    }
    if (src_size == 0) {
        return true;  // Nothing to copy
    }
    std::memcpy(dest, src, src_size);
    return true;
}

/**
 * @brief Interface for protocol message handling
 */
class IProtocolHandler {
public:
    using JoinRequestHandler = std::function<void(ClientId, const JoinRequest&)>;
    using InputHandler = std::function<void(ClientId, const Input&)>;
    
    virtual ~IProtocolHandler() = default;
    
    /**
     * @brief Process incoming raw message data
     * @param client_id Source client identifier
     * @param message_data Raw message bytes
     * @return Result indicating success or error details
     */
    virtual Result<void> process_message(ClientId client_id, const std::vector<uint8_t>& message_data) = 0;
    
    /**
     * @brief Serialize join accept message
     * @param player_id Player identifier
     * @param world_width World width
     * @param world_height World height
     * @return Result containing serialized message or error
     */
    virtual Result<std::vector<uint8_t>> serialize_join_accept(uint32_t player_id, 
                                                              uint16_t world_width, 
                                                              uint16_t world_height) = 0;
    
    /**
     * @brief Serialize snapshot delta message
     * @param delta Snapshot delta data
     * @param added_entities Added entities
     * @param removed_ids Removed entity IDs
     * @param updated_entities Updated entities
     * @return Result containing serialized message or error
     */
    virtual Result<std::vector<uint8_t>> serialize_snapshot_delta(
        const SnapshotDelta& delta,
        const std::vector<EntityData>& added_entities,
        const std::vector<uint32_t>& removed_ids,
        const std::vector<EntityData>& updated_entities) = 0;
    
    /**
     * @brief Validate message header
     * @param header Message header to validate
     * @return Result indicating success or validation errors
     */
    virtual Result<void> validate_message_header(const ProtocolHeader& header) = 0;
    
    /**
     * @brief Set handler for join requests
     * @param handler Callback for join request messages
     */
    virtual void set_join_request_handler(JoinRequestHandler handler) = 0;
    
    /**
     * @brief Set handler for input messages
     * @param handler Callback for input messages
     */
    virtual void set_input_handler(InputHandler handler) = 0;
};

/**
 * @brief Concrete implementation of protocol message handling
 * 
 * Processes protocol messages, handles serialization/deserialization,
 * validates message format and content, and routes messages to appropriate handlers.
 */
class ProtocolHandler : public IProtocolHandler {
public:
    /**
     * @brief Create protocol handler
     */
    ProtocolHandler();
    
    ~ProtocolHandler() = default;
    
    // IProtocolHandler interface
    Result<void> process_message(ClientId client_id, const std::vector<uint8_t>& message_data) override;

    Result<std::vector<uint8_t>> serialize_join_accept(uint32_t player_id,
                                                       uint16_t world_width,
                                                       uint16_t world_height) override;

    Result<std::vector<uint8_t>> serialize_snapshot_delta(
        const SnapshotDelta& delta,
        const std::vector<EntityData>& added_entities,
        const std::vector<uint32_t>& removed_ids,
        const std::vector<EntityData>& updated_entities) override;

    Result<void> validate_message_header(const ProtocolHeader& header) override;
    void set_join_request_handler(JoinRequestHandler handler) override;
    void set_input_handler(InputHandler handler) override;

private:
    JoinRequestHandler join_request_handler_;
    InputHandler input_handler_;

    Result<void> process_join_request(ClientId client_id, const std::vector<uint8_t>& message_data);
    Result<void> process_input(ClientId client_id, const std::vector<uint8_t>& message_data);

    template<typename T>
    Result<T> deserialize_message(const std::vector<uint8_t>& message_data);

    template<typename T>
    Result<std::vector<uint8_t>> serialize_message(const T& message);
    
    static constexpr size_t MAX_MESSAGE_SIZE = 65535;
    static constexpr size_t MIN_MESSAGE_SIZE = sizeof(ProtocolHeader);
};

} // namespace agar