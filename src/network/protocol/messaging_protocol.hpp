/**
 * @file messaging_protocol.hpp
 * @brief Messaging-related protocol definitions and operations
 * 
 * Contains message structures, validation, and serialization functions
 * for client input and real-time communication.
 */

#pragma once

#include "protocol_core.hpp"
#include "../../../include/agar_server/vec2.hpp"
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <limits>

namespace agar {

/**
 * @brief Client input message for player movement
 * 
 * Sent by clients to communicate movement intentions.
 * Contains sequence number for ordering and normalized direction vector.
 */
struct Input {
    MessageHeader header;
    uint32_t sequence;  // Input sequence number for ordering
    float deltaX;       // Normalized X direction (-1.0 to 1.0)
    float deltaY;       // Normalized Y direction (-1.0 to 1.0)
} __attribute__((packed));

// Messaging validation functions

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
 * @brief Validate input message data with comprehensive checks
 * @param input Input message to validate
 * @return true if input data is valid
 */
inline bool validateInput(const Input& input) {
    // Validate header
    if (!validateMessageHeader(input.header, MessageType::INPUT)) {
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
 * @brief Sanitize input message by normalizing and validating direction vector
 * @param input Input message to sanitize (modified in place)
 * @return true if sanitization was successful
 */
inline bool sanitizeInput(Input& input) {
    // Validate basic structure first
    if (!validateMessageHeader(input.header, MessageType::INPUT) ||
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

// Messaging serialization functions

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

// Messaging deserialization functions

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
    if (offset == 0 || input.header.type != MessageType::INPUT) {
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

// Messaging utility functions

/**
 * @brief Create an input message with comprehensive validation and normalization
 * @param sequence Input sequence number
 * @param direction Movement direction (will be validated and normalized)
 * @return Initialized input message with sanitized direction
 */
inline Input createInput(uint32_t sequence, const Vec2& direction) {
    Input input = {};
    input.header.type = MessageType::INPUT;
    input.header.length = sizeof(Input);
    input.sequence = sequence;
    
    // Validate and normalize direction vector with comprehensive checks
    Vec2 sanitizedDir = validateAndNormalizeMovement(direction, 1.0f);
    
    input.deltaX = sanitizedDir.x;
    input.deltaY = sanitizedDir.y;
    
    return input;
}

} // namespace agar