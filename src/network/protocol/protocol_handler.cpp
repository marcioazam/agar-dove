/**
 * @file protocol_handler.cpp
 * @brief Implementation of protocol message processing and validation
 */

#include "protocol_handler.hpp"
#include "network/protocol/protocol.hpp"
#include <iostream>
#include <cstring>

namespace agar {

ProtocolHandler::ProtocolHandler() {
}

Result<void> ProtocolHandler::process_message(ClientId client_id, const std::vector<uint8_t>& message_data) {
    if (message_data.size() < MIN_MESSAGE_SIZE) {
        return Result<void>::failure("Message too small");
    }
    
    if (message_data.size() > MAX_MESSAGE_SIZE) {
        return Result<void>::failure("Message too large");
    }
    
    // Parse message header with bounds checking
    ProtocolHeader header;
    if (!safe_memcpy(&header, sizeof(ProtocolHeader), message_data.data(), sizeof(ProtocolHeader))) {
        return Result<void>::failure("Buffer overflow prevented in header parsing");
    }
    header.length = networkToHost16(header.length);
    
    // Validate header
    auto validation_result = validate_message_header(header);
    if (validation_result.is_error()) {
        return validation_result;
    }
    
    // Validate message size matches header
    if (header.length != message_data.size()) {
        return Result<void>::failure("Message size mismatch");
    }
    
    // Route message based on type
    switch (header.type) {
        case ProtocolMessageType::JOIN_REQUEST:
            return process_join_request(client_id, message_data);
            
        case ProtocolMessageType::INPUT:
            return process_input(client_id, message_data);
            
        default:
            return Result<void>::failure("Unknown message type");
    }
}

Result<std::vector<uint8_t>> ProtocolHandler::serialize_join_accept(uint32_t player_id, 
                                                                   uint16_t world_width, 
                                                                   uint16_t world_height) {
    JoinAccept accept = createJoinAccept(player_id, world_width, world_height);
    
    std::vector<uint8_t> buffer(sizeof(JoinAccept));
    size_t bytes_written = serializeJoinAccept(accept, buffer.data(), buffer.size());
    
    if (bytes_written == 0) {
        return Result<std::vector<uint8_t>>::failure("Failed to serialize join accept");
    }
    
    buffer.resize(bytes_written);
    return Result<std::vector<uint8_t>>::success(std::move(buffer));
}

Result<std::vector<uint8_t>> ProtocolHandler::serialize_snapshot_delta(
    const SnapshotDelta& delta,
    const std::vector<EntityData>& added_entities,
    const std::vector<uint32_t>& removed_ids,
    const std::vector<EntityData>& updated_entities) {
    
    // Calculate total message size
    size_t total_size = sizeof(SnapshotDelta) + 
                       (added_entities.size() * sizeof(EntityData)) +
                       (removed_ids.size() * sizeof(uint32_t)) +
                       (updated_entities.size() * sizeof(EntityData));
    
    if (total_size > MAX_MESSAGE_SIZE) {
        return Result<std::vector<uint8_t>>::failure("Message too large");
    }
    
    std::vector<uint8_t> buffer(total_size);
    size_t bytes_written = serializeSnapshotDelta(delta, added_entities, removed_ids, 
                                                 updated_entities, buffer.data(), buffer.size());
    
    if (bytes_written == 0) {
        return Result<std::vector<uint8_t>>::failure("Failed to serialize snapshot delta");
    }
    
    buffer.resize(bytes_written);
    return Result<std::vector<uint8_t>>::success(std::move(buffer));
}

Result<void> ProtocolHandler::validate_message_header(const ProtocolHeader& header) {
    // Check message size bounds
    if (header.length < MIN_MESSAGE_SIZE || header.length > MAX_MESSAGE_SIZE) {
        return Result<void>::failure("Invalid message length");
    }
    
    // Check message type validity
    if (header.type < ProtocolMessageType::JOIN_REQUEST || header.type > ProtocolMessageType::SNAPSHOT_DELTA) {
        return Result<void>::failure("Invalid message type");
    }
    
    return Result<void>::success();
}

void ProtocolHandler::set_join_request_handler(JoinRequestHandler handler) {
    join_request_handler_ = handler;
}

void ProtocolHandler::set_input_handler(InputHandler handler) {
    input_handler_ = handler;
}

Result<void> ProtocolHandler::process_join_request(ClientId client_id, const std::vector<uint8_t>& message_data) {
    if (message_data.size() != sizeof(JoinRequest)) {
        return Result<void>::failure("Invalid join request size");
    }
    
    JoinRequest request;
    if (deserializeJoinRequest(message_data.data(), message_data.size(), request) == 0) {
        return Result<void>::failure("Failed to deserialize join request");
    }
    
    // Validate player name
    if (!validateString(request.playerName, 32)) {
        return Result<void>::failure("Invalid player name");
    }
    
    if (join_request_handler_) {
        join_request_handler_(client_id, request);
    }
    
    return Result<void>::success();
}

Result<void> ProtocolHandler::process_input(ClientId client_id, const std::vector<uint8_t>& message_data) {
    if (message_data.size() != sizeof(Input)) {
        return Result<void>::failure("Invalid input size");
    }
    
    Input input;
    if (deserializeInput(message_data.data(), message_data.size(), input) == 0) {
        return Result<void>::failure("Failed to deserialize input");
    }
    
    // Validate input
    if (!validateInput(input)) {
        return Result<void>::failure("Invalid input data");
    }
    
    if (input_handler_) {
        input_handler_(client_id, input);
    }
    
    return Result<void>::success();
}

template<typename T>
Result<T> ProtocolHandler::deserialize_message(const std::vector<uint8_t>& message_data) {
    if (message_data.size() != sizeof(T)) {
        return Result<T>::failure("Invalid message size for type");
    }

    T message;
    // Use safe_memcpy with explicit bounds checking
    if (!safe_memcpy(&message, sizeof(T), message_data.data(), message_data.size())) {
        return Result<T>::failure("Buffer overflow prevented in deserialization");
    }

    return Result<T>::success(message);
}

template<typename T>
Result<std::vector<uint8_t>> ProtocolHandler::serialize_message(const T& message) {
    std::vector<uint8_t> buffer(sizeof(T));
    std::memcpy(buffer.data(), &message, sizeof(T));
    
    return Result<std::vector<uint8_t>>::success(std::move(buffer));
}

} // namespace agar