/**
 * @file test_message_interface.cpp
 * @brief Unit tests for message interface implementations
 * 
 * Tests the IMessage interface and concrete implementations to ensure
 * type-safe message handling works correctly.
 */

#include <catch2/catch_test_macros.hpp>
#include "../src/network/protocol/protocol.hpp"
#include <vector>
#include <memory>

using namespace agar;

TEST_CASE("Message interface basic functionality", "[message][interface]") {
    
    SECTION("JoinRequestMessage creation and validation") {
        JoinRequest data = createJoinRequest("TestPlayer");
        JoinRequestMessage message(data);
        
        REQUIRE(message.getType() == MessageType::JOIN_REQUEST);
        REQUIRE(message.getSize() == sizeof(JoinRequest));
        
        auto validationResult = message.validate();
        REQUIRE(validationResult.is_ok());
    }
    
    SECTION("JoinAcceptMessage creation and validation") {
        JoinAccept data = createJoinAccept(12345, 1000, 800);
        JoinAcceptMessage message(data);
        
        REQUIRE(message.getType() == MessageType::JOIN_ACCEPT);
        REQUIRE(message.getSize() == sizeof(JoinAccept));
        
        auto validationResult = message.validate();
        REQUIRE(validationResult.is_ok());
    }
    
    SECTION("InputMessage creation and validation") {
        Vec2 direction(0.5f, 0.3f);
        Input data = createInput(100, direction);
        InputMessage message(data);
        
        REQUIRE(message.getType() == MessageType::INPUT);
        REQUIRE(message.getSize() == sizeof(Input));
        
        auto validationResult = message.validate();
        REQUIRE(validationResult.is_ok());
    }
    
    SECTION("Message serialization and deserialization") {
        // Test with JoinRequest
        JoinRequest data = createJoinRequest("TestPlayer");
        JoinRequestMessage message(data);
        
        std::vector<uint8_t> buffer(1024);
        
        // Serialize
        auto serializeResult = message.serialize(buffer.data(), buffer.size());
        REQUIRE(serializeResult.is_ok());
        
        size_t bytesWritten = serializeResult.value();
        REQUIRE(bytesWritten == sizeof(JoinRequest));
        
        // Deserialize
        JoinRequestMessage newMessage(JoinRequest{});
        auto deserializeResult = newMessage.deserialize(buffer.data(), bytesWritten);
        REQUIRE(deserializeResult.is_ok());
        
        // Verify data matches
        REQUIRE(std::string(newMessage.getData().playerName) == "TestPlayer");
    }
}

TEST_CASE("Message factory functionality", "[message][factory]") {
    
    SECTION("Create messages by type") {
        MessageFactory factory;
        
        // Test all supported types
        auto joinRequestResult = factory.createMessage(MessageType::JOIN_REQUEST);
        REQUIRE(joinRequestResult.is_ok());
        REQUIRE(joinRequestResult.value()->getType() == MessageType::JOIN_REQUEST);
        
        auto joinAcceptResult = factory.createMessage(MessageType::JOIN_ACCEPT);
        REQUIRE(joinAcceptResult.is_ok());
        REQUIRE(joinAcceptResult.value()->getType() == MessageType::JOIN_ACCEPT);
        
        auto inputResult = factory.createMessage(MessageType::INPUT);
        REQUIRE(inputResult.is_ok());
        REQUIRE(inputResult.value()->getType() == MessageType::INPUT);
        
        auto snapshotResult = factory.createMessage(MessageType::SNAPSHOT_DELTA);
        REQUIRE(snapshotResult.is_ok());
        REQUIRE(snapshotResult.value()->getType() == MessageType::SNAPSHOT_DELTA);
    }
    
    SECTION("Factory supports all message types") {
        MessageFactory factory;
        
        REQUIRE(factory.supportsType(MessageType::JOIN_REQUEST));
        REQUIRE(factory.supportsType(MessageType::JOIN_ACCEPT));
        REQUIRE(factory.supportsType(MessageType::INPUT));
        REQUIRE(factory.supportsType(MessageType::SNAPSHOT_DELTA));
    }
    
    SECTION("Create message from buffer") {
        MessageFactory factory;
        
        // Create a join request message
        JoinRequest data = createJoinRequest("TestPlayer");
        std::vector<uint8_t> buffer(sizeof(JoinRequest));
        
        size_t bytesWritten = serializeJoinRequest(data, buffer.data(), buffer.size());
        REQUIRE(bytesWritten > 0);
        
        // Create message from buffer
        auto messageResult = factory.createFromBuffer(buffer.data(), bytesWritten);
        REQUIRE(messageResult.is_ok());
        
        auto message = std::move(messageResult.value());
        REQUIRE(message->getType() == MessageType::JOIN_REQUEST);
        
        // Validate the message
        auto validationResult = message->validate();
        REQUIRE(validationResult.is_ok());
    }
}

