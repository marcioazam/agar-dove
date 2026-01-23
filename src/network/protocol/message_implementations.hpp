/**
 * @file message_implementations.hpp
 * @brief Concrete implementations of the IMessage interface
 * 
 * Contains typed message implementations for all protocol message types,
 * providing type-safe serialization and validation.
 */

#pragma once

#include "message_interface.hpp"
#include "authentication_protocol.hpp"
#include "messaging_protocol.hpp"
#include "game_state_protocol.hpp"
#include <memory>

namespace agar {

/**
 * @brief Join request message implementation
 */
class JoinRequestMessage : public TypedMessage<JoinRequest> {
public:
    explicit JoinRequestMessage(const JoinRequest& data) : TypedMessage(data) {}
    
    MessageType getType() const override {
        return MessageType::JOIN_REQUEST;
    }
    
    Result<void, std::string> validate() const override {
        if (!validateJoinRequest(data_)) {
            return error<void>("Invalid join request data");
        }
        return ok();
    }
    
    Result<size_t, std::string> serialize(uint8_t* buffer, size_t bufferSize) const override {
        size_t bytesWritten = serializeJoinRequest(data_, buffer, bufferSize);
        if (bytesWritten == 0) {
            return error<size_t>("Failed to serialize join request");
        }
        return ok(bytesWritten);
    }
    
    Result<size_t, std::string> deserialize(const uint8_t* buffer, size_t bufferSize) override {
        size_t bytesRead = deserializeJoinRequest(buffer, bufferSize, data_);
        if (bytesRead == 0) {
            return error<size_t>("Failed to deserialize join request");
        }
        return ok(bytesRead);
    }
    
    std::unique_ptr<IMessage> clone() const override {
        return std::make_unique<JoinRequestMessage>(data_);
    }
};

/**
 * @brief Join accept message implementation
 */
class JoinAcceptMessage : public TypedMessage<JoinAccept> {
public:
    explicit JoinAcceptMessage(const JoinAccept& data) : TypedMessage(data) {}
    
    MessageType getType() const override {
        return MessageType::JOIN_ACCEPT;
    }
    
    Result<void, std::string> validate() const override {
        if (!validateJoinAccept(data_)) {
            return error<void>("Invalid join accept data");
        }
        return ok();
    }
    
    Result<size_t, std::string> serialize(uint8_t* buffer, size_t bufferSize) const override {
        size_t bytesWritten = serializeJoinAccept(data_, buffer, bufferSize);
        if (bytesWritten == 0) {
            return error<size_t>("Failed to serialize join accept");
        }
        return ok(bytesWritten);
    }
    
    Result<size_t, std::string> deserialize(const uint8_t* buffer, size_t bufferSize) override {
        size_t bytesRead = deserializeJoinAccept(buffer, bufferSize, data_);
        if (bytesRead == 0) {
            return error<size_t>("Failed to deserialize join accept");
        }
        return ok(bytesRead);
    }
    
    std::unique_ptr<IMessage> clone() const override {
        return std::make_unique<JoinAcceptMessage>(data_);
    }
};

/**
 * @brief Input message implementation
 */
class InputMessage : public TypedMessage<Input> {
public:
    explicit InputMessage(const Input& data) : TypedMessage(data) {}
    
    MessageType getType() const override {
        return MessageType::INPUT;
    }
    
    Result<void, std::string> validate() const override {
        if (!validateInput(data_)) {
            return error<void>("Invalid input data");
        }
        return ok();
    }
    
    Result<size_t, std::string> serialize(uint8_t* buffer, size_t bufferSize) const override {
        size_t bytesWritten = serializeInput(data_, buffer, bufferSize);
        if (bytesWritten == 0) {
            return error<size_t>("Failed to serialize input");
        }
        return ok(bytesWritten);
    }
    
