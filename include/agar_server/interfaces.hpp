/**
 * @file interfaces.hpp
 * @brief Core interfaces for dependency inversion and testability.
 *
 * Defines the abstract contracts that server components implement:
 *   - IWorldManager  — world state, entity lifecycle, spatial queries
 *   - INetworkServer — connections, message routing, event callbacks
 *   - IConfigurationManager — config loading, validation, hot-reload
 *   - IEntity         — game entity properties and per-tick update
 *   - IMessage        — network message serialization / validation
 *   - ILogger         — structured logging with severity levels
 *
 * All interfaces use the Result<T,E> pattern for error handling (no exceptions).
 * Types (Vec2, BoundingBox, EntityType, ClientId) come from shared/types.hpp
 * via data_types.hpp.
 *
 * @see result.hpp      — Result<T,E> implementation
 * @see data_types.hpp  — fundamental types re-exported from shared/types.hpp
 * @see di_container.hpp — DI container that wires these interfaces
 */

#pragma once

#include "result.hpp"
#include "data_types.hpp"
#include "config/server_config.hpp"
#include <memory>
#include <vector>
#include <string>
#include <functional>

namespace agar {

// Forward declarations for interface parameters
class IEntity;
class IMessage;

/**
 * @brief Interface for world state management and entity operations
 * 
 * Manages the game world state, entity lifecycle, and spatial queries.
 * Provides thread-safe operations for concurrent access.
 */
class IWorldManager {
public:
    virtual ~IWorldManager() = default;
    
    /**
     * @brief Update world state for one game tick
     * @param delta_time Time elapsed since last update in seconds
     * @return Result indicating success or error details
     */
    virtual Result<void> update(float delta_time) = 0;
    
    /**
     * @brief Add entity to the world
     * @param entity Unique pointer to entity (ownership transferred)
     * @return Result containing EntityId on success, error on failure
     */
    virtual Result<EntityId> add_entity(std::unique_ptr<IEntity> entity) = 0;
    
    /**
     * @brief Remove entity from the world
     * @param id Entity identifier to remove
     * @return Result indicating success or error details
     */
    virtual Result<void> remove_entity(EntityId id) = 0;
    
    /**
     * @brief Get entities within a specific area
     * @param area Bounding box defining the query area
     * @return Vector of entity pointers (non-owning)
     */
    virtual std::vector<IEntity*> get_entities_in_area(const BoundingBox& area) = 0;
    
    /**
     * @brief Get entity by ID
     * @param id Entity identifier
     * @return Pointer to entity if found, nullptr otherwise
     */
    virtual IEntity* get_entity(EntityId id) = 0;
    
    /**
     * @brief Get all entities of a specific type
     * @param type Entity type to filter by
     * @return Vector of entity pointers matching the type
     */
    virtual std::vector<IEntity*> get_entities_by_type(EntityType type) = 0;
    
    /**
     * @brief Get current entity count
     * @return Total number of entities in the world
     */
    virtual size_t get_entity_count() const = 0;
    
    /**
     * @brief Check if world is within entity limits
     * @return true if more entities can be added
     */
    virtual bool can_add_entity() const = 0;
    
    /**
     * @brief Get world boundaries
     * @return Bounding box representing world limits
     */
    virtual BoundingBox get_world_bounds() const = 0;
};

/**
 * @brief Interface for network server operations
 * 
 * Manages client connections, message routing, and network events.
 * Provides asynchronous operations with proper error handling.
 */
class INetworkServer {
public:
    virtual ~INetworkServer() = default;
    
    /**
     * @brief Start the network server
     * @param config Server configuration parameters
     * @return Result indicating success or error details
     */
    virtual Result<void> start(const ServerConfig& config) = 0;
    
    /**
     * @brief Stop the network server gracefully
     * @return Result indicating success or error details
     */
    virtual Result<void> stop() = 0;
    
    /**
     * @brief Check if server is currently running
     * @return true if server is active and accepting connections
     */
    virtual bool is_running() const = 0;
    
    /**
     * @brief Broadcast message to all connected clients
     * @param message Message to broadcast
     * @return Result indicating success or error details
     */
    virtual Result<void> broadcast_message(const IMessage& message) = 0;
    
    /**
     * @brief Send message to specific client
     * @param client_id Target client identifier
     * @param message Message to send
     * @return Result indicating success or error details
     */
    virtual Result<void> send_to_client(ClientId client_id, const IMessage& message) = 0;
    
    /**
     * @brief Get list of connected client IDs
     * @return Vector of currently connected client identifiers
     */
    virtual std::vector<ClientId> get_connected_clients() const = 0;
    
    /**
     * @brief Get current connection count
     * @return Number of active client connections
     */
    virtual size_t get_connection_count() const = 0;
    
    /**
     * @brief Disconnect a specific client
     * @param client_id Client to disconnect
     * @param reason Reason for disconnection (for logging)
     * @return Result indicating success or error details
     */
    virtual Result<void> disconnect_client(ClientId client_id, const std::string& reason = "") = 0;
    
    /**
     * @brief Set callback for new client connections
     * @param callback Function to call when client connects
     */
    virtual void set_connection_callback(std::function<void(ClientId)> callback) = 0;
    
    /**
     * @brief Set callback for client disconnections
     * @param callback Function to call when client disconnects
     */
    virtual void set_disconnection_callback(std::function<void(ClientId)> callback) = 0;
    
