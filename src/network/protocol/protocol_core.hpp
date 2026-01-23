/**
 * @file protocol_core.hpp
 * @brief Core protocol definitions and utilities shared across all protocol modules
 * 
 * Contains common message structures, constants, endianness handling,
 * and base validation functions used by all protocol implementations.
 */

#pragma once

#include <cstdint>
#include <cstring>
#include <algorithm>
#include <limits>
#include <type_traits>

namespace agar {

// Protocol constants
constexpr uint16_t PROTOCOL_VERSION = 1;
constexpr uint16_t MAX_MESSAGE_SIZE = 65535;

/**
 * @brief Message type enumeration for protocol identification
 */
enum class MessageType : uint8_t {
    JOIN_REQUEST = 1,
    JOIN_ACCEPT = 2,
    INPUT = 3,
    SNAPSHOT_DELTA = 4
};

/**
 * @brief Common message header for all protocol messages
 * 
 * All messages start with this header to identify type and size.
 * Uses packed attribute to ensure consistent binary layout.
 */
struct MessageHeader {
    MessageType type;
    uint16_t length; // Total message length including header
} __attribute__((packed));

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

// Core validation functions

/**
 * @brief Validate entity ID for non-zero value
 * @param entityId Entity ID to validate
 * @return true if entity ID is valid (non-zero)
 */
inline bool validateEntityId(uint32_t entityId) {
    return entityId != 0; // Zero is reserved as invalid ID
}

/**
 * @brief Validate message header
 * @param header Message header to validate
 * @param expectedType Expected message type (optional)
 * @return true if header is valid
 */
inline bool validateMessageHeader(const MessageHeader& header, 
                                 MessageType expectedType = static_cast<MessageType>(0)) {
    // Check message type is valid
    if (static_cast<uint8_t>(header.type) < 1 || 
        static_cast<uint8_t>(header.type) > 4) {
        return false;
    }
    
    // Check expected type if specified
    if (expectedType != static_cast<MessageType>(0) && 
        header.type != expectedType) {
        return false;
    }
    
    // Check message length is reasonable
    if (header.length < sizeof(MessageHeader) || 
        header.length > MAX_MESSAGE_SIZE) {
        return false;
    }
    
    return true;
}

// Core serialization functions

/**
 * @brief Serialize message header to network format
 * @param header Header to serialize
 * @param buffer Output buffer
 * @param bufferSize Size of output buffer
 * @return Number of bytes written, or 0 on error
 */
inline size_t serializeHeader(const MessageHeader& header, uint8_t* buffer, size_t bufferSize) {
    if (bufferSize < sizeof(MessageHeader)) {
        return 0;
    }
    
    buffer[0] = static_cast<uint8_t>(header.type);
    uint16_t networkLength = hostToNetwork16(header.length);
    std::memcpy(buffer + 1, &networkLength, sizeof(uint16_t));
    
    return sizeof(MessageHeader);
}

/**
 * @brief Deserialize message header from network format
 * @param buffer Input buffer
 * @param bufferSize Size of input buffer
 * @param header Output header
 * @return Number of bytes read, or 0 on error
 */
inline size_t deserializeHeader(const uint8_t* buffer, size_t bufferSize, MessageHeader& header) {
    if (bufferSize < sizeof(MessageHeader)) {
        return 0;
    }
    
    header.type = static_cast<MessageType>(buffer[0]);
    uint16_t networkLength;
    std::memcpy(&networkLength, buffer + 1, sizeof(uint16_t));
    header.length = networkToHost16(networkLength);
    
    if (!validateMessageHeader(header)) {
        return 0;
    }
    
    return sizeof(MessageHeader);
}

} // namespace agar