    Result<size_t, std::string> deserialize(const uint8_t* buffer, size_t bufferSize) override {
        size_t bytesRead = deserializeInput(buffer, bufferSize, data_);
        if (bytesRead == 0) {
            return error<size_t>("Failed to deserialize input");
        }
        return ok(bytesRead);
    }
    
    std::unique_ptr<IMessage> clone() const override {
        return std::make_unique<InputMessage>(data_);
    }
};

/**
 * @brief Snapshot delta message implementation
 * 
 * Note: This is a simplified implementation. Full implementation would
 * need to handle the variable-length entity arrays.
 */
class SnapshotDeltaMessage : public TypedMessage<SnapshotDelta> {
private:
    std::vector<EntityData> addedEntities_;
    std::vector<uint32_t> removedIds_;
    std::vector<EntityData> updatedEntities_;
    
public:
    explicit SnapshotDeltaMessage(const SnapshotDelta& data) : TypedMessage(data) {}
    
    SnapshotDeltaMessage(const SnapshotDelta& data,
                        const std::vector<EntityData>& added,
                        const std::vector<uint32_t>& removed,
                        const std::vector<EntityData>& updated)
        : TypedMessage(data), addedEntities_(added), removedIds_(removed), updatedEntities_(updated) {}
    
    MessageType getType() const override {
        return MessageType::SNAPSHOT_DELTA;
    }
    
    size_t getSize() const override {
        return sizeof(SnapshotDelta) + 
               (addedEntities_.size() * sizeof(EntityData)) +
               (removedIds_.size() * sizeof(uint32_t)) +
               (updatedEntities_.size() * sizeof(EntityData));
    }
    
    Result<void, std::string> validate() const override {
        if (!validateSnapshotDelta(data_)) {
            return error<void>("Invalid snapshot delta data");
        }
        
        // Validate entity arrays match counts
        if (data_.addedCount != addedEntities_.size() ||
            data_.removedCount != removedIds_.size() ||
            data_.updatedCount != updatedEntities_.size()) {
            return error<void>("Entity count mismatch");
        }
        
        return ok();
    }
    
    Result<size_t, std::string> serialize(uint8_t* buffer, size_t bufferSize) const override {
        size_t bytesWritten = serializeSnapshotDelta(data_, addedEntities_, removedIds_, 
                                                    updatedEntities_, buffer, bufferSize);
        if (bytesWritten == 0) {
            return error<size_t>("Failed to serialize snapshot delta");
        }
        return ok(bytesWritten);
    }
    
    Result<size_t, std::string> deserialize(const uint8_t* buffer, size_t bufferSize) override {
        // This is a simplified implementation - full implementation would need
        // to parse the variable-length arrays
        return error<size_t>("Snapshot delta deserialization not fully implemented");
    }
    
    std::unique_ptr<IMessage> clone() const override {
        return std::make_unique<SnapshotDeltaMessage>(data_, addedEntities_, removedIds_, updatedEntities_);
    }
    
    // Accessors for entity arrays
    const std::vector<EntityData>& getAddedEntities() const { return addedEntities_; }
    const std::vector<uint32_t>& getRemovedIds() const { return removedIds_; }
    const std::vector<EntityData>& getUpdatedEntities() const { return updatedEntities_; }
    
    void setAddedEntities(const std::vector<EntityData>& entities) { 
        addedEntities_ = entities;
        data_.addedCount = static_cast<uint16_t>(entities.size());
    }
    
    void setRemovedIds(const std::vector<uint32_t>& ids) { 
        removedIds_ = ids;
        data_.removedCount = static_cast<uint16_t>(ids.size());
    }
    
