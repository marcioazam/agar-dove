/**
 * @file world_state.hpp
 * @brief World state management component
 * 
 * Handles world configuration, boundaries, and global state management
 * for the game world.
 */

#pragma once

#include "agar_server/result.hpp"
#include "agar_server/vec2.hpp"
#include <cstdint>
#include <mutex>
#include <random>

namespace agar {

/**
 * @brief World configuration parameters
 */
struct WorldConfig {
    uint16_t width = 3000;
    uint16_t height = 3000;
    uint32_t pelletCount = 5000;
    float cellSize = 100.0f;
    float baseMass = 10.0f;
    float baseSpeed = 200.0f;
    float pelletMass = 1.0f;
    float pelletRadius = 3.0f;
    
    // Validation
    bool isValid() const {
        return width >= 100 && width <= 32000 &&
               height >= 100 && height <= 32000 &&
               pelletCount >= 100 && pelletCount <= 50000 &&
               cellSize >= 10.0f && cellSize <= 1000.0f &&
               baseMass > 0.0f && baseSpeed > 0.0f &&
               pelletMass > 0.0f && pelletRadius > 0.0f;
    }
};

/**
 * @brief World state statistics
 */
struct WorldStateStats {
    size_t totalEntities = 0;
    size_t activePlayers = 0;
    size_t activePellets = 0;
    float worldUtilization = 0.0f; // Percentage of world area occupied
    
    void reset() {
        totalEntities = 0;
        activePlayers = 0;
        activePellets = 0;
        worldUtilization = 0.0f;
    }
};

/**
 * @brief Interface for world state management
 */
class IWorldState {
public:
    virtual ~IWorldState() = default;
    
    /**
     * @brief Get world configuration
     */
    virtual const WorldConfig& getConfig() const = 0;
    
    /**
     * @brief Update world configuration
     * @param config New configuration
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> updateConfig(const WorldConfig& config) = 0;
    
    /**
     * @brief Get world boundaries
     */
    virtual Vec2 getWorldMin() const = 0;
    virtual Vec2 getWorldMax() const = 0;
    
    /**
     * @brief Check if position is within world bounds
     * @param position Position to check
     * @return true if position is valid
     */
    virtual bool isValidPosition(const Vec2& position) const = 0;
    
    /**
     * @brief Clamp position to world bounds
     * @param position Position to clamp
     * @return Clamped position
     */
    virtual Vec2 clampToWorldBounds(const Vec2& position) const = 0;
    
    /**
     * @brief Generate random position within world bounds
     * @param margin Margin from edges
     * @return Random valid position
     */
    virtual Vec2 generateRandomPosition(float margin = 10.0f) = 0;
    
    /**
     * @brief Get world state statistics
     */
    virtual WorldStateStats getStats() const = 0;
    
    /**
     * @brief Update statistics
     * @param playerCount Number of active players
     * @param pelletCount Number of active pellets
     */
    virtual void updateStats(size_t playerCount, size_t pelletCount) = 0;
    
    /**
     * @brief Validate world state consistency
     * @return Result indicating validation success or error
     */
    virtual Result<void, std::string> validateState() const = 0;
};

/**
 * @brief World state management implementation
 * 
 * Manages world configuration, boundaries, random position generation,
 * and global world state statistics.
 */
class WorldState : public IWorldState {
public:
    /**
     * @brief Create world state manager
     * @param config Initial world configuration
     */
    explicit WorldState(const WorldConfig& config = {});
    
    ~WorldState() override = default;
    
    // IWorldState implementation
    const WorldConfig& getConfig() const override { return config_; }
    Result<void, std::string> updateConfig(const WorldConfig& config) override;
    Vec2 getWorldMin() const override { return Vec2(0.0f, 0.0f); }
    Vec2 getWorldMax() const override { 
        return Vec2(static_cast<float>(config_.width), static_cast<float>(config_.height)); 
    }
    bool isValidPosition(const Vec2& position) const override;
    Vec2 clampToWorldBounds(const Vec2& position) const override;
    Vec2 generateRandomPosition(float margin = 10.0f) override;
    WorldStateStats getStats() const override;
    void updateStats(size_t playerCount, size_t pelletCount) override;
    Result<void, std::string> validateState() const override;
    
    /**
     * @brief Check if position is occupied by considering entity radius
     * @param position Position to check
     * @param radius Entity radius
     * @param margin Additional margin
     * @return true if position would be valid for entity placement
     */
    bool isPositionValidForEntity(const Vec2& position, float radius, float margin = 0.0f) const;
    
    /**
     * @brief Get world area in square units
     */
    float getWorldArea() const;
    
    /**
     * @brief Get world center position
     */
    Vec2 getWorldCenter() const;

private:
    // Configuration
    WorldConfig config_;
    
    // Statistics
    mutable WorldStateStats currentStats_;
    mutable std::mutex statsMutex_;
    
    // Random number generation
    mutable std::mt19937 rng_;
    mutable std::mutex rngMutex_;
    
    // Private methods
    
    /**
     * @brief Validate configuration
     * @param config Configuration to validate
     * @return Result indicating validation success or error
     */
    Result<void, std::string> validateConfig(const WorldConfig& config) const;
    
    /**
     * @brief Initialize random number generator
     */
    void initializeRNG();
    
    /**
     * @brief Calculate world utilization percentage
     * @param playerCount Number of players
     * @param pelletCount Number of pellets
     * @return Utilization percentage (0.0 to 1.0)
     */
    float calculateWorldUtilization(size_t playerCount, size_t pelletCount) const;
};

} // namespace agar