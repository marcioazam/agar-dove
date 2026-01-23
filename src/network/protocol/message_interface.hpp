/**
 * @file message_interface.hpp
 * @brief Message interface definitions for type-safe protocol handling
 * 
 * Contains the IMessage interface and related abstractions for
 * type-safe message serialization and deserialization.
 */

#pragma once

#include "protocol_core.hpp"
#include "../../../include/agar_server/result.hpp"
#include <cstdint>
#include <memory>
#include <vector>

namespace agar {

/**
 * @brief Abstract interface for all protocol messages
 * 
 * Provides a common interface for message serialization, deserialization,
 * and validation. All protocol messages should implement this interface.
 */
class IMessage {
public:
    virtual ~IMessage() = default;
    
    /**
     * @brief Get the message type
     * @return MessageType enumeration value
     */
    virtual MessageType getType() const = 0;
    
    /**
     * @brief Get the message size in bytes
     * @return Size of the message when serialized
     */
    virtual size_t getSize() const = 0;
    
    /**
     * @brief Validate the message content
     * @return Result indicating success or validation error
     */
    virtual Result<void, std::string> validate() const = 0;
    
    /**
     * @brief Serialize the message to a buffer
     * @param buffer Output buffer
     * @param bufferSize Size of the output buffer
     * @return Result containing bytes written or error message
     */
    virtual Result<size_t, std::string> serialize(uint8_t* buffer, size_t bufferSize) const = 0;
    
    /**
     * @brief Deserialize the message from a buffer
     * @param buffer Input buffer
     * @param bufferSize Size of the input buffer
     * @return Result containing bytes read or error message
     */
    virtual Result<size_t, std::string> deserialize(const uint8_t* buffer, size_t bufferSize) = 0;
    
    /**
     * @brief Create a copy of the message
     * @return Unique pointer to a copy of this message
     */
    virtual std::unique_ptr<IMessage> clone() const = 0;
};

/**
 * @brief Message factory interface for creating messages
 * 
 * Provides a factory interface for creating messages from raw data
 * or message types, enabling type-safe message construction.
 */
class IMessageFactory {
public:
    virtual ~IMessageFactory() = default;
    
    /**
     * @brief Create a message from a buffer
     * @param buffer Input buffer containing message data
     * @param bufferSize Size of the input buffer
     * @return Result containing unique pointer to message or error
     */
    virtual Result<std::unique_ptr<IMessage>, std::string> 
    createFromBuffer(const uint8_t* buffer, size_t bufferSize) = 0;
    
    /**
     * @brief Create a message of the specified type
     * @param type Message type to create
     * @return Result containing unique pointer to message or error
     */
    virtual Result<std::unique_ptr<IMessage>, std::string> 
    createMessage(MessageType type) = 0;
    
    /**
     * @brief Check if the factory supports a message type
     * @param type Message type to check
     * @return true if the type is supported
     */
    virtual bool supportsType(MessageType type) const = 0;
};

/**
 * @brief Message serializer interface for handling message I/O
 * 
 * Provides high-level serialization and deserialization operations
 * with proper error handling and validation.
 */
class IMessageSerializer {
public:
    virtual ~IMessageSerializer() = default;
    
    /**
     * @brief Serialize a message to a buffer with validation
     * @param message Message to serialize
     * @param buffer Output buffer
     * @param bufferSize Size of the output buffer
     * @return Result containing bytes written or error message
     */
    virtual Result<size_t, std::string> 
    serializeMessage(const IMessage& message, uint8_t* buffer, size_t bufferSize) = 0;
    
    /**
     * @brief Deserialize a message from a buffer with validation
     * @param buffer Input buffer
     * @param bufferSize Size of the input buffer
     * @return Result containing unique pointer to message or error
     */
    virtual Result<std::unique_ptr<IMessage>, std::string> 
    deserializeMessage(const uint8_t* buffer, size_t bufferSize) = 0;
    
