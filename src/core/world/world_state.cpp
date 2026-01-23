/**
 * @file world_state.cpp
 * @brief Implementation of world state management
 */

#include "world_state.hpp"
#include <iostream>
#include <algorithm>
#include <chrono>

namespace agar {

WorldState::WorldState(const WorldConfig& config) 
    : config_(config) {
    
    auto validationResult = validateConfig(config);
    if (!validationResult.isSuccess()) {
        throw std::invalid_argument("Invalid world configuration: " + validationResult.getError());
    }
    
    initializeRNG();
    
    std::cout << "WorldState created: " << config_.width << "x" << config_.height 
              << " with " << config_.pelletCount << " pellets" << std::endl;
}

Result<void, std::string> WorldState::updateConfig(const WorldConfig& config) {
    auto validationResult = validateConfig(config);
    if (!validationResult.isSuccess()) {
        return validationResult;
    }
    
    config_ = config;
    
    std::cout << "WorldState configuration updated" << std::endl;
    return Result<void, std::string>::success();
}

bool WorldState::isValidPosition(const Vec2& position) const {
    return position.x >= 0.0f && position.x <= static_cast<float>(config_.width) &&
           position.y >= 0.0f && position.y <= static_cast<float>(config_.height);
}

Vec2 WorldState::clampToWorldBounds(const Vec2& position) const {
    return Vec2(
        std::clamp(position.x, 0.0f, static_cast<float>(config_.width)),
        std::clamp(position.y, 0.0f, static_cast<float>(config_.height))
    );
}

Vec2 WorldState::generateRandomPosition(float margin) {
    std::lock_guard<std::mutex> lock(rngMutex_);
    
    float minX = margin;
    float maxX = static_cast<float>(config_.width) - margin;
    float minY = margin;
    float maxY = static_cast<float>(config_.height) - margin;
    
    // Ensure valid range
    if (minX >= maxX || minY >= maxY) {
        // Fallback to center if margin is too large
        return getWorldCenter();
    }
    
    std::uniform_real_distribution<float> xDist(minX, maxX);
    std::uniform_real_distribution<float> yDist(minY, maxY);
    
    return Vec2(xDist(rng_), yDist(rng_));
}

WorldStateStats WorldState::getStats() const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    return currentStats_;
}

void WorldState::updateStats(size_t playerCount, size_t pelletCount) {
    std::lock_guard<std::mutex> lock(statsMutex_);
    
    currentStats_.activePlayers = playerCount;
    currentStats_.activePellets = pelletCount;
    currentStats_.totalEntities = playerCount + pelletCount;
    currentStats_.worldUtilization = calculateWorldUtilization(playerCount, pelletCount);
}

Result<void, std::string> WorldState::validateState() const {
    // Validate configuration
    auto configResult = validateConfig(config_);
    if (!configResult.isSuccess()) {
        return configResult;
    }
    
    // Validate statistics consistency
    std::lock_guard<std::mutex> lock(statsMutex_);
    
    if (currentStats_.totalEntities != currentStats_.activePlayers + currentStats_.activePellets) {
        return Result<void, std::string>::failure("Statistics inconsistency: total entities mismatch");
    }
    
    if (currentStats_.worldUtilization < 0.0f || currentStats_.worldUtilization > 1.0f) {
        return Result<void, std::string>::failure("Invalid world utilization value");
    }
    
    return Result<void, std::string>::success();
}

bool WorldState::isPositionValidForEntity(const Vec2& position, float radius, float margin) const {
    if (!isValidPosition(position)) {
        return false;
    }
    
    // Check if entity would fit within world bounds considering radius and margin
    float totalMargin = radius + margin;
    
    return position.x >= totalMargin && 
           position.x <= static_cast<float>(config_.width) - totalMargin &&
           position.y >= totalMargin && 
           position.y <= static_cast<float>(config_.height) - totalMargin;
}

float WorldState::getWorldArea() const {
    return static_cast<float>(config_.width) * static_cast<float>(config_.height);
}

Vec2 WorldState::getWorldCenter() const {
    return Vec2(
        static_cast<float>(config_.width) * 0.5f,
        static_cast<float>(config_.height) * 0.5f
    );
}

// Private methods

Result<void, std::string> WorldState::validateConfig(const WorldConfig& config) const {
    if (!config.isValid()) {
        return Result<void, std::string>::failure("Configuration validation failed");
    }
    
    // Additional validation
    if (config.width < 100 || config.width > 32000) {
        return Result<void, std::string>::failure("World width must be between 100 and 32000");
    }
    
    if (config.height < 100 || config.height > 32000) {
        return Result<void, std::string>::failure("World height must be between 100 and 32000");
    }
    
    if (config.pelletCount < 100 || config.pelletCount > 50000) {
        return Result<void, std::string>::failure("Pellet count must be between 100 and 50000");
    }
    
    if (config.cellSize < 10.0f || config.cellSize > 1000.0f) {
        return Result<void, std::string>::failure("Cell size must be between 10.0 and 1000.0");
    }
    
    if (config.baseMass <= 0.0f || config.baseSpeed <= 0.0f) {
        return Result<void, std::string>::failure("Base mass and speed must be positive");
    }
    
    if (config.pelletMass <= 0.0f || config.pelletRadius <= 0.0f) {
        return Result<void, std::string>::failure("Pellet mass and radius must be positive");
    }
    
    // Check that pellet radius is reasonable for world size
    float minWorldDimension = std::min(static_cast<float>(config.width), static_cast<float>(config.height));
    if (config.pelletRadius > minWorldDimension * 0.1f) {
        return Result<void, std::string>::failure("Pellet radius too large for world size");
    }
    
    return Result<void, std::string>::success();
}

void WorldState::initializeRNG() {
    std::lock_guard<std::mutex> lock(rngMutex_);
    rng_.seed(std::chrono::steady_clock::now().time_since_epoch().count());
}

float WorldState::calculateWorldUtilization(size_t playerCount, size_t pelletCount) const {
    if (playerCount == 0 && pelletCount == 0) {
        return 0.0f;
    }
    
    // Estimate area occupied by entities
    float worldArea = getWorldArea();
    
    // Rough estimation: each player occupies area based on base mass
    // and each pellet occupies area based on pellet radius
    float playerRadius = calculateRadius(config_.baseMass);
    float playerArea = 3.14159f * playerRadius * playerRadius;
    float pelletArea = 3.14159f * config_.pelletRadius * config_.pelletRadius;
    
    float totalOccupiedArea = (playerCount * playerArea) + (pelletCount * pelletArea);
    
    // Add some spacing factor to account for movement and distribution
    totalOccupiedArea *= 2.0f;
    
    float utilization = totalOccupiedArea / worldArea;
    
    // Clamp to valid range
    return std::clamp(utilization, 0.0f, 1.0f);
}

} // namespace agar