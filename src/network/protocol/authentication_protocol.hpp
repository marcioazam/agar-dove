/**
 * @file authentication_protocol.hpp
 * @brief Authentication-related protocol definitions and operations
 * 
 * Contains message structures, validation, and serialization functions
 * for client authentication and connection establishment.
 */

#pragma once

#include "protocol_core.hpp"
#include "../../../include/agar_server/vec2.hpp"
#include <cstdint>
#include <cstring>
#include <string>
#include <algorithm>

namespace agar {

// Authentication protocol constants
constexpr uint16_t MAX_PLAYER_NAME_LENGTH = 31; // 32 bytes including null terminator

/**
 * @brief Client join request message
 * 
 * Sent by clients when connecting to request joining the game.
 * Contains player name for identification.
 */
struct JoinRequest {
    MessageHeader header;
    char playerName[32]; // Null-terminated player name
} __attribute__((packed));

/**
 * @brief Server join acceptance response
 * 
 * Sent by server in response to successful join request.
 * Provides client with their assigned player ID and world dimensions.
 */
struct JoinAccept {
    MessageHeader header;
    uint32_t playerId;     // Assigned unique player ID
    uint16_t worldWidth;   // World width in units
    uint16_t worldHeight;  // World height in units
} __attribute__((packed));

// Authentication validation functions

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
 * @brief Validate join request message with comprehensive checks
 * @param request Join request to validate
 * @return true if request is valid
 */
inline bool validateJoinRequest(const JoinRequest& request) {
    // Validate header
    if (!validateMessageHeader(request.header, MessageType::JOIN_REQUEST)) {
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
 * @brief Validate join accept message with comprehensive checks
 * @param accept Join accept message to validate
 * @return true if message is valid
 */
inline bool validateJoinAccept(const JoinAccept& accept) {
    // Validate header
    if (!validateMessageHeader(accept.header, MessageType::JOIN_ACCEPT)) {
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

// Authentication serialization functions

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

// Authentication deserialization functions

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
    if (offset == 0 || request.header.type != MessageType::JOIN_REQUEST) {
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
    if (offset == 0 || accept.header.type != MessageType::JOIN_ACCEPT) {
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

// Authentication utility functions

/**
 * @brief Create a join request message
 * @param playerName Player name (will be truncated if too long)
 * @return Initialized join request message
 */
inline JoinRequest createJoinRequest(const std::string& playerName) {
    JoinRequest request = {};
    request.header.type = MessageType::JOIN_REQUEST;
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
    accept.header.type = MessageType::JOIN_ACCEPT;
    accept.header.length = sizeof(JoinAccept);
    accept.playerId = playerId;
    accept.worldWidth = worldWidth;
    accept.worldHeight = worldHeight;
    
    return accept;
}

} // namespace agar