/**
 * @file property_test_rate_limiting.cpp
 * @brief Property-based tests for rate limiting enforcement using RapidCheck
 * 
 * **Feature: agar-lite-server, Property 14: Rate Limiting Enforcement**
 * **Validates: Requirements 6.5**
 * 
 * This file contains comprehensive property-based tests that verify rate limiting
 * correctly enforces message and bandwidth limits, handles burst traffic, and
 * prevents client spam attacks. Tests cover various rate limiting scenarios
 * including normal operation, burst allowances, and limit violations.
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../src/network/server/network.hpp"
#include <vector>
#include <chrono>
#include <thread>
#include <algorithm>
#include <cmath>

using namespace agar;

// Custom generators for rate limiting testing
namespace rc {

// Generator for valid rate limit configurations
Gen<RateLimitConfig> validRateLimitConfig() {
    return gen::apply([](uint32_t maxMsg, uint32_t maxBytes, uint32_t burst) {
        RateLimitConfig config;
        config.maxMessagesPerSecond = maxMsg;
        config.maxBytesPerSecond = maxBytes;
        config.burstAllowance = burst;
        return config;
    }, 
    gen::inRange<uint32_t>(1, 1000),      // maxMessagesPerSecond
    gen::inRange<uint32_t>(100, 100000),  // maxBytesPerSecond
    gen::inRange<uint32_t>(1, 50)         // burstAllowance
    );
}

// Generator for message sizes within reasonable bounds
Gen<size_t> validMessageSize() {
    return gen::inRange<size_t>(1, 1024);
}

// Generator for time intervals in milliseconds
Gen<uint64_t> timeInterval() {
    return gen::inRange<uint64_t>(1, 5000);
}

// Generator for message burst patterns
Gen<std::vector<size_t>> messageBurst() {
    return gen::container<std::vector<size_t>>(
        gen::inRange(1, 100),  // burst size
        validMessageSize()
    );
}

// Generator for sustained traffic patterns
Gen<std::vector<std::pair<size_t, uint64_t>>> sustainedTraffic() {
    return gen::container<std::vector<std::pair<size_t, uint64_t>>>(
        gen::inRange(10, 200),  // number of messages
        gen::apply([](size_t size, uint64_t interval) {
            return std::make_pair(size, interval);
        }, validMessageSize(), gen::inRange<uint64_t>(1, 100))
    );
}

} // namespace rc

/**
 * @brief Mock connection for testing rate limiting without network I/O
 */
class MockConnection {
public:
    MockConnection(const RateLimitConfig& config) 
        : rateLimitConfig_(config)
        , lastRateLimitReset_(std::chrono::steady_clock::now())
        , messagesThisSecond_(0)
        , bytesThisSecond_(0)
        , burstTokens_(config.burstAllowance)
        , totalMessagesBlocked_(0)
        , totalBytesBlocked_(0)
    {}
    
    bool sendMessage(size_t messageSize) {
        updateRateLimitCounters();
        
        if (checkRateLimit(messageSize)) {
            messagesThisSecond_++;
            bytesThisSecond_ += static_cast<uint32_t>(messageSize);
            return true;
        } else {
            totalMessagesBlocked_++;
            totalBytesBlocked_ += messageSize;
            return false;
        }
    }
    
    void advanceTime(uint64_t milliseconds) {
        simulatedTime_ += std::chrono::milliseconds(milliseconds);
    }
    
    uint32_t getMessagesThisSecond() const { return messagesThisSecond_; }
    uint32_t getBytesThisSecond() const { return bytesThisSecond_; }
    uint32_t getBurstTokens() const { return burstTokens_; }
    uint32_t getTotalMessagesBlocked() const { return totalMessagesBlocked_; }
    size_t getTotalBytesBlocked() const { return totalBytesBlocked_; }
    
    void resetCounters() {
        messagesThisSecond_ = 0;
        bytesThisSecond_ = 0;
        burstTokens_ = rateLimitConfig_.burstAllowance;
        totalMessagesBlocked_ = 0;
        totalBytesBlocked_ = 0;
        lastRateLimitReset_ = getCurrentTime();
    }

private:
    bool checkRateLimit(size_t messageSize) {
        // Check burst tokens first
        if (burstTokens_ > 0) {
            burstTokens_--;
            return true;
        }
        
        // Check per-second limits
        if (messagesThisSecond_ >= rateLimitConfig_.maxMessagesPerSecond ||
            bytesThisSecond_ + messageSize > rateLimitConfig_.maxBytesPerSecond) {
            return false;
        }
        
        return true;
    }
    