    void setUpdatedEntities(const std::vector<EntityData>& entities) { 
        updatedEntities_ = entities;
        data_.updatedCount = static_cast<uint16_t>(entities.size());
    }
};

/**
 * @brief Message factory implementation
 */
class MessageFactory : public IMessageFactory {
public:
    Result<std::unique_ptr<IMessage>, std::string> 
    createFromBuffer(const uint8_t* buffer, size_t bufferSize) override {
        if (!buffer || bufferSize < sizeof(MessageHeader)) {
            return error<std::unique_ptr<IMessage>>("Invalid buffer");
        }
        
        // Parse header to determine message type
        MessageHeader header;
        if (deserializeHeader(buffer, bufferSize, header) == 0) {
            return error<std::unique_ptr<IMessage>>("Invalid message header");
        }
        
        // Create appropriate message type
        auto messageResult = createMessage(header.type);
        if (!messageResult.is_ok()) {
            return messageResult;
        }
        
        // Deserialize the message
        auto message = std::move(messageResult.value());
        auto deserializeResult = message->deserialize(buffer, bufferSize);
        if (!deserializeResult.is_ok()) {
            return error<std::unique_ptr<IMessage>>(
                "Failed to deserialize message: " + deserializeResult.error());
        }
        
        return ok(std::move(message));
    }
    
    Result<std::unique_ptr<IMessage>, std::string> 
    createMessage(MessageType type) override {
        switch (type) {
            case MessageType::JOIN_REQUEST: {
                JoinRequest data = {};
                data.header.type = MessageType::JOIN_REQUEST;
                data.header.length = sizeof(JoinRequest);
                return ok(std::make_unique<JoinRequestMessage>(data));
            }
            
            case MessageType::JOIN_ACCEPT: {
                JoinAccept data = {};
                data.header.type = MessageType::JOIN_ACCEPT;
                data.header.length = sizeof(JoinAccept);
                return ok(std::make_unique<JoinAcceptMessage>(data));
            }
            
            case MessageType::INPUT: {
                Input data = {};
                data.header.type = MessageType::INPUT;
                data.header.length = sizeof(Input);
                return ok(std::make_unique<InputMessage>(data));
            }
            
            case MessageType::SNAPSHOT_DELTA: {
                SnapshotDelta data = {};
                data.header.type = MessageType::SNAPSHOT_DELTA;
                data.header.length = sizeof(SnapshotDelta);
                return ok(std::make_unique<SnapshotDeltaMessage>(data));
            }
            
            default:
                return error<std::unique_ptr<IMessage>>("Unsupported message type");
        }
    }
    
    bool supportsType(MessageType type) const override {
        return type == MessageType::JOIN_REQUEST ||
               type == MessageType::JOIN_ACCEPT ||
               type == MessageType::INPUT ||
               type == MessageType::SNAPSHOT_DELTA;
    }
};

/**
 * @brief Message serializer implementation
 */
class MessageSerializer : public IMessageSerializer {
private:
    std::unique_ptr<IMessageFactory> factory_;
    
public:
    MessageSerializer() : factory_(std::make_unique<MessageFactory>()) {}
    
    explicit MessageSerializer(std::unique_ptr<IMessageFactory> factory) 
        : factory_(std::move(factory)) {}
    
    Result<size_t, std::string> 
    serializeMessage(const IMessage& message, uint8_t* buffer, size_t bufferSize) override {
        // Validate message first
        auto validationResult = message.validate();
        if (!validationResult.is_ok()) {
            return error<size_t>("Message validation failed: " + validationResult.error());
        }
        
        // Serialize the message
        return message.serialize(buffer, bufferSize);
    }
    
    Result<std::unique_ptr<IMessage>, std::string> 
    deserializeMessage(const uint8_t* buffer, size_t bufferSize) override {
        return factory_->createFromBuffer(buffer, bufferSize);
    }
    
    Result<MessageType, std::string> 
    validateMessageHeader(const uint8_t* buffer, size_t bufferSize) override {
        auto validationResult = MessageUtils::validateMessage(buffer, bufferSize);
        if (!validationResult.isValid) {
            return error<MessageType>(validationResult.errorMessage);
        }
        
        return ok(validationResult.detectedType);
    }
};

} // namespace agar