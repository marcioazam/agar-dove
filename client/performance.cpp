#include "performance.hpp"
#include <iostream>
#include <sstream>
#include <algorithm>
#include <numeric>
#include <iomanip>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#else
#include <unistd.h>
#include <sys/resource.h>
#endif

namespace agar {

// PerformanceMonitor implementation
PerformanceMonitor::PerformanceMonitor() {
    m_frameTimeHistory.reserve(m_maxHistorySize);
    m_latencyHistory.reserve(100); // Keep last 100 latency measurements
}

PerformanceMonitor::~PerformanceMonitor() = default;

void PerformanceMonitor::BeginFrame() {
    m_frameStartTime = std::chrono::steady_clock::now();
}

void PerformanceMonitor::EndFrame() {
    auto frameEndTime = std::chrono::steady_clock::now();
    auto frameDuration = std::chrono::duration_cast<std::chrono::microseconds>(
        frameEndTime - m_frameStartTime);
    
    float frameTimeMs = frameDuration.count() / 1000.0f;
    RecordFrameTime(frameTimeMs / 1000.0f); // Convert to seconds
    
    m_totalFrames++;
}

void PerformanceMonitor::RecordFrameTime(float deltaTime) {
    if (m_frameTimeHistory.size() >= m_maxHistorySize) {
        m_frameTimeHistory.erase(m_frameTimeHistory.begin());
    }
    m_frameTimeHistory.push_back(deltaTime);
}

PerformanceMonitor::FrameStats PerformanceMonitor::GetFrameStats() const {
    FrameStats stats;
    stats.totalFrames = m_totalFrames.load();
    stats.droppedFrames = m_droppedFrames.load();
    
    if (m_frameTimeHistory.empty()) {
        return stats;
    }
    
    // Calculate statistics from frame time history
    auto minMax = std::minmax_element(m_frameTimeHistory.begin(), m_frameTimeHistory.end());
    stats.minFrameTime = *minMax.first;
    stats.maxFrameTime = *minMax.second;
    
    float sum = std::accumulate(m_frameTimeHistory.begin(), m_frameTimeHistory.end(), 0.0f);
    stats.averageFrameTime = sum / m_frameTimeHistory.size();
    
    // Convert frame times to FPS
    stats.averageFPS = (stats.averageFrameTime > 0.0f) ? (1.0f / stats.averageFrameTime) : 0.0f;
    stats.minFPS = (stats.maxFrameTime > 0.0f) ? (1.0f / stats.maxFrameTime) : 0.0f;
    stats.maxFPS = (stats.minFrameTime > 0.0f) ? (1.0f / stats.minFrameTime) : 0.0f;
    
    return stats;
}

void PerformanceMonitor::UpdateMemoryUsage(size_t currentUsage) {
    m_currentMemoryUsage.store(currentUsage);
    
    size_t currentPeak = m_peakMemoryUsage.load();
    while (currentUsage > currentPeak && 
           !m_peakMemoryUsage.compare_exchange_weak(currentPeak, currentUsage)) {
        // Retry if another thread updated peak usage
    }
}

void PerformanceMonitor::UpdateEntityCacheSize(size_t size) {
    m_entityCacheSize.store(size);
}

void PerformanceMonitor::UpdateNetworkBufferSize(size_t size) {
    m_networkBufferSize.store(size);
}

void PerformanceMonitor::UpdateRenderBufferSize(size_t size) {
    m_renderBufferSize.store(size);
}

PerformanceMonitor::MemoryStats PerformanceMonitor::GetMemoryStats() const {
    MemoryStats stats;
    stats.currentUsage = m_currentMemoryUsage.load();
    stats.peakUsage = m_peakMemoryUsage.load();
    stats.entityCacheSize = m_entityCacheSize.load();
    stats.networkBufferSize = m_networkBufferSize.load();
    stats.renderBufferSize = m_renderBufferSize.load();
    return stats;
}

void PerformanceMonitor::RecordNetworkSend(size_t bytes) {
    m_bytesSent.fetch_add(bytes);
    m_messagesSent.fetch_add(1);
}

void PerformanceMonitor::RecordNetworkReceive(size_t bytes) {
    m_bytesReceived.fetch_add(bytes);
    m_messagesReceived.fetch_add(1);
}

void PerformanceMonitor::RecordLatency(float latencyMs) {
    if (m_latencyHistory.size() >= 100) {
        m_latencyHistory.erase(m_latencyHistory.begin());
    }
    m_latencyHistory.push_back(latencyMs);
}

void PerformanceMonitor::RecordPacketDrop() {
    m_packetsDropped.fetch_add(1);
}

PerformanceMonitor::NetworkStats PerformanceMonitor::GetNetworkStats() const {
    NetworkStats stats;
    stats.bytesSent = m_bytesSent.load();
    stats.bytesReceived = m_bytesReceived.load();
    stats.messagesReceived = m_messagesReceived.load();
    stats.messagesSent = m_messagesSent.load();
    stats.packetsDropped = m_packetsDropped.load();
    stats.averageLatency = CalculateAverageLatency();
    return stats;
}

bool PerformanceMonitor::ShouldSkipFrame() const {
    // Skip frames if FPS is critically low and we're behind
    return IsFrameRateLow() && CalculateAverageFPS() < CRITICAL_FPS_THRESHOLD;
}

bool PerformanceMonitor::ShouldReduceQuality() const {
    // Reduce quality if memory usage is high or FPS is low
    return IsMemoryUsageHigh() || IsFrameRateLow();
}

float PerformanceMonitor::GetRecommendedEntityCullingDistance() const {
    float baseCullingDistance = 1000.0f; // Base culling distance
    
    if (ShouldReduceQuality()) {
        // Reduce culling distance to improve performance
        return baseCullingDistance * 0.7f;
    } else if (CalculateAverageFPS() > m_targetFPS * 1.2f) {
        // Increase culling distance if we have performance headroom
        return baseCullingDistance * 1.3f;
    }
    
    return baseCullingDistance;
}

void PerformanceMonitor::LogPerformanceReport() const {
    std::cout << GetPerformanceReport() << std::endl;
}

std::string PerformanceMonitor::GetPerformanceReport() const {
    std::ostringstream report;
    
    auto frameStats = GetFrameStats();
    auto memoryStats = GetMemoryStats();
    auto networkStats = GetNetworkStats();
    
    report << "=== Performance Report ===\n";
    
    // Frame statistics
    report << "Frame Stats:\n";
    report << "  Total Frames: " << frameStats.totalFrames << "\n";
    report << "  Dropped Frames: " << frameStats.droppedFrames << "\n";
    report << "  Average FPS: " << std::fixed << std::setprecision(1) << frameStats.averageFPS << "\n";
    report << "  Min/Max FPS: " << frameStats.minFPS << " / " << frameStats.maxFPS << "\n";
    report << "  Average Frame Time: " << std::setprecision(2) << (frameStats.averageFrameTime * 1000.0f) << "ms\n";
    
    // Memory statistics
    report << "Memory Stats:\n";
    report << "  Current Usage: " << (memoryStats.currentUsage / 1024 / 1024) << " MB\n";
    report << "  Peak Usage: " << (memoryStats.peakUsage / 1024 / 1024) << " MB\n";
    report << "  Entity Cache: " << memoryStats.entityCacheSize << " entities\n";
    report << "  Network Buffer: " << (memoryStats.networkBufferSize / 1024) << " KB\n";
    report << "  Render Buffer: " << (memoryStats.renderBufferSize / 1024) << " KB\n";
    
    // Network statistics
    report << "Network Stats:\n";
    report << "  Bytes Sent: " << (networkStats.bytesSent / 1024) << " KB\n";
    report << "  Bytes Received: " << (networkStats.bytesReceived / 1024) << " KB\n";
    report << "  Messages Sent/Received: " << networkStats.messagesSent << " / " << networkStats.messagesReceived << "\n";
    report << "  Average Latency: " << std::setprecision(1) << networkStats.averageLatency << "ms\n";
    report << "  Packets Dropped: " << networkStats.packetsDropped << "\n";
    
    // Performance recommendations
    report << "Recommendations:\n";
    if (ShouldReduceQuality()) {
        report << "  - Consider reducing graphics quality\n";
    }
    if (IsMemoryUsageHigh()) {
        report << "  - Memory usage is high, consider cleanup\n";
    }
    if (IsFrameRateLow()) {
        report << "  - Frame rate is low, optimize rendering\n";
    }
    
    return report.str();
}

float PerformanceMonitor::CalculateAverageFPS() const {
    if (m_frameTimeHistory.empty()) return 0.0f;
    
    float sum = std::accumulate(m_frameTimeHistory.begin(), m_frameTimeHistory.end(), 0.0f);
    float avgFrameTime = sum / m_frameTimeHistory.size();
    return (avgFrameTime > 0.0f) ? (1.0f / avgFrameTime) : 0.0f;
}

float PerformanceMonitor::CalculateAverageFrameTime() const {
    if (m_frameTimeHistory.empty()) return 0.0f;
    
    float sum = std::accumulate(m_frameTimeHistory.begin(), m_frameTimeHistory.end(), 0.0f);
    return sum / m_frameTimeHistory.size();
}

float PerformanceMonitor::CalculateAverageLatency() const {
    if (m_latencyHistory.empty()) return 0.0f;
    
    float sum = std::accumulate(m_latencyHistory.begin(), m_latencyHistory.end(), 0.0f);
    return sum / m_latencyHistory.size();
}

bool PerformanceMonitor::IsMemoryUsageHigh() const {
    size_t currentUsage = m_currentMemoryUsage.load();
    return currentUsage > (m_memoryLimit * HIGH_MEMORY_THRESHOLD);
}

bool PerformanceMonitor::IsFrameRateLow() const {
    return CalculateAverageFPS() < LOW_FPS_THRESHOLD;
}

// ScopedTimer implementation
std::unordered_map<std::string, std::vector<float>> ScopedTimer::s_timings;

ScopedTimer::ScopedTimer(const std::string& name) 
    : m_name(name), m_startTime(std::chrono::steady_clock::now()) {
}

ScopedTimer::~ScopedTimer() {
    auto endTime = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(endTime - m_startTime);
    float timeMs = duration.count() / 1000.0f;
    
    s_timings[m_name].push_back(timeMs);
    
    // Keep only last 100 measurements per timer
    if (s_timings[m_name].size() > 100) {
        s_timings[m_name].erase(s_timings[m_name].begin());
    }
}

void ScopedTimer::LogTimings() {
    std::cout << "=== Timing Report ===\n";
    for (const auto& [name, times] : s_timings) {
        if (times.empty()) continue;
        
        float sum = std::accumulate(times.begin(), times.end(), 0.0f);
        float avg = sum / times.size();
        auto minMax = std::minmax_element(times.begin(), times.end());
        
        std::cout << name << ": avg=" << std::fixed << std::setprecision(2) << avg 
                  << "ms, min=" << *minMax.first << "ms, max=" << *minMax.second 
                  << "ms (" << times.size() << " samples)\n";
    }
}

void ScopedTimer::ClearTimings() {
    s_timings.clear();
}

// MemoryTracker implementation
MemoryTracker& MemoryTracker::Instance() {
    static MemoryTracker instance;
    return instance;
}

void MemoryTracker::RecordAllocation(size_t size, const std::string& category) {
    m_totalUsage.fetch_add(size);
    m_categoryUsage[category].fetch_add(size);
}

void MemoryTracker::RecordDeallocation(size_t size, const std::string& category) {
    m_totalUsage.fetch_sub(size);
    m_categoryUsage[category].fetch_sub(size);
}

size_t MemoryTracker::GetTotalUsage() const {
    return m_totalUsage.load();
}

size_t MemoryTracker::GetCategoryUsage(const std::string& category) const {
    auto it = m_categoryUsage.find(category);
    return (it != m_categoryUsage.end()) ? it->second.load() : 0;
}

void MemoryTracker::LogMemoryReport() const {
    std::cout << "=== Memory Usage Report ===\n";
    std::cout << "Total Usage: " << (GetTotalUsage() / 1024 / 1024) << " MB\n";
    
    for (const auto& [category, usage] : m_categoryUsage) {
        size_t categoryBytes = usage.load();
        if (categoryBytes > 0) {
            std::cout << "  " << category << ": " << (categoryBytes / 1024) << " KB\n";
        }
    }
}

// FrameRateLimiter implementation
FrameRateLimiter::FrameRateLimiter(float targetFPS) 
    : m_targetFPS(targetFPS), m_targetFrameTime(1.0f / targetFPS) {
}

void FrameRateLimiter::BeginFrame() {
    m_frameStartTime = std::chrono::steady_clock::now();
}

void FrameRateLimiter::EndFrame() {
    auto frameEndTime = std::chrono::steady_clock::now();
    auto frameDuration = std::chrono::duration_cast<std::chrono::microseconds>(
        frameEndTime - m_frameStartTime);
    
    float elapsedTime = frameDuration.count() / 1000000.0f; // Convert to seconds
    
    // Update FPS calculation
    m_frameTimeAccumulator += elapsedTime;
    m_frameCount++;
    
    if (m_frameCount >= 60) { // Update FPS every 60 frames
        m_actualFPS = m_frameCount / m_frameTimeAccumulator;
        m_frameTimeAccumulator = 0.0f;
        m_frameCount = 0;
    }
    
    // Sleep for remaining time to maintain target FPS
    SleepForRemainingTime(elapsedTime);
}

void FrameRateLimiter::SetTargetFPS(float fps) {
    m_targetFPS = fps;
    m_targetFrameTime = 1.0f / fps;
}

void FrameRateLimiter::SleepForRemainingTime(float elapsedTime) {
    if (elapsedTime < m_targetFrameTime) {
        float sleepTime = m_targetFrameTime - elapsedTime;
        auto sleepDuration = std::chrono::microseconds(static_cast<int64_t>(sleepTime * 1000000));
        
        #ifdef _WIN32
            // Use high-resolution sleep on Windows
            HANDLE timer = CreateWaitableTimer(NULL, TRUE, NULL);
            if (timer) {
                LARGE_INTEGER dueTime;
                dueTime.QuadPart = -static_cast<LONGLONG>(sleepTime * 10000000); // 100ns units
                SetWaitableTimer(timer, &dueTime, 0, NULL, NULL, FALSE);
                WaitForSingleObject(timer, INFINITE);
                CloseHandle(timer);
            }
        #else
            std::this_thread::sleep_for(sleepDuration);
        #endif
    }
}

} // namespace agar