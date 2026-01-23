/**
 * @file tick_scheduler.hpp
 * @brief Tick scheduling and timing management component
 * 
 * Handles precise timing, tick scheduling, and rate management
 * for the game server's main loop.
 */

#pragma once

#include "agar_server/result.hpp"
#include <boost/asio.hpp>
#include <chrono>
#include <functional>
#include <atomic>
#include <mutex>
#include <vector>

namespace agar {

/**
 * @brief Tick timing statistics
 */
struct TickTimingStats {
    uint64_t tickNumber = 0;
    std::chrono::microseconds processingTime{0};
    std::chrono::microseconds targetTime{50000}; // 50ms for 20Hz
    bool onTime = true;
    float actualTickRate = 0.0f;
    
    void reset() {
        processingTime = std::chrono::microseconds{0};
        onTime = true;
    }
};

/**
 * @brief Interface for tick scheduling and timing management
 */
class ITickScheduler {
public:
    using TickCallback = std::function<void()>;
    
    virtual ~ITickScheduler() = default;
    
    /**
     * @brief Start the tick scheduler
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> start() = 0;
    
    /**
     * @brief Stop the tick scheduler
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> stop() = 0;
    
    /**
     * @brief Check if scheduler is running
     */
    virtual bool isRunning() const = 0;
    
    /**
     * @brief Pause/resume tick processing
     */
    virtual void setPaused(bool paused) = 0;
    
    /**
     * @brief Check if paused
     */
    virtual bool isPaused() const = 0;
    
    /**
     * @brief Set tick callback function
     */
    virtual void setTickCallback(TickCallback callback) = 0;
    
    /**
     * @brief Set tick rate
     * @param tickRate Rate in Hz
     * @return Result indicating success or error
     */
    virtual Result<void, std::string> setTickRate(uint32_t tickRate) = 0;
    
    /**
     * @brief Get current tick rate
     */
    virtual uint32_t getTickRate() const = 0;
    
    /**
     * @brief Get timing statistics
     */
    virtual TickTimingStats getTimingStats() const = 0;
    
    /**
     * @brief Get average tick time over recent ticks
     */
    virtual std::chrono::microseconds getAverageTickTime(size_t tickCount = 100) const = 0;
};

/**
 * @brief Tick scheduler configuration
 */
struct TickSchedulerConfig {
    uint32_t tickRate = 20;                    // Hz (ticks per second)
    bool enableTimingStats = true;             // Enable timing statistics collection
    size_t maxTimingHistory = 1000;           // Maximum timing samples to keep
    
    bool isValid() const {
        return tickRate >= 1 && tickRate <= 1000 &&
               maxTimingHistory > 0 && maxTimingHistory <= 10000;
    }
};

/**
 * @brief High-precision tick scheduler implementation
 * 
 * Provides precise timing for game server ticks using Boost.Asio timers.
 * Handles rate management, timing statistics, and callback execution.
 */
class TickScheduler : public ITickScheduler {
public:
    /**
     * @brief Create tick scheduler
     * @param ioContext Boost.Asio IO context
     * @param config Scheduler configuration
     */
    explicit TickScheduler(boost::asio::io_context& ioContext, 
                          const TickSchedulerConfig& config = {});
    
    ~TickScheduler() override;
    
    // ITickScheduler implementation
    Result<void, std::string> start() override;
    Result<void, std::string> stop() override;
    bool isRunning() const override { return running_; }
    void setPaused(bool paused) override { paused_ = paused; }
    bool isPaused() const override { return paused_; }
    void setTickCallback(TickCallback callback) override { tickCallback_ = callback; }
    Result<void, std::string> setTickRate(uint32_t tickRate) override;
    uint32_t getTickRate() const override { return config_.tickRate; }
    TickTimingStats getTimingStats() const override;
    std::chrono::microseconds getAverageTickTime(size_t tickCount = 100) const override;
    
    /**
     * @brief Notify scheduler that tick processing started
     */
    void notifyTickStart();
    
    /**
     * @brief Notify scheduler that tick processing completed
     */
    void notifyTickComplete();

private:
    // Configuration and context
    boost::asio::io_context& ioContext_;
    TickSchedulerConfig config_;
    
    // Timing and scheduling
    std::unique_ptr<boost::asio::steady_timer> tickTimer_;
    std::chrono::steady_clock::time_point lastTickTime_;
    std::chrono::steady_clock::time_point currentTickStart_;
    std::chrono::microseconds tickInterval_;
    
    // State management
    std::atomic<bool> running_{false};
    std::atomic<bool> paused_{false};
    
    // Statistics
    mutable TickTimingStats currentStats_;
    std::vector<std::chrono::microseconds> recentTickTimes_;
    mutable std::mutex statsMutex_;
    
    // Callback
    TickCallback tickCallback_;
    
    // Private methods
    
    /**
     * @brief Execute a single tick cycle
     */
    void executeTick();
    
    /**
     * @brief Schedule the next tick
     */
    void scheduleNextTick();
    
    /**
     * @brief Calculate tick interval from rate
     */
    std::chrono::microseconds calculateTickInterval(uint32_t tickRate) const;
    
    /**
     * @brief Update timing statistics
     */
    void updateTimingStats(std::chrono::microseconds processingTime);
    
    /**
     * @brief Check if tick processing is on schedule
     */
    bool isTickOnTime(std::chrono::microseconds processingTime) const;
    
    /**
     * @brief Validate configuration
     */
    bool validateConfig() const;
};

} // namespace agar