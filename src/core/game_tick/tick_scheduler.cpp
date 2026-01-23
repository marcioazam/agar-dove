/**
 * @file tick_scheduler.cpp
 * @brief Implementation of tick scheduling and timing management
 */

#include "tick_scheduler.hpp"
#include <iostream>
#include <algorithm>

namespace agar {

TickScheduler::TickScheduler(boost::asio::io_context& ioContext, 
                            const TickSchedulerConfig& config)
    : ioContext_(ioContext)
    , config_(config)
    , tickTimer_(std::make_unique<boost::asio::steady_timer>(ioContext))
    , lastTickTime_(std::chrono::steady_clock::now())
    , tickInterval_(calculateTickInterval(config.tickRate))
{
    if (!validateConfig()) {
        throw std::invalid_argument("Invalid TickScheduler configuration");
    }
    
    // Initialize statistics
    currentStats_.targetTime = tickInterval_;
    if (config_.enableTimingStats) {
        recentTickTimes_.reserve(config_.maxTimingHistory);
    }
}

TickScheduler::~TickScheduler() {
    if (running_) {
        auto result = stop();
        if (!result.isSuccess()) {
            std::cerr << "Error stopping TickScheduler: " << result.getError() << std::endl;
        }
    }
}

Result<void, std::string> TickScheduler::start() {
    if (running_) {
        return Result<void, std::string>::failure("TickScheduler already running");
    }
    
    if (!tickCallback_) {
        return Result<void, std::string>::failure("No tick callback set");
    }
    
    running_ = true;
    paused_ = false;
    lastTickTime_ = std::chrono::steady_clock::now();
    
    // Reset statistics
    {
        std::lock_guard<std::mutex> lock(statsMutex_);
        currentStats_ = TickTimingStats{};
        currentStats_.targetTime = tickInterval_;
        recentTickTimes_.clear();
    }
    
    // Schedule first tick
    scheduleNextTick();
    
    return Result<void, std::string>::success();
}

Result<void, std::string> TickScheduler::stop() {
    if (!running_) {
        return Result<void, std::string>::success(); // Already stopped
    }
    
    running_ = false;
    
    // Cancel timer
    if (tickTimer_) {
        boost::system::error_code ec;
        tickTimer_->cancel(ec);
        if (ec && ec != boost::asio::error::operation_aborted) {
            return Result<void, std::string>::failure("Error canceling timer: " + ec.message());
        }
    }
    
    return Result<void, std::string>::success();
}

Result<void, std::string> TickScheduler::setTickRate(uint32_t tickRate) {
    if (tickRate < 1 || tickRate > 1000) {
        return Result<void, std::string>::failure("Invalid tick rate: " + std::to_string(tickRate));
    }
    
    config_.tickRate = tickRate;
    tickInterval_ = calculateTickInterval(tickRate);
    
    {
        std::lock_guard<std::mutex> lock(statsMutex_);
        currentStats_.targetTime = tickInterval_;
    }
    
    return Result<void, std::string>::success();
}

TickTimingStats TickScheduler::getTimingStats() const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    return currentStats_;
}

std::chrono::microseconds TickScheduler::getAverageTickTime(size_t tickCount) const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    
    if (recentTickTimes_.empty()) {
        return std::chrono::microseconds{0};
    }
    
    size_t count = std::min(tickCount, recentTickTimes_.size());
    auto start = recentTickTimes_.end() - count;
    
    auto total = std::accumulate(start, recentTickTimes_.end(), 
                                std::chrono::microseconds{0});
    
    return total / count;
}

void TickScheduler::notifyTickStart() {
    currentTickStart_ = std::chrono::steady_clock::now();
}

void TickScheduler::notifyTickComplete() {
    auto tickEnd = std::chrono::steady_clock::now();
    auto processingTime = std::chrono::duration_cast<std::chrono::microseconds>(
        tickEnd - currentTickStart_);
    
    updateTimingStats(processingTime);
}

void TickScheduler::executeTick() {
    if (!running_ || paused_ || !tickCallback_) {
        scheduleNextTick();
        return;
    }
    
    // Update tick number
    {
        std::lock_guard<std::mutex> lock(statsMutex_);
        currentStats_.tickNumber++;
        currentStats_.reset();
    }
    
    // Notify start and execute callback
    notifyTickStart();
    
    try {
        tickCallback_();
    } catch (const std::exception& e) {
        std::cerr << "[TickScheduler] Exception in tick callback: " << e.what() << std::endl;
    }
    
    notifyTickComplete();
    
    // Schedule next tick
    scheduleNextTick();
}

void TickScheduler::scheduleNextTick() {
    if (!running_) {
        return;
    }
    
    // Calculate next tick time
    lastTickTime_ += tickInterval_;
    
    // Set timer for next tick
    tickTimer_->expires_at(lastTickTime_);
    tickTimer_->async_wait([this](const boost::system::error_code& ec) {
        if (!ec && running_) {
            executeTick();
        } else if (ec != boost::asio::error::operation_aborted) {
            std::cerr << "[TickScheduler] Timer error: " << ec.message() << std::endl;
        }
    });
}

std::chrono::microseconds TickScheduler::calculateTickInterval(uint32_t tickRate) const {
    if (tickRate == 0) {
        return std::chrono::microseconds{50000}; // Default 50ms
    }
    
    return std::chrono::microseconds{1000000 / tickRate};
}

void TickScheduler::updateTimingStats(std::chrono::microseconds processingTime) {
    if (!config_.enableTimingStats) {
        return;
    }
    
    std::lock_guard<std::mutex> lock(statsMutex_);
    
    currentStats_.processingTime = processingTime;
    currentStats_.onTime = isTickOnTime(processingTime);
    
    // Update recent tick times
    recentTickTimes_.push_back(processingTime);
    if (recentTickTimes_.size() > config_.maxTimingHistory) {
        recentTickTimes_.erase(recentTickTimes_.begin());
    }
    
    // Calculate actual tick rate
    if (recentTickTimes_.size() >= 10) {
        auto avgTime = std::accumulate(recentTickTimes_.end() - 10, recentTickTimes_.end(),
                                      std::chrono::microseconds{0}) / 10;
        if (avgTime.count() > 0) {
            currentStats_.actualTickRate = 1000000.0f / avgTime.count();
        }
    }
}

bool TickScheduler::isTickOnTime(std::chrono::microseconds processingTime) const {
    // Consider on time if processing took less than 80% of tick interval
    return processingTime < (tickInterval_ * 4 / 5);
}

bool TickScheduler::validateConfig() const {
    return config_.isValid();
}

} // namespace agar