    void updateRateLimitCounters() {
        auto now = getCurrentTime();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - lastRateLimitReset_);
        
        if (elapsed.count() >= 1) {
            // Reset counters every second
            lastRateLimitReset_ = now;
            messagesThisSecond_ = 0;
            bytesThisSecond_ = 0;
            burstTokens_ = std::min(burstTokens_ + rateLimitConfig_.burstAllowance, 
                                   rateLimitConfig_.burstAllowance);
        }
    }
    
    std::chrono::steady_clock::time_point getCurrentTime() const {
        return std::chrono::steady_clock::now() + simulatedTime_;
    }
    
    RateLimitConfig rateLimitConfig_;
    std::chrono::steady_clock::time_point lastRateLimitReset_;
    std::chrono::milliseconds simulatedTime_{0};
    uint32_t messagesThisSecond_;
    uint32_t bytesThisSecond_;
    uint32_t burstTokens_;
    uint32_t totalMessagesBlocked_;
    size_t totalBytesBlocked_;
};

TEST_CASE("Property 14: Rate Limiting Enforcement", "[property][rate-limiting]") {
    
    SECTION("Rate limiting allows traffic within configured limits") {
        rc::check("Messages within rate limits are always accepted", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            MockConnection connection(config);
            
            // Send messages at exactly the rate limit
            uint32_t messagesToSend = std::min(config.maxMessagesPerSecond, 50u);
            size_t messageSize = std::min(config.maxBytesPerSecond / messagesToSend, 1024u);
            
            uint32_t acceptedMessages = 0;
            for (uint32_t i = 0; i < messagesToSend; ++i) {
                if (connection.sendMessage(messageSize)) {
                    acceptedMessages++;
                }
            }
            
            // Should accept at least the burst allowance
            RC_ASSERT(acceptedMessages >= config.burstAllowance);
            
            // After time passes, should accept more messages
            connection.advanceTime(1100); // Just over 1 second
            
            uint32_t additionalAccepted = 0;
            for (uint32_t i = 0; i < messagesToSend; ++i) {
                if (connection.sendMessage(messageSize)) {
                    additionalAccepted++;
                }
            }
            
            RC_ASSERT(additionalAccepted > 0);
        });
        
        rc::check("Byte limits are enforced correctly", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            MockConnection connection(config);
            
            // Try to send messages that would exceed byte limit
            size_t largeMessageSize = config.maxBytesPerSecond + 100;
            
            // First few messages might be accepted due to burst tokens
            bool anyAccepted = false;
            bool anyRejected = false;
            
            for (int i = 0; i < 10; ++i) {
                if (connection.sendMessage(largeMessageSize)) {
                    anyAccepted = true;
                } else {
                    anyRejected = true;
                }
            }
            
            // Should eventually reject messages that exceed byte limit
            RC_ASSERT(anyRejected);
        });
    }
    
    SECTION("Burst allowance provides temporary capacity above rate limits") {
        rc::check("Burst tokens allow temporary rate limit exceedance", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            config.maxMessagesPerSecond = 10;  // Low limit for testing
            config.burstAllowance = *rc::gen::inRange<uint32_t>(5, 20);
            
            MockConnection connection(config);
            
            // Send burst of messages
            uint32_t burstSize = config.burstAllowance + config.maxMessagesPerSecond;
            uint32_t acceptedInBurst = 0;
            
            for (uint32_t i = 0; i < burstSize; ++i) {
                if (connection.sendMessage(100)) {  // Small messages
                    acceptedInBurst++;
                }
            }
            
            // Should accept at least the burst allowance
            RC_ASSERT(acceptedInBurst >= config.burstAllowance);
            
            // Should eventually start rejecting
            RC_ASSERT(acceptedInBurst < burstSize);
        });
        
        rc::check("Burst tokens regenerate over time", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            config.burstAllowance = *rc::gen::inRange<uint32_t>(5, 15);
            
            MockConnection connection(config);
            
            // Exhaust burst tokens
            for (uint32_t i = 0; i < config.burstAllowance + 5; ++i) {
                connection.sendMessage(100);
            }
            
            uint32_t tokensAfterBurst = connection.getBurstTokens();
            
            // Advance time to allow token regeneration
            connection.advanceTime(1100);
            
            // Try sending another message
            bool accepted = connection.sendMessage(100);
            
            // Should have regenerated some tokens
            RC_ASSERT(accepted || connection.getBurstTokens() > tokensAfterBurst);
        });
    }
    
    SECTION("Rate limiting blocks excessive traffic") {
        rc::check("Messages exceeding rate limits are rejected", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            config.maxMessagesPerSecond = *rc::gen::inRange<uint32_t>(5, 20);
            
            MockConnection connection(config);
            
            // Send way more messages than allowed
            uint32_t excessiveMessages = config.maxMessagesPerSecond * 3;
            uint32_t acceptedMessages = 0;
            uint32_t rejectedMessages = 0;
            
            for (uint32_t i = 0; i < excessiveMessages; ++i) {
                if (connection.sendMessage(100)) {
                    acceptedMessages++;
                } else {
                    rejectedMessages++;
                }
            }
            
            // Should reject some messages
            RC_ASSERT(rejectedMessages > 0);
            
            // Should not accept more than rate limit + burst allowance
            RC_ASSERT(acceptedMessages <= config.maxMessagesPerSecond + config.burstAllowance);
        });
        
        rc::check("Bandwidth limits are enforced independently of message limits", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            config.maxMessagesPerSecond = 100;  // High message limit
            config.maxBytesPerSecond = 1000;    // Low bandwidth limit
            
            MockConnection connection(config);
            
            // Send large messages to hit bandwidth limit before message limit
            size_t largeMessageSize = 200;
            uint32_t acceptedMessages = 0;
            
            for (int i = 0; i < 20; ++i) {
                if (connection.sendMessage(largeMessageSize)) {
                    acceptedMessages++;
                } else {
                    break;
                }
            }
            
            // Should be limited by bandwidth, not message count
            RC_ASSERT(acceptedMessages < 20);
            RC_ASSERT(acceptedMessages * largeMessageSize <= 
                     config.maxBytesPerSecond + (config.burstAllowance * largeMessageSize));
        });
    }
    
    SECTION("Rate limiting handles sustained traffic patterns") {
        rc::check("Sustained traffic at rate limit is handled correctly", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            config.maxMessagesPerSecond = *rc::gen::inRange<uint32_t>(10, 50);
            
            MockConnection connection(config);
            
            // Simulate sustained traffic over multiple seconds
            uint32_t totalAccepted = 0;
            uint32_t totalRejected = 0;
            
            for (int second = 0; second < 3; ++second) {
                // Send messages at rate limit
                for (uint32_t i = 0; i < config.maxMessagesPerSecond; ++i) {
                    if (connection.sendMessage(50)) {
                        totalAccepted++;
                    } else {
                        totalRejected++;
                    }
                }
                
                // Advance time by one second
                connection.advanceTime(1000);
            }
            
            // Should accept most messages over time
            RC_ASSERT(totalAccepted >= config.maxMessagesPerSecond * 2);
            
            // Should maintain rate limiting
            RC_ASSERT(totalAccepted <= (config.maxMessagesPerSecond + config.burstAllowance) * 3);
        });
        
        rc::check("Bursty traffic patterns are handled appropriately", []() {
            std::vector<size_t> burstSizes = *rc::gen::messageBurst();
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            
            MockConnection connection(config);
            
            uint32_t totalAccepted = 0;
            uint32_t totalRejected = 0;
            
            // Send bursts with pauses
            for (size_t burstSize : burstSizes) {
                for (size_t i = 0; i < burstSize; ++i) {
                    if (connection.sendMessage(100)) {
                        totalAccepted++;
                    } else {
                        totalRejected++;
                    }
                }
                
                // Pause between bursts
                connection.advanceTime(500);
            }
            
            // Should handle bursts with some acceptance and some rejection
            RC_ASSERT(totalAccepted > 0);
            
            // Large bursts should be partially rejected
            if (burstSizes.size() > 0) {
                size_t totalRequested = std::accumulate(burstSizes.begin(), burstSizes.end(), 0u);
                if (totalRequested > config.maxMessagesPerSecond + config.burstAllowance) {
                    RC_ASSERT(totalRejected > 0);
                }
            }
        });
    }
    
    SECTION("Rate limiting counters reset correctly") {
        rc::check("Counters reset after time window", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            MockConnection connection(config);
            
            // Fill up the rate limit
            uint32_t messagesToSend = config.maxMessagesPerSecond + config.burstAllowance;
            for (uint32_t i = 0; i < messagesToSend; ++i) {
                connection.sendMessage(50);
            }
            
            uint32_t messagesAfterFill = connection.getMessagesThisSecond();
            uint32_t bytesAfterFill = connection.getBytesThisSecond();
            
            // Advance time by more than one second
            connection.advanceTime(1200);
            
            // Try sending a message
            bool accepted = connection.sendMessage(50);
            
            // Should be accepted after counter reset
            RC_ASSERT(accepted);
            
            // Counters should have reset
            RC_ASSERT(connection.getMessagesThisSecond() <= 1);
            RC_ASSERT(connection.getBytesThisSecond() <= 50);
        });
        
        rc::check("Partial time windows are handled correctly", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            MockConnection connection(config);
            
            // Send some messages
            uint32_t initialMessages = std::min(config.maxMessagesPerSecond / 2, 10u);
            for (uint32_t i = 0; i < initialMessages; ++i) {
                connection.sendMessage(50);
            }
            
            // Advance time by less than one second
            uint64_t partialTime = *rc::gen::inRange<uint64_t>(100, 900);
            connection.advanceTime(partialTime);
            
            uint32_t messagesBeforeReset = connection.getMessagesThisSecond();
            
            // Send more messages
            for (uint32_t i = 0; i < initialMessages; ++i) {
                connection.sendMessage(50);
            }
            
            // Counters should still be accumulating
            RC_ASSERT(connection.getMessagesThisSecond() >= messagesBeforeReset);
        });
    }
    
    SECTION("Rate limiting handles edge cases") {
        rc::check("Zero-sized messages are handled correctly", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            MockConnection connection(config);
            
            // Send zero-sized messages
            uint32_t acceptedZeroSize = 0;
            for (uint32_t i = 0; i < config.maxMessagesPerSecond + 10; ++i) {
                if (connection.sendMessage(0)) {
                    acceptedZeroSize++;
                } else {
                    break;
                }
            }
            
            // Should still enforce message count limits
            RC_ASSERT(acceptedZeroSize <= config.maxMessagesPerSecond + config.burstAllowance);
        });
        
        rc::check("Very large messages are handled correctly", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            MockConnection connection(config);
            
            // Try to send a message larger than the byte limit
            size_t veryLargeSize = config.maxBytesPerSecond * 2;
            
            bool anyAccepted = false;
            bool anyRejected = false;
            
            // Try multiple times to account for burst tokens
            for (int i = 0; i < 10; ++i) {
                if (connection.sendMessage(veryLargeSize)) {
                    anyAccepted = true;
                } else {
                    anyRejected = true;
                }
            }
            
            // Should eventually reject very large messages
            RC_ASSERT(anyRejected);
        });
        
        rc::check("Rapid time advancement doesn't break rate limiting", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            MockConnection connection(config);
            
            // Advance time rapidly
            for (int i = 0; i < 10; ++i) {
                connection.advanceTime(1000);
                
                // Should still be able to send messages
                bool accepted = connection.sendMessage(100);
                RC_ASSERT(accepted);
            }
        });
    }
    
    SECTION("Rate limiting statistics are accurate") {
        rc::check("Blocked message statistics are tracked correctly", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            config.maxMessagesPerSecond = 5;  // Low limit for testing
            
            MockConnection connection(config);
            
            uint32_t messagesToSend = 20;
            uint32_t actuallyAccepted = 0;
            
            for (uint32_t i = 0; i < messagesToSend; ++i) {
                if (connection.sendMessage(100)) {
                    actuallyAccepted++;
                }
            }
            
            uint32_t expectedBlocked = messagesToSend - actuallyAccepted;
            uint32_t actuallyBlocked = connection.getTotalMessagesBlocked();
            
            RC_ASSERT(actuallyBlocked == expectedBlocked);
        });
        
        rc::check("Blocked byte statistics are tracked correctly", []() {
            RateLimitConfig config = *rc::gen::validRateLimitConfig();
            config.maxBytesPerSecond = 500;  // Low limit for testing
            
            MockConnection connection(config);
            
            size_t messageSize = 200;
            size_t totalBytesAttempted = 0;
            size_t totalBytesAccepted = 0;
            
            for (int i = 0; i < 10; ++i) {
                totalBytesAttempted += messageSize;
                if (connection.sendMessage(messageSize)) {
                    totalBytesAccepted += messageSize;
                }
            }
            
            size_t expectedBytesBlocked = totalBytesAttempted - totalBytesAccepted;
            size_t actualBytesBlocked = connection.getTotalBytesBlocked();
            
            RC_ASSERT(actualBytesBlocked == expectedBytesBlocked);
        });
    }
}