    /**
     * @brief Set callback for incoming messages
     * @param callback Function to call when message received
     */
    virtual void set_message_callback(std::function<void(ClientId, const IMessage&)> callback) = 0;
};

/**
 * @brief Interface for configuration management
 * 
 * Handles loading, validation, and access to server and game configuration.
 * Supports multiple configuration sources with proper validation.
 */
class IConfigurationManager {
public:
    virtual ~IConfigurationManager() = default;
    
    /**
     * @brief Load configuration from file
     * @param filename Path to configuration file
     * @return Result indicating success or error details
     */
    virtual Result<void> load_from_file(const std::string& filename) = 0;
    
    /**
     * @brief Load configuration from command line arguments
     * @param argc Argument count
     * @param argv Argument values
     * @return Result indicating success or error details
     */
    virtual Result<void> load_from_args(int argc, char* argv[]) = 0;
    
    /**
     * @brief Validate current configuration
     * @return Result indicating success or validation errors
     */
    virtual Result<void> validate() const = 0;
    
    /**
     * @brief Get server configuration
     * @return Result containing ServerConfig on success, error on failure
     */
    virtual Result<ServerConfig> get_server_config() const = 0;
    
    /**
     * @brief Get game configuration
     * @return Result containing GameConfig on success, error on failure
     */
    virtual Result<GameConfig> get_game_config() const = 0;
    
    /**
     * @brief Check if configuration has been loaded
     * @return true if configuration is loaded and valid
     */
    virtual bool is_loaded() const = 0;
    
    /**
     * @brief Reload configuration from the last loaded source
     * @return Result indicating success or error details
     */
    virtual Result<void> reload() = 0;
    
    /**
     * @brief Save current configuration to file
     * @param filename Output file path
     * @return Result indicating success or error details
     */
    virtual Result<void> save_to_file(const std::string& filename) const = 0;
    
    /**
     * @brief Get configuration summary for logging
     * @return Human-readable configuration summary
     */
    virtual std::string get_summary() const = 0;
};

/**
 * @brief Interface for game entities
 * 
 * Defines the contract that all game entities must implement.
 * Provides basic properties and operations for entity management.
 */
class IEntity {
public:
    virtual ~IEntity() = default;
    
    /**
     * @brief Get the unique identifier for this entity
     * @return Entity identifier
     */
    virtual EntityId get_id() const = 0;
    
    /**
     * @brief Get the current position of this entity
     * @return Position vector in world coordinates
     */
    virtual Vec2 get_position() const = 0;
    
    /**
     * @brief Set the position of this entity
     * @param position New position in world coordinates
     */
    virtual void set_position(const Vec2& position) = 0;
    
    /**
     * @brief Get the radius of this entity for collision detection
     * @return Radius in world units
     */
    virtual float get_radius() const = 0;
    
    /**
     * @brief Get the type of this entity
     * @return EntityType enumeration value
     */
    virtual EntityType get_type() const = 0;
    
    /**
     * @brief Check if this entity is valid and active
     * @return true if entity is in a valid state
     */
    virtual bool is_valid() const = 0;
    
    /**
     * @brief Update entity state for one game tick
     * @param delta_time Time elapsed since last update in seconds
     * @return Result indicating success or error details
     */
    virtual Result<void> update(float delta_time) = 0;
};

/**
 * @brief Interface for network messages
 * 
 * Defines the contract for all network messages in the protocol.
 * Provides serialization and type identification capabilities.
 */
class IMessage {
public:
    virtual ~IMessage() = default;
    
    /**
     * @brief Get the type of this message
     * @return MessageType enumeration value
     */
    virtual MessageType get_type() const = 0;
    
    /**
     * @brief Get the sequence number of this message
     * @return Sequence number for ordering and acknowledgment
     */
    virtual uint32_t get_sequence() const = 0;
    
    /**
     * @brief Set the sequence number of this message
     * @param sequence New sequence number
     */
    virtual void set_sequence(uint32_t sequence) = 0;
    
    /**
     * @brief Serialize message to binary format
     * @param buffer Output buffer for serialized data
     * @param buffer_size Size of the output buffer
     * @return Result containing bytes written on success, error on failure
     */
    virtual Result<size_t> serialize(uint8_t* buffer, size_t buffer_size) const = 0;
    
    /**
     * @brief Deserialize message from binary format
     * @param buffer Input buffer containing serialized data
     * @param buffer_size Size of the input buffer
     * @return Result indicating success or error details
     */
    virtual Result<void> deserialize(const uint8_t* buffer, size_t buffer_size) = 0;
    
    /**
     * @brief Get the size required for serialization
     * @return Number of bytes needed to serialize this message
     */
    virtual size_t get_serialized_size() const = 0;
    
    /**
     * @brief Validate message content
     * @return Result indicating success or validation errors
     */
    virtual Result<void> validate() const = 0;
};

/**
 * @brief Interface for logging operations
 * 
 * Provides structured logging capabilities with different severity levels.
 * Supports contextual information for debugging and monitoring.
 */
class ILogger {
public:
    enum class Level {
        DEBUG = 0,
        INFO = 1,
        WARN = 2,
        ERROR = 3,
        FATAL = 4
    };
    
    virtual ~ILogger() = default;
    
    /**
     * @brief Log a message with context
     * @param level Severity level of the message
     * @param message Log message content
     * @param context Additional context information
     */
    virtual void log(Level level, const std::string& message, 
                    const std::string& context = "") = 0;
    
    /**
     * @brief Check if a log level is enabled
     * @param level Log level to check
     * @return true if messages at this level will be logged
     */
    virtual bool is_level_enabled(Level level) const = 0;
    
    /**
     * @brief Set the minimum log level
     * @param level Minimum level to log
     */
    virtual void set_level(Level level) = 0;
};

} // namespace agar