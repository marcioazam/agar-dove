#pragma once

#include <chrono>
#include <memory>
#include <atomic>
#include <vector>
#include <string>
#include <unordered_map>

namespace agar {

// Performance monitoring and optimization utilities
class PerformanceMonitor {
public:
    struct FrameStats {
        float averageFPS = 0.0f;
        float minFPS = 0.0f;
        float maxFPS = 0.0f;
        float averageFrameTime = 0.0f;
        float minFrameTime = 0.0f;
        float maxFrameTime = 0.0f;
        uint64_t totalFrames = 0;
        uint64_t droppedFrames = 0;
    };
    
    struct MemoryStats {
        size_t currentUsage = 0;
        size_t peakUsage = 0;
        size_t entityCacheSize = 0;
        size_t networkBufferSize = 0;
        size_t renderBufferSize = 0;
    };
    
    struct NetworkStats {
        uint64_t bytesSent = 0;
        uint64_t bytesReceived = 0;
        uint32_t messagesReceived = 0;
        uint32_t messagesSent = 0;
        float averageLatency = 0.0f;
        uint32_t packetsDropped = 0;
    };
    
    PerformanceMonitor();
    ~PerformanceMonitor();
    
    // Frame rate monitoring
    void BeginFrame();
    void EndFrame();
    void RecordFrameTime(float deltaTime);
    FrameStats GetFrameStats() const;
    
    // Memory monitoring
    void UpdateMemoryUsage(size_t currentUsage);
    void UpdateEntityCacheSize(size_t size);
    void UpdateNetworkBufferSize(size_t size);
    void UpdateRenderBufferSize(size_t size);
    MemoryStats GetMemoryStats() const;
    
    // Network monitoring
    void RecordNetworkSend(size_t bytes);
    void RecordNetworkReceive(size_t bytes);
    void RecordLatency(float latencyMs);
    void RecordPacketDrop();
    NetworkStats GetNetworkStats() const;
    
    // Performance optimization
    bool ShouldSkipFrame() const; // For frame dropping under load
    bool ShouldReduceQuality() const; // For dynamic quality adjustment
    float GetRecommendedEntityCullingDistance() const;
    
    // Logging and reporting
    void LogPerformanceReport() const;
    std::string GetPerformanceReport() const;
    
    // Configuration
    void SetTargetFPS(float fps) { m_targetFPS = fps; }
    void SetMemoryLimit(size_t limitBytes) { m_memoryLimit = limitBytes; }
    void SetEntityLimit(size_t limit) { m_entityLimit = limit; }
    
private:
    // Timing
    std::chrono::steady_clock::time_point m_frameStartTime;
    std::chrono::steady_clock::time_point m_lastFrameTime;
    float m_targetFPS = 60.0f;
    
    // Frame statistics
    mutable std::atomic<uint64_t> m_totalFrames{0};
    mutable std::atomic<uint64_t> m_droppedFrames{0};
    std::vector<float> m_frameTimeHistory;
    size_t m_maxHistorySize = 300; // 5 seconds at 60 FPS
    
    // Memory statistics
    mutable std::atomic<size_t> m_currentMemoryUsage{0};
    mutable std::atomic<size_t> m_peakMemoryUsage{0};
    mutable std::atomic<size_t> m_entityCacheSize{0};
    mutable std::atomic<size_t> m_networkBufferSize{0};
    mutable std::atomic<size_t> m_renderBufferSize{0};
    size_t m_memoryLimit = 512 * 1024 * 1024; // 512MB default
    size_t m_entityLimit = 10000; // Max entities
    
    // Network statistics
    mutable std::atomic<uint64_t> m_bytesSent{0};
    mutable std::atomic<uint64_t> m_bytesReceived{0};
    mutable std::atomic<uint32_t> m_messagesReceived{0};
    mutable std::atomic<uint32_t> m_messagesSent{0};
    mutable std::atomic<uint32_t> m_packetsDropped{0};
    std::vector<float> m_latencyHistory;
    
    // Performance thresholds
    static constexpr float LOW_FPS_THRESHOLD = 30.0f;
    static constexpr float CRITICAL_FPS_THRESHOLD = 15.0f;
    static constexpr float HIGH_MEMORY_THRESHOLD = 0.8f; // 80% of limit
    static constexpr float CRITICAL_MEMORY_THRESHOLD = 0.95f; // 95% of limit
    
    // Helper methods
    float CalculateAverageFPS() const;
    float CalculateAverageFrameTime() const;
    float CalculateAverageLatency() const;
    bool IsMemoryUsageHigh() const;
    bool IsFrameRateLow() const;
};

// RAII performance timer for measuring specific operations
class ScopedTimer {
public:
    explicit ScopedTimer(const std::string& name);
    ~ScopedTimer();
    
    static void LogTimings();
    static void ClearTimings();
    
private:
    std::string m_name;
    std::chrono::steady_clock::time_point m_startTime;
    
    static std::unordered_map<std::string, std::vector<float>> s_timings;
};

// Macro for easy performance timing
#define PERF_TIMER(name) ScopedTimer timer(name)

// Memory usage tracker
class MemoryTracker {
public:
    static MemoryTracker& Instance();
    
    void RecordAllocation(size_t size, const std::string& category = "general");
    void RecordDeallocation(size_t size, const std::string& category = "general");
    
    size_t GetTotalUsage() const;
    size_t GetCategoryUsage(const std::string& category) const;
    
    void LogMemoryReport() const;
    
private:
    MemoryTracker() = default;
    
    mutable std::atomic<size_t> m_totalUsage{0};
    std::unordered_map<std::string, std::atomic<size_t>> m_categoryUsage;
};

// Frame rate limiter with adaptive timing
class FrameRateLimiter {
public:
    explicit FrameRateLimiter(float targetFPS);
    
    void BeginFrame();
    void EndFrame();
    
    float GetActualFPS() const { return m_actualFPS; }
    float GetTargetFPS() const { return m_targetFPS; }
    
    void SetTargetFPS(float fps);
    
private:
    float m_targetFPS;
    float m_targetFrameTime;
    float m_actualFPS = 0.0f;
    
    std::chrono::steady_clock::time_point m_frameStartTime;
    std::chrono::steady_clock::time_point m_lastFrameTime;
    
    // Adaptive timing
    float m_frameTimeAccumulator = 0.0f;
    int m_frameCount = 0;
    
    void SleepForRemainingTime(float elapsedTime);
};

} // namespace agar