    /**
     * @brief Validate a serialized message without full deserialization
     * @param buffer Input buffer
     * @param bufferSize Size of the input buffer
     * @return Result indicating validation success or error
     */
    virtual Result<MessageType, std::string> 
    validateMessageHeader(const uint8_t* buffer, size_t bufferSize) = 0;
};

/**
 * @brief Template base class for implementing typed messages
 * 
 * Provides a convenient base class for implementing the IMessage interface
 * with type-safe operations and common functionality.
 */
template<typename MessageStruct>
class TypedMessage : public IMessage {
protected:
    MessageStruct data_;
    
public:
    explicit TypedMessage(const MessageStruct& data) : data_(data) {}
    
    /**
     * @brief Get the underlying message data
     * @return Reference to the message structure
     */
    const MessageStruct& getData() const { return data_; }
    
    /**
     * @brief Set the message data
     * @param data New message data
     */
    void setData(const MessageStruct& data) { data_ = data; }
    
    /**
     * @brief Get the message size (size of the structure)
     * @return Size in bytes
     */
    size_t getSize() const override {
        return sizeof(MessageStruct);
    }
};

/**
 * @brief Message validation result structure
 * 
 * Contains detailed validation results for debugging and error reporting.
 */
struct MessageValidationResult {
    bool isValid;
    std::string errorMessage;
    MessageType detectedType;
    size_t expectedSize;
    size_t actualSize;
    
    MessageValidationResult() 
        : isValid(false), detectedType(static_cast<MessageType>(0)), 
          expectedSize(0), actualSize(0) {}
};

/**
 * @brief Utility functions for message handling
 */
namespace MessageUtils {

/**
 * @brief Perform comprehensive message validation
 * @param buffer Input buffer
 * @param bufferSize Size of input buffer
 * @return Detailed validation result
 */
inline MessageValidationResult validateMessage(const uint8_t* buffer, size_t bufferSize) {
    MessageValidationResult result;
    
    if (!buffer || bufferSize < sizeof(MessageHeader)) {
        result.errorMessage = "Buffer too small for message header";
        return result;
    }
    
    // Parse header
    MessageHeader header;
    if (deserializeHeader(buffer, bufferSize, header) == 0) {
        result.errorMessage = "Invalid message header";
        return result;
    }
    
    result.detectedType = header.type;
    result.expectedSize = header.length;
    result.actualSize = bufferSize;
    
    // Validate size consistency
    if (header.length > bufferSize) {
        result.errorMessage = "Message length exceeds buffer size";
        return result;
    }
    
    // Validate message type
    if (static_cast<uint8_t>(header.type) < 1 || 
        static_cast<uint8_t>(header.type) > 4) {
        result.errorMessage = "Invalid message type";
        return result;
    }
    
    result.isValid = true;
    return result;
}

/**
 * @brief Calculate expected message size for a given type
 * @param type Message type
 * @return Expected size in bytes, or 0 if type is invalid
 */
inline size_t getExpectedMessageSize(MessageType type) {
    switch (type) {
        case MessageType::JOIN_REQUEST:
            return sizeof(MessageHeader) + 32; // JoinRequest size
        case MessageType::JOIN_ACCEPT:
            return sizeof(MessageHeader) + sizeof(uint32_t) + 2 * sizeof(uint16_t);
        case MessageType::INPUT:
            return sizeof(MessageHeader) + sizeof(uint32_t) + 2 * sizeof(float);
        case MessageType::SNAPSHOT_DELTA:
            return sizeof(MessageHeader) + sizeof(uint32_t) + sizeof(EntityData) + 3 * sizeof(uint16_t);
        default:
            return 0;
    }
}

/**
 * @brief Check if a message type supports variable length
 * @param type Message type to check
 * @return true if the message type can have variable length
 */
inline bool isVariableLengthMessage(MessageType type) {
    return type == MessageType::SNAPSHOT_DELTA;
}

} // namespace MessageUtils

} // namespace agar