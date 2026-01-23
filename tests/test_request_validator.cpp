/**
 * @file test_request_validator.cpp
 * @brief Tests for request validation system
 *
 * Tests multi-layer validation for security and anti-cheat.
 *
 * Test Coverage:
 * - Player name validation (format, injection patterns)
 * - Direction vector validation (magnitude, NaN/Infinity)
 * - Position validation (boundaries, teleport detection)
 * - Message size validation
 * - Rate limiting
 */

#include "../include/agar_server/request_validator.hpp"
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <limits>
#include <cmath>

using namespace agar;

TEST_CASE("RequestValidator - Valid player names", "[validation][names]") {
    RequestValidator validator;

    SECTION("Valid alphanumeric name") {
        auto result = validator.validatePlayerName("Player1");
        REQUIRE(result.is_valid);
        REQUIRE(result.error_message.empty());
    }

    SECTION("Valid name with underscores") {
        auto result = validator.validatePlayerName("Player_One");
        REQUIRE(result.is_valid);
    }

    SECTION("Valid name with dashes") {
        auto result = validator.validatePlayerName("Player-One");
        REQUIRE(result.is_valid);
    }

    SECTION("Valid name with spaces") {
        auto result = validator.validatePlayerName("Player One");
        REQUIRE(result.is_valid);
    }

    SECTION("Valid name at minimum length") {
        auto result = validator.validatePlayerName("ABC");
        REQUIRE(result.is_valid);
    }

    SECTION("Valid name at maximum length") {
        std::string name(32, 'A');
        auto result = validator.validatePlayerName(name);
        REQUIRE(result.is_valid);
    }
}

TEST_CASE("RequestValidator - Invalid player names", "[validation][names]") {
    RequestValidator validator;

    SECTION("Name too short") {
        auto result = validator.validatePlayerName("ab");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_TOO_SHORT");
    }

    SECTION("Name too long") {
        std::string name(50, 'A');
        auto result = validator.validatePlayerName(name);
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_TOO_LONG");
    }

    SECTION("Name without letters") {
        auto result = validator.validatePlayerName("12345");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_NO_LETTERS");
    }

    SECTION("Name with invalid characters") {
        auto result = validator.validatePlayerName("Player@123");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_INVALID_CHARS");
    }

    SECTION("Name exceeds byte size limit") {
        // Create string with many UTF-8 multibyte characters
        std::string name;
        for (int i = 0; i < 50; i++) {
            name += "😀"; // 4 bytes each in UTF-8
        }
        auto result = validator.validatePlayerName(name);
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_TOO_LARGE");
    }
}

TEST_CASE("RequestValidator - SQL injection detection", "[validation][security][sql]") {
    RequestValidator validator;

    SECTION("Detect SELECT statement") {
        auto result = validator.validatePlayerName("admin' OR '1'='1");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_SQL_PATTERN");
    }

    SECTION("Detect INSERT statement") {
        auto result = validator.validatePlayerName("test'; INSERT INTO users");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_SQL_PATTERN");
    }

    SECTION("Detect UPDATE statement") {
        auto result = validator.validatePlayerName("admin'; UPDATE users");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_SQL_PATTERN");
    }

    SECTION("Detect DELETE statement") {
        auto result = validator.validatePlayerName("test'; DELETE FROM users");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_SQL_PATTERN");
    }

    SECTION("Detect DROP statement") {
        auto result = validator.validatePlayerName("admin'; DROP TABLE users");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_SQL_PATTERN");
    }

    SECTION("Detect UNION attack") {
        auto result = validator.validatePlayerName("test' UNION SELECT");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_SQL_PATTERN");
    }

    SECTION("Detect SQL comments") {
        auto result = validator.validatePlayerName("admin'--");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_SQL_PATTERN");
    }
}

TEST_CASE("RequestValidator - XSS injection detection", "[validation][security][xss]") {
    RequestValidator validator;

    SECTION("Detect script tag") {
        auto result = validator.validatePlayerName("<script>alert('xss')</script>");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_XSS_PATTERN");
    }

    SECTION("Detect javascript protocol") {
        auto result = validator.validatePlayerName("javascript:alert(1)");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_XSS_PATTERN");
    }

    SECTION("Detect onerror attribute") {
        auto result = validator.validatePlayerName("<img onerror='alert(1)' src=x>");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_XSS_PATTERN");
    }

    SECTION("Detect onload attribute") {
        auto result = validator.validatePlayerName("<body onload='alert(1)'>");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_XSS_PATTERN");
    }

    SECTION("Detect iframe tag") {
        auto result = validator.validatePlayerName("<iframe src='evil.com'>");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "NAME_XSS_PATTERN");
    }
}

TEST_CASE("RequestValidator - Direction vector validation", "[validation][direction]") {
    RequestValidator validator;

    SECTION("Valid normalized direction") {
        auto result = validator.validateDirection(1.0f, 0.0f);
        REQUIRE(result.is_valid);
    }

    SECTION("Valid zero vector (stopped)") {
        auto result = validator.validateDirection(0.0f, 0.0f);
        REQUIRE(result.is_valid);
    }

    SECTION("Valid diagonal direction") {
        float sqrt2_2 = std::sqrt(2.0f) / 2.0f;
        auto result = validator.validateDirection(sqrt2_2, sqrt2_2);
        REQUIRE(result.is_valid);
    }

    SECTION("Slight overshoot allowed (client prediction)") {
        auto result = validator.validateDirection(1.1f, 0.5f);
        REQUIRE(result.is_valid);
    }

    SECTION("Reject NaN in X") {
        auto result = validator.validateDirection(std::numeric_limits<float>::quiet_NaN(), 1.0f);
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "DIRECTION_INVALID");
    }

    SECTION("Reject NaN in Y") {
        auto result = validator.validateDirection(1.0f, std::numeric_limits<float>::quiet_NaN());
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "DIRECTION_INVALID");
    }

    SECTION("Reject Infinity in X") {
        auto result = validator.validateDirection(std::numeric_limits<float>::infinity(), 0.0f);
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "DIRECTION_INVALID");
    }

    SECTION("Reject Infinity in Y") {
        auto result = validator.validateDirection(0.0f, std::numeric_limits<float>::infinity());
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "DIRECTION_INVALID");
    }

    SECTION("Reject excessive magnitude") {
        auto result = validator.validateDirection(10.0f, 10.0f);
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "DIRECTION_MAGNITUDE");
    }
}

TEST_CASE("RequestValidator - Position validation", "[validation][position]") {
    ValidationConfig config;
    config.world_min_x = 0.0f;
    config.world_min_y = 0.0f;
    config.world_max_x = 1000.0f;
    config.world_max_y = 1000.0f;
    config.boundary_tolerance = 50.0f;

    RequestValidator validator(config);

    SECTION("Valid position in world") {
        auto result = validator.validatePosition(500.0f, 500.0f);
        REQUIRE(result.is_valid);
    }

    SECTION("Valid position at boundary") {
        auto result = validator.validatePosition(0.0f, 0.0f);
        REQUIRE(result.is_valid);
    }

    SECTION("Valid position in tolerance zone") {
        auto result = validator.validatePosition(-25.0f, 1025.0f);
        REQUIRE(result.is_valid);
    }

    SECTION("Reject position outside tolerance") {
        auto result = validator.validatePosition(-100.0f, 500.0f);
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "POSITION_OUT_OF_BOUNDS");
    }

    SECTION("Reject NaN position") {
        auto result = validator.validatePosition(std::numeric_limits<float>::quiet_NaN(), 500.0f);
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "POSITION_INVALID");
    }

    SECTION("Reject Infinity position") {
        auto result = validator.validatePosition(std::numeric_limits<float>::infinity(), 500.0f);
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "POSITION_INVALID");
    }
}

TEST_CASE("RequestValidator - Teleport detection", "[validation][anticheat]") {
    ValidationConfig config;
    config.enable_teleport_detection = true;
    RequestValidator validator(config);

    SECTION("Valid small position change") {
        auto result = validator.validatePositionDelta(100.0f, 100.0f, 110.0f, 110.0f, 50.0f);
        REQUIRE(result.is_valid);
    }

    SECTION("Detect teleport (large position delta)") {
        auto result = validator.validatePositionDelta(100.0f, 100.0f, 500.0f, 500.0f, 50.0f);
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "TELEPORT_DETECTED");
    }

    SECTION("Teleport detection can be disabled") {
        ValidationConfig no_teleport_config;
        no_teleport_config.enable_teleport_detection = false;
        RequestValidator no_teleport_validator(no_teleport_config);

        auto result = no_teleport_validator.validatePositionDelta(
            100.0f, 100.0f, 500.0f, 500.0f, 50.0f
        );
        REQUIRE(result.is_valid);
    }

    SECTION("Calculate distance correctly (Pythagorean theorem)") {
        // Distance from (0,0) to (3,4) should be 5
        auto result = validator.validatePositionDelta(0.0f, 0.0f, 3.0f, 4.0f, 4.9f);
        REQUIRE_FALSE(result.is_valid); // 5 > 4.9

        auto result2 = validator.validatePositionDelta(0.0f, 0.0f, 3.0f, 4.0f, 5.1f);
        REQUIRE(result2.is_valid); // 5 < 5.1
    }
}

TEST_CASE("RequestValidator - Message size validation", "[validation][size]") {
    RequestValidator validator;

    SECTION("Valid message size") {
        auto result = validator.validateMessageSize(1024);
        REQUIRE(result.is_valid);
    }

    SECTION("Reject zero size") {
        auto result = validator.validateMessageSize(0);
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "MESSAGE_EMPTY");
    }

    SECTION("Reject too large message") {
        auto result = validator.validateMessageSize(100000);
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "MESSAGE_TOO_LARGE");
    }
}

TEST_CASE("RequestValidator - Numeric range validation", "[validation][range]") {
    SECTION("Valid integer in range") {
        auto result = RequestValidator::validateRange(50, 0, 100, "test_value");
        REQUIRE(result.is_valid);
    }

    SECTION("Valid value at min boundary") {
        auto result = RequestValidator::validateRange(0, 0, 100, "test_value");
        REQUIRE(result.is_valid);
    }

    SECTION("Valid value at max boundary") {
        auto result = RequestValidator::validateRange(100, 0, 100, "test_value");
        REQUIRE(result.is_valid);
    }

    SECTION("Reject value below minimum") {
        auto result = RequestValidator::validateRange(-1, 0, 100, "test_value");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "VALUE_OUT_OF_RANGE");
    }

    SECTION("Reject value above maximum") {
        auto result = RequestValidator::validateRange(101, 0, 100, "test_value");
        REQUIRE_FALSE(result.is_valid);
        REQUIRE(result.error_code == "VALUE_OUT_OF_RANGE");
    }

    SECTION("Works with floating point") {
        auto result = RequestValidator::validateRange(50.5, 0.0, 100.0, "test_value");
        REQUIRE(result.is_valid);
    }
}

TEST_CASE("RequestValidator - Rate limiter", "[validation][ratelimit]") {
    RateLimiter::RateLimitConfig config{
        .requests_per_second = 10,
        .burst_allowance = 5
    };
    RateLimiter limiter(config);

    SECTION("Allow requests within limit") {
        ClientId client = 1;

        for (int i = 0; i < 10; i++) {
            REQUIRE(limiter.checkRateLimit(client));
        }
    }

    SECTION("Use burst tokens after hitting limit") {
        ClientId client = 1;

        // Use up normal quota
        for (int i = 0; i < 10; i++) {
            REQUIRE(limiter.checkRateLimit(client));
        }

        // Use burst tokens
        for (int i = 0; i < 5; i++) {
            REQUIRE(limiter.checkRateLimit(client));
        }

        // Should be rate limited now
        REQUIRE_FALSE(limiter.checkRateLimit(client));
    }

    SECTION("Rate limit resets after 1 second") {
        ClientId client = 1;

        // Exhaust quota
        for (int i = 0; i < 15; i++) {
            limiter.checkRateLimit(client);
        }

        REQUIRE_FALSE(limiter.checkRateLimit(client));

        // Wait for reset
        std::this_thread::sleep_for(std::chrono::milliseconds(1100));

        // Should work again
        REQUIRE(limiter.checkRateLimit(client));
    }

    SECTION("Different clients have independent limits") {
        ClientId client1 = 1;
        ClientId client2 = 2;

        // Exhaust client1
        for (int i = 0; i < 20; i++) {
            limiter.checkRateLimit(client1);
        }

        REQUIRE_FALSE(limiter.checkRateLimit(client1));
        REQUIRE(limiter.checkRateLimit(client2)); // client2 still OK
    }

    SECTION("Cleanup removes inactive buckets") {
        ClientId client = 1;
        limiter.checkRateLimit(client);

        std::this_thread::sleep_for(std::chrono::seconds(61));

        size_t removed = limiter.cleanup();
        REQUIRE(removed == 1);
    }
}

TEST_CASE("RequestValidator - Configuration", "[validation][config]") {
    SECTION("Custom name length limits") {
        ValidationConfig config;
        config.min_name_length = 5;
        config.max_name_length = 20;

        RequestValidator validator(config);

        REQUIRE_FALSE(validator.validatePlayerName("ABCD").is_valid); // Too short
        REQUIRE(validator.validatePlayerName("ABCDE").is_valid); // Min length
        REQUIRE(validator.validatePlayerName("A").is_valid == false); // Too short
    }

    SECTION("Custom world boundaries") {
        ValidationConfig config;
        config.world_min_x = -500.0f;
        config.world_min_y = -500.0f;
        config.world_max_x = 500.0f;
        config.world_max_y = 500.0f;

        RequestValidator validator(config);

        REQUIRE(validator.validatePosition(0.0f, 0.0f).is_valid);
        REQUIRE(validator.validatePosition(-400.0f, 400.0f).is_valid);
        REQUIRE_FALSE(validator.validatePosition(-600.0f, 0.0f).is_valid);
    }

    SECTION("Custom direction magnitude limit") {
        ValidationConfig config;
        config.max_direction_magnitude = 2.0f;

        RequestValidator validator(config);

        REQUIRE(validator.validateDirection(1.5f, 1.0f).is_valid);
        REQUIRE_FALSE(validator.validateDirection(2.5f, 1.0f).is_valid);
    }
}

TEST_CASE("RequestValidator - Edge cases", "[validation][edge]") {
    RequestValidator validator;

    SECTION("Empty string name") {
        auto result = validator.validatePlayerName("");
        REQUIRE_FALSE(result.is_valid);
    }

    SECTION("Very small non-zero direction magnitude") {
        auto result = validator.validateDirection(0.0001f, 0.0001f);
        REQUIRE(result.is_valid); // Below threshold, treated as zero
    }

    SECTION("Negative zero position") {
        auto result = validator.validatePosition(-0.0f, -0.0f);
        REQUIRE(result.is_valid);
    }

    SECTION("Maximum float position (within bounds)") {
        ValidationConfig config;
        config.world_max_x = std::numeric_limits<float>::max();
        config.world_max_y = std::numeric_limits<float>::max();
        RequestValidator validator(config);

        auto result = validator.validatePosition(1000000.0f, 1000000.0f);
        REQUIRE(result.is_valid);
    }
}

TEST_CASE("RequestValidator - ValidationResult boolean conversion", "[validation]") {
    SECTION("Valid result converts to true") {
        auto result = ValidationResult::ok();
        REQUIRE(static_cast<bool>(result));
        REQUIRE(result);
    }

    SECTION("Invalid result converts to false") {
        auto result = ValidationResult::error("CODE", "Message");
        REQUIRE_FALSE(static_cast<bool>(result));
        REQUIRE_FALSE(result);
    }
}