TEST_CASE("Message serializer functionality", "[message][serializer]") {
    
    SECTION("Serialize message with validation") {
        MessageSerializer serializer;
        
        JoinRequest data = createJoinRequest("TestPlayer");
        JoinRequestMessage message(data);
        
        std::vector<uint8_t> buffer(1024);
        
        auto result = serializer.serializeMessage(message, buffer.data(), buffer.size());
        REQUIRE(result.is_ok());
        REQUIRE(result.value() == sizeof(JoinRequest));
    }
    
    SECTION("Deserialize message with validation") {
        MessageSerializer serializer;
        
        // Create and serialize a message
        JoinRequest data = createJoinRequest("TestPlayer");
        std::vector<uint8_t> buffer(sizeof(JoinRequest));
        
        size_t bytesWritten = serializeJoinRequest(data, buffer.data(), buffer.size());
        REQUIRE(bytesWritten > 0);
        
        // Deserialize using serializer
        auto messageResult = serializer.deserializeMessage(buffer.data(), bytesWritten);
        REQUIRE(messageResult.is_ok());
        
        auto message = std::move(messageResult.value());
        REQUIRE(message->getType() == MessageType::JOIN_REQUEST);
    }
    
    SECTION("Validate message header") {
        MessageSerializer serializer;
        
        // Create a valid message buffer
        JoinRequest data = createJoinRequest("TestPlayer");
        std::vector<uint8_t> buffer(sizeof(JoinRequest));
        
        size_t bytesWritten = serializeJoinRequest(data, buffer.data(), buffer.size());
        REQUIRE(bytesWritten > 0);
        
        // Validate header
        auto headerResult = serializer.validateMessageHeader(buffer.data(), bytesWritten);
        REQUIRE(headerResult.is_ok());
        REQUIRE(headerResult.value() == MessageType::JOIN_REQUEST);
    }
}

TEST_CASE("Message cloning functionality", "[message][clone]") {
    
    SECTION("Clone preserves message data") {
        JoinRequest data = createJoinRequest("TestPlayer");
        JoinRequestMessage original(data);
        
        auto clone = original.clone();
        
        REQUIRE(clone->getType() == original.getType());
        REQUIRE(clone->getSize() == original.getSize());
        
        // Validate clone
        auto validationResult = clone->validate();
        REQUIRE(validationResult.is_ok());
    }
}

TEST_CASE("Message validation edge cases", "[message][validation]") {
    
    SECTION("Invalid message data fails validation") {
        JoinRequest data = {};
        data.header.type = MessageType::JOIN_REQUEST;
        data.header.length = sizeof(JoinRequest);
        // playerName is empty, should fail validation
        
        JoinRequestMessage message(data);
        auto validationResult = message.validate();
        REQUIRE(!validationResult.is_ok());
    }
    
    SECTION("Message utils validation") {
        // Test with valid buffer
        JoinRequest data = createJoinRequest("TestPlayer");
        std::vector<uint8_t> buffer(sizeof(JoinRequest));
        
        size_t bytesWritten = serializeJoinRequest(data, buffer.data(), buffer.size());
        REQUIRE(bytesWritten > 0);
        
        auto validationResult = MessageUtils::validateMessage(buffer.data(), bytesWritten);
        REQUIRE(validationResult.isValid);
        REQUIRE(validationResult.detectedType == MessageType::JOIN_REQUEST);
        
        // Test expected message sizes
        REQUIRE(MessageUtils::getExpectedMessageSize(MessageType::JOIN_REQUEST) > 0);
        REQUIRE(MessageUtils::getExpectedMessageSize(MessageType::JOIN_ACCEPT) > 0);
        REQUIRE(MessageUtils::getExpectedMessageSize(MessageType::INPUT) > 0);
        REQUIRE(MessageUtils::getExpectedMessageSize(MessageType::SNAPSHOT_DELTA) > 0);
        
        // Test variable length detection
        REQUIRE(!MessageUtils::isVariableLengthMessage(MessageType::JOIN_REQUEST));
        REQUIRE(!MessageUtils::isVariableLengthMessage(MessageType::JOIN_ACCEPT));
        REQUIRE(!MessageUtils::isVariableLengthMessage(MessageType::INPUT));
        REQUIRE(MessageUtils::isVariableLengthMessage(MessageType::SNAPSHOT_DELTA));
    }
}