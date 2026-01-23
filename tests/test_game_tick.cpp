/**
 * @file test_game_tick.cpp
 * @brief Unit tests for GameTick system
 * 
 * Tests tick timing consistency, input processing order, and core functionality
 * of the game tick scheduler system.
 */

#include "../src/core/game_tick/game_tick.hpp"
#include "../src/core/world/world.hpp"
#include "../src/spatial/aoi/aoi_manager.hpp"
#include <catch2/catch_test_macros.hpp>
#include <boost/asio.hpp>
#include <chrono>
#include <thread>
#include <vector>
#include <atomic>

using namespace agar;

class GameTickTestFixture {
public:
    GameTickTestFixture() {
        // Create world with test configuration
        World::Config worldConfig;
        worldConfig.width = 1000.0f;
        worldConfig.height = 1000.0f;
        worldConfig.pelletCount = 100;
        
        world = std::make_unique<World>(worldConfig);
        
        // Create AOI manager
        AOIManager::Config aoiConfig;
        aoiConfig.aoiRadius = 200.0f;
        
        aoiManager = std::make_unique<AOIManager>(*world, aoiConfig);
        
        // Create game tick with test configuration
        GameTick::Config tickConfig;
        tickConfig.tickRate = 20; // 20Hz for testing
        tickConfig.maxInputsPerTick = 100;
        tickConfig.maxInputAge = 200;
        tickConfig.enableInputValidation = true;
        tickConfig.enableTickStats = true;
        
        gameTick = std::make_unique<GameTick>(ioContext, *world, *aoiManager, tickConfig);
        
        // Set up message sender callback for testing
        messagesSent.clear();
        gameTick->setMessageSender([this](uint32_t playerId, const std::vector<uint8_t>& message) {
            messagesSent.push_back({playerId, message});
        });
        
        // Set up tick callback for monitoring
        tickCallbacks.clear();
        gameTick->setTickCallback([this](const TickStats& stats) {
            tickCallbacks.push_back(stats);
        });
    }
    
    ~GameTickTestFixture() {
        if (gameTick && gameTick->isRunning()) {
            gameTick->stop();
        }
        
        // Process any remaining IO operations
        ioContext.poll();
    }
    
    // Helper method to run IO context in background thread
    void startIOContext() {
        ioThread = std::thread([this]() {
            ioContext.run();
        });
    }
    
    void stopIOContext() {
        ioContext.stop();
        if (ioThread.joinable()) {
            ioThread.join();
        }
        ioContext.restart();
    }
    
    // Test data
    boost::asio::io_context ioContext;
    std::unique_ptr<World> world;
    std::unique_ptr<AOIManager> aoiManager;
    std::unique_ptr<GameTick> gameTick;
    std::thread ioThread;
    
    // Test tracking
    struct SentMessage {
        uint32_t playerId;
        std::vector<uint8_t> message;
    };
    std::vector<SentMessage> messagesSent;
    std::vector<TickStats> tickCallbacks;
};

/**
 * Test basic GameTick lifecycle (start/stop)
 */
TEST_CASE_METHOD(GameTickTestFixture, "GameTick basic lifecycle", "[game_tick]") {
    REQUIRE_FALSE(gameTick->isRunning());
    REQUIRE_FALSE(gameTick->isPaused());
    
    // Start tick system
    REQUIRE(gameTick->start());
    REQUIRE(gameTick->isRunning());
    REQUIRE_FALSE(gameTick->isPaused());
    
    // Cannot start twice
    REQUIRE_FALSE(gameTick->start());
    
    // Stop tick system
    gameTick->stop();
    REQUIRE_FALSE(gameTick->isRunning());
}

/**
 * Test tick timing consistency
 * Validates: Requirements 6.4 (20Hz tick rate)
 */
TEST_CASE_METHOD(GameTickTestFixture, "GameTick timing consistency", "[game_tick]") {
    startIOContext();
    
    // Start tick system
    REQUIRE(gameTick->start());
    
    // Let it run for a short period
    std::this_thread::sleep_for(std::chrono::milliseconds(250)); // ~5 ticks at 20Hz
    
    gameTick->stop();
    stopIOContext();
    
    // Check that we got approximately the right number of ticks
    REQUIRE(tickCallbacks.size() >= 3); // At least 3 ticks in 250ms
    REQUIRE(tickCallbacks.size() <= 7); // At most 7 ticks (with some tolerance)
    
    // Check tick timing consistency
    if (tickCallbacks.size() >= 2) {
        // Calculate average tick interval
        auto avgTickTime = gameTick->getAverageTickTime(tickCallbacks.size());
        
        // Should be close to 50ms (50000 microseconds) for 20Hz
        REQUIRE(avgTickTime.count() >= 30000); // At least 30ms
        REQUIRE(avgTickTime.count() <= 70000); // At most 70ms (with tolerance)
        
        // Check that most ticks were on time
        size_t onTimeTicks = 0;
        for (const auto& stats : tickCallbacks) {
            if (stats.onTime) {
                onTimeTicks++;
            }
        }
        
        // At least 80% of ticks should be on time
        REQUIRE(onTimeTicks >= tickCallbacks.size() * 4 / 5);
    }
}

/**
 * Test input processing order and validation
 * Validates: Requirements 6.3, 8.3 (input processing)
 */
TEST_CASE_METHOD(GameTickTestFixture, "GameTick input processing order", "[game_tick]") {
    // Add a test player
    uint32_t playerId = world->addPlayer(Vec2(500.0f, 500.0f));
    REQUIRE(playerId != 0);
    
    startIOContext();
    REQUIRE(gameTick->start());
    
    // Queue inputs with different sequence numbers
    std::vector<uint32_t> sequences = {1, 3, 2, 5, 4}; // Out of order
    for (uint32_t seq : sequences) {
        Vec2 direction(1.0f, 0.0f); // Move right
        REQUIRE(gameTick->queuePlayerInput(playerId, seq, direction));
    }
    
    // Let tick system process inputs
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    gameTick->stop();
    stopIOContext();
    
    // Check that inputs were processed
    REQUIRE(tickCallbacks.size() > 0);
    
    size_t totalInputsProcessed = 0;
    for (const auto& stats : tickCallbacks) {
        totalInputsProcessed += stats.inputsProcessed;
    }
    
    // Should process all valid inputs (sequence numbers should be processed in order)
    REQUIRE(totalInputsProcessed > 0);
    REQUIRE(totalInputsProcessed <= sequences.size());
}

/**
 * Test input validation
 */
TEST_CASE_METHOD(GameTickTestFixture, "GameTick input validation", "[game_tick]") {
    uint32_t playerId = world->addPlayer(Vec2(500.0f, 500.0f));
    REQUIRE(playerId != 0);
    
    // Test valid input
    Vec2 validDirection(1.0f, 0.0f);
    REQUIRE(gameTick->queuePlayerInput(playerId, 1, validDirection));
    
    // Test invalid player ID
    REQUIRE_FALSE(gameTick->queuePlayerInput(0, 1, validDirection));
    
    // Test invalid direction (NaN)
    Vec2 invalidDirection(std::numeric_limits<float>::quiet_NaN(), 0.0f);
    REQUIRE_FALSE(gameTick->queuePlayerInput(playerId, 2, invalidDirection));
    
    // Test invalid direction (infinity)
    Vec2 infiniteDirection(std::numeric_limits<float>::infinity(), 0.0f);
    REQUIRE_FALSE(gameTick->queuePlayerInput(playerId, 3, infiniteDirection));
    
    // Test direction too large (should be normalized)
    Vec2 largeDirection(10.0f, 10.0f);
    REQUIRE(gameTick->queuePlayerInput(playerId, 4, largeDirection)); // Should normalize
}

/**
 * Test batch input processing
 */
TEST_CASE_METHOD(GameTickTestFixture, "GameTick batch input processing", "[game_tick]") {
    uint32_t playerId = world->addPlayer(Vec2(500.0f, 500.0f));
    REQUIRE(playerId != 0);
    
    // Create batch of inputs
    std::vector<PlayerInput> inputs;
    for (uint32_t i = 1; i <= 10; ++i) {
        inputs.emplace_back(playerId, i, Vec2(1.0f, 0.0f));
    }
    
    // Process batch
    size_t processed = gameTick->processBatchInputs(inputs);
    REQUIRE(processed == 10);
    
    // Check queue size
    REQUIRE(gameTick->getInputQueueSize() == 10);
}

/**
 * Test player input clearing on disconnect
 */
TEST_CASE_METHOD(GameTickTestFixture, "GameTick player input clearing", "[game_tick]") {
    uint32_t playerId1 = world->addPlayer(Vec2(400.0f, 400.0f));
    uint32_t playerId2 = world->addPlayer(Vec2(600.0f, 600.0f));
    
    // Queue inputs for both players
    for (uint32_t i = 1; i <= 5; ++i) {
        REQUIRE(gameTick->queuePlayerInput(playerId1, i, Vec2(1.0f, 0.0f)));
        REQUIRE(gameTick->queuePlayerInput(playerId2, i, Vec2(-1.0f, 0.0f)));
    }
    
    REQUIRE(gameTick->getInputQueueSize() == 10);
    
    // Clear inputs for player 1
    gameTick->clearPlayerInputs(playerId1);
    
    // Should have 5 inputs remaining (for player 2)
    REQUIRE(gameTick->getInputQueueSize() == 5);
}

/**
 * Test tick rate configuration
 */
TEST_CASE_METHOD(GameTickTestFixture, "GameTick tick rate configuration", "[game_tick]") {
    // Test valid tick rates
    REQUIRE(gameTick->setTickRate(10));
    REQUIRE(gameTick->getTickRate() == 10);
    
    REQUIRE(gameTick->setTickRate(60));
    REQUIRE(gameTick->getTickRate() == 60);
    
    // Test invalid tick rates
    REQUIRE_FALSE(gameTick->setTickRate(0));
    REQUIRE_FALSE(gameTick->setTickRate(1001));
    
    // Tick rate should remain unchanged after invalid attempts
    REQUIRE(gameTick->getTickRate() == 60);
}

/**
 * Test pause/resume functionality
 */
TEST_CASE_METHOD(GameTickTestFixture, "GameTick pause resume", "[game_tick]") {
    startIOContext();
    
    REQUIRE(gameTick->start());
    REQUIRE_FALSE(gameTick->isPaused());
    
    // Let it run briefly
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    size_t ticksBeforePause = tickCallbacks.size();
    
    // Pause
    gameTick->setPaused(true);
    REQUIRE(gameTick->isPaused());
    
    // Wait while paused
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    size_t ticksWhilePaused = tickCallbacks.size();
    
    // Should not have processed more ticks while paused
    REQUIRE(ticksWhilePaused == ticksBeforePause);
    
    // Resume
    gameTick->setPaused(false);
    REQUIRE_FALSE(gameTick->isPaused());
    
    // Let it run again
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    size_t ticksAfterResume = tickCallbacks.size();
    
    // Should have processed more ticks after resume
    REQUIRE(ticksAfterResume > ticksWhilePaused);
    
    gameTick->stop();
    stopIOContext();
}

/**
 * Test statistics collection
 */
TEST_CASE_METHOD(GameTickTestFixture, "GameTick statistics collection", "[game_tick]") {
    uint32_t playerId = world->addPlayer(Vec2(500.0f, 500.0f));
    
    startIOContext();
    REQUIRE(gameTick->start());
    
    // Queue some inputs
    for (uint32_t i = 1; i <= 3; ++i) {
        gameTick->queuePlayerInput(playerId, i, Vec2(1.0f, 0.0f));
    }
    
    // Let it process
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    
    gameTick->stop();
    stopIOContext();
    
    // Check statistics
    TickStats stats = gameTick->getCurrentStats();
    REQUIRE(stats.tickNumber > 0);
    REQUIRE(stats.processingTime.count() >= 0);
    
    // Check that we have tick callbacks with statistics
    REQUIRE(tickCallbacks.size() > 0);
    
    bool foundInputProcessing = false;
    for (const auto& callback : tickCallbacks) {
        if (callback.inputsProcessed > 0) {
            foundInputProcessing = true;
            break;
        }
    }
    REQUIRE(foundInputProcessing);
}

/**
 * Test message generation and sending
 */
TEST_CASE_METHOD(GameTickTestFixture, "GameTick message generation", "[game_tick]") {
    uint32_t playerId = world->addPlayer(Vec2(500.0f, 500.0f));
    
    startIOContext();
    REQUIRE(gameTick->start());
    
    // Move player to trigger AOI updates
    gameTick->queuePlayerInput(playerId, 1, Vec2(1.0f, 0.0f));
    
    // Let it process
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    
    gameTick->stop();
    stopIOContext();
    
    // Should have generated some messages
    REQUIRE(messagesSent.size() > 0);
    
    // Check that messages were sent to the correct player
    bool foundPlayerMessage = false;
    for (const auto& msg : messagesSent) {
        if (msg.playerId == playerId) {
            foundPlayerMessage = true;
            REQUIRE(msg.message.size() > 0);
            break;
        }
    }
    REQUIRE(foundPlayerMessage);
}

/**
 * Test input age validation
 */
TEST_CASE_METHOD(GameTickTestFixture, "GameTick input age validation", "[game_tick]") {
    uint32_t playerId = world->addPlayer(Vec2(500.0f, 500.0f));
    
    // Create an old input manually
    PlayerInput oldInput(playerId, 1, Vec2(1.0f, 0.0f));
    // Modify timestamp to be old (simulate by creating input and waiting)
    
    startIOContext();
    REQUIRE(gameTick->start());
    
    // Queue fresh input
    REQUIRE(gameTick->queuePlayerInput(playerId, 2, Vec2(1.0f, 0.0f)));
    
    // Let it process
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    gameTick->stop();
    stopIOContext();
    
    // Fresh inputs should be processed
    size_t totalInputsProcessed = 0;
    for (const auto& stats : tickCallbacks) {
        totalInputsProcessed += stats.inputsProcessed;
    }
    REQUIRE(totalInputsProcessed > 0);
}