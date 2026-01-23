/**
 * @file property_test_input_validation.cpp
 * @brief Property-based tests for input validation and sanitization using RapidCheck
 * 
 * **Feature: agar-lite-server, Property 10: Input Validation Completeness**
 * **Validates: Requirements 9.1, 9.2, 9.3, 9.5**
 * 
 * This file contains comprehensive property-based tests that verify input validation
 * functions correctly reject all invalid inputs and accept all valid inputs. Tests
 * cover NaN/infinity rejection, vector normalization, range validation, and message
 * format validation across all message types.
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../src/network/protocol/protocol.hpp"
#include "../include/agar_server/math_utils.hpp"
#include <vector>
#include <cstring>
#include <limits>
#include <algorithm>
#include <cmath>

using namespace agar;

// Custom generators for input validation testing
namespace rc {

// Generator for invalid floating-point values (NaN, infinity)
Gen<float> invalidFloat() {
    return gen::element(
        std::numeric_limits<float>::quiet_NaN(),
        std::numeric_limits<float>::signaling_NaN(),
        std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity()
    );
}

// Generator for valid finite floating-point values
Gen<float> validFiniteFloat() {
    return gen::suchThat(
        gen::inRange(-1000000.0f, 1000000.0f),
        [](float f) { return std::isfinite(f) && !std::isnan(f); }
    );
}

// Generator for out-of-range direction components (beyond [-1, 1])
Gen<float> outOfRangeDirection() {
    return gen::oneOf(
        gen::inRange(-1000.0f, -1.1f),  // Too negative
        gen::inRange(1.1f, 1000.0f)     // Too positive
    );
}

// Generator for valid direction components [-1, 1]
Gen<float> validDirection() {
    return gen::inRange(-1.0f, 1.0f);
}

// Generator for extremely large coordinates (outside reasonable world bounds)
Gen<float> extremeCoordinate() {
    return gen::oneOf(
        gen::inRange(-1000000.0f, -100000.0f),
        gen::inRange(100000.0f, 1000000.0f)
    );
}

// Generator for valid coordinates within reasonable bounds
Gen<float> validCoordinate() {
    return gen::inRange(-50000.0f, 50000.0f);
}

// Generator for invalid radius values (negative, zero, too large)
Gen<float> invalidRadius() {
    return gen::oneOf(
        gen::inRange(-1000.0f, 0.0f),      // Negative or zero
        gen::inRange(10000.0f, 100000.0f)  // Too large
    );
}

// Generator for valid radius values
Gen<float> validRadius() {
    return gen::inRange(0.1f, 1000.0f);
}

// Generator for invalid entity IDs (zero)
Gen<uint32_t> invalidEntityId() {
    return gen::just(0u);
}

// Generator for valid entity IDs (non-zero)
Gen<uint32_t> validEntityId() {
    return gen::inRange<uint32_t>(1, std::numeric_limits<uint32_t>::max());
}

// Generator for invalid world dimensions
Gen<uint16_t> invalidWorldDimension() {
    return gen::oneOf(
        gen::inRange<uint16_t>(0, 99),        // Too small
        gen::inRange<uint16_t>(32001, 65535)  // Too large
    );
}

// Generator for valid world dimensions
Gen<uint16_t> validWorldDimension() {
    return gen::inRange<uint16_t>(100, 32000);
}

// Generator for strings without null termination
Gen<std::vector<char>> nonNullTerminatedString() {
    return gen::container<std::vector<char>>(32, gen::inRange('A', 'Z'));
}

// Generator for empty or whitespace-only strings
Gen<std::string> emptyOrWhitespaceString() {
    return gen::oneOf(
        gen::just(std::string("")),
        gen::just(std::string("   ")),
        gen::just(std::string("\t\t")),
        gen::just(std::string("\n\r")),
        gen::just(std::string("  \t \n "))
    );
}

// Generator for valid player names
Gen<std::string> validPlayerName() {
    return gen::suchThat(
        gen::string<std::string>().with(gen::inRange('A', 'Z'), gen::inRange('a', 'z'), gen::inRange('0', '9')),
        [](const std::string& name) {
            return !name.empty() && name.length() <= MAX_PLAYER_NAME_LENGTH;
        }
    );
}

// Generator for very small non-zero vectors (precision edge cases)
Gen<Vec2> verySmallVector() {
    return gen::apply([](float x, float y) {
        return Vec2(x, y);
    }, gen::inRange(1e-8f, 1e-6f), gen::inRange(1e-8f, 1e-6f));
}

// Generator for extremely large vectors
Gen<Vec2> extremelyLargeVector() {
    return gen::apply([](float x, float y) {
        return Vec2(x, y);
    }, gen::inRange(1e6f, 1e8f), gen::inRange(1e6f, 1e8f));
}

} // namespace rc

TEST_CASE("Property 10: Input Validation Completeness", "[property][validation]") {
    
    SECTION("Floating-point validation rejects all invalid values") {
        rc::check("validateFloatValue rejects NaN and infinity", [](float invalidValue) {
            RC_PRE(!std::isfinite(invalidValue) || std::isnan(invalidValue));
            RC_ASSERT(!validateFloatValue(invalidValue));
        });
        
        rc::check("validateFloatValue accepts all finite values", [](float validValue) {
            RC_PRE(std::isfinite(validValue) && !std::isnan(validValue));
            RC_ASSERT(validateFloatValue(validValue));
        });
    }
    
    SECTION("Float sanitization replaces invalid values with defaults") {
        rc::check("sanitizeFloatValue handles invalid input", []() {
            float invalidValue = *rc::gen::invalidFloat();
            float defaultValue = *rc::gen::validFiniteFloat();
            
            float result = sanitizeFloatValue(invalidValue, defaultValue);
            RC_ASSERT(validateFloatValue(result));
            RC_ASSERT(result == defaultValue);
        });
        
        rc::check("sanitizeFloatValue preserves valid input", [](float validValue) {
            RC_PRE(validateFloatValue(validValue));
            
            float result = sanitizeFloatValue(validValue, 0.0f);
            RC_ASSERT(result == validValue);
        });
    }
    
    SECTION("Float clamping validates and constrains values") {
        rc::check("validateAndClampFloat handles valid range", []() {
            float value = *rc::gen::validFiniteFloat();
            float minVal = *rc::gen::validFiniteFloat();
            float maxVal = *rc::gen::validFiniteFloat();
            
            if (minVal > maxVal) std::swap(minVal, maxVal);
            
            float result = validateAndClampFloat(value, minVal, maxVal);
            RC_ASSERT(validateFloatValue(result));
            RC_ASSERT(result >= minVal);
            RC_ASSERT(result <= maxVal);
        });
        
        rc::check("validateAndClampFloat rejects invalid input", []() {
            float invalidValue = *rc::gen::invalidFloat();
            float minVal = -100.0f;
            float maxVal = 100.0f;
            
            float result = validateAndClampFloat(invalidValue, minVal, maxVal);
            RC_ASSERT(std::isnan(result));
        });
    }
    
    SECTION("Vector validation detects invalid components") {
        rc::check("validateVector rejects vectors with invalid components", []() {
            float validComp = *rc::gen::validFiniteFloat();
            float invalidComp = *rc::gen::invalidFloat();
            
            // Test invalid X component
            Vec2 invalidX(invalidComp, validComp);
            RC_ASSERT(!validateVector(invalidX));
            
            // Test invalid Y component  
            Vec2 invalidY(validComp, invalidComp);
            RC_ASSERT(!validateVector(invalidY));
            
            // Test both invalid
            Vec2 bothInvalid(invalidComp, invalidComp);
            RC_ASSERT(!validateVector(bothInvalid));
        });
        
        rc::check("validateVector accepts vectors with valid components", []() {
            float x = *rc::gen::validFiniteFloat();
            float y = *rc::gen::validFiniteFloat();
            
            Vec2 valid(x, y);
            RC_ASSERT(validateVector(valid));
        });
    }
    
    SECTION("Vector sanitization replaces invalid components") {
        rc::check("sanitizeVector handles invalid components", []() {
            float validComp = *rc::gen::validFiniteFloat();
            float invalidComp = *rc::gen::invalidFloat();
            
            Vec2 mixed(invalidComp, validComp);
            Vec2 sanitized = sanitizeVector(mixed);
            
            RC_ASSERT(validateVector(sanitized));
            RC_ASSERT(sanitized.x == 0.0f);  // Invalid replaced with 0
            RC_ASSERT(sanitized.y == validComp);  // Valid preserved
        });
    }
    
    SECTION("Movement vector validation and normalization") {
        rc::check("validateAndNormalizeMovement rejects invalid vectors", []() {
            float validComp = *rc::gen::validDirection();
            float invalidComp = *rc::gen::invalidFloat();
            
            Vec2 invalid(invalidComp, validComp);
            Vec2 result = validateAndNormalizeMovement(invalid);
            
            RC_ASSERT(result.x == 0.0f);
            RC_ASSERT(result.y == 0.0f);
        });
        
        rc::check("validateAndNormalizeMovement normalizes large vectors", []() {
            Vec2 large = *rc::gen::extremelyLargeVector();
            RC_PRE(validateVector(large));
            
            Vec2 normalized = validateAndNormalizeMovement(large, 1.0f);
            RC_ASSERT(validateVector(normalized));
            
            float magnitude = normalized.length();
            RC_ASSERT(magnitude <= 1.0f + 1e-6f);  // Allow small floating-point error
        });
        
        rc::check("validateAndNormalizeMovement preserves small valid vectors", []() {
            float x = *rc::gen::validDirection();
            float y = *rc::gen::validDirection();
            Vec2 small(x, y);
            
            RC_PRE(small.length() <= 1.0f);
            
            Vec2 result = validateAndNormalizeMovement(small, 1.0f);
            RC_ASSERT(std::abs(result.x - x) < 1e-6f);
            RC_ASSERT(std::abs(result.y - y) < 1e-6f);
        });
        
        rc::check("validateAndNormalizeMovement rejects extremely large magnitudes", []() {
            Vec2 extreme = *rc::gen::extremelyLargeVector();
            RC_PRE(validateVector(extreme));
            RC_PRE(extreme.length() > 10000.0f);  // Extremely large
            
            Vec2 result = validateAndNormalizeMovement(extreme, 1.0f);
            RC_ASSERT(result.x == 0.0f);
            RC_ASSERT(result.y == 0.0f);
        });
        
        rc::check("validateAndNormalizeMovement handles very small vectors", []() {
            Vec2 tiny = *rc::gen::verySmallVector();
            RC_PRE(validateVector(tiny));
            
            Vec2 result = validateAndNormalizeMovement(tiny, 1.0f);
            // Very small vectors should be preserved if valid
            RC_ASSERT(validateVector(result));
        });
    }
    
    SECTION("Position validation with world bounds") {
        rc::check("validatePosition accepts positions within bounds", []() {
            Vec2 worldMin = Vec2(*rc::gen::validCoordinate(), *rc::gen::validCoordinate());
            Vec2 worldMax = Vec2(worldMin.x + 1000.0f, worldMin.y + 1000.0f);
            
            float x = *rc::gen::inRange(worldMin.x, worldMax.x);
            float y = *rc::gen::inRange(worldMin.y, worldMax.y);
            Vec2 position(x, y);
            
            RC_ASSERT(validatePosition(position, worldMin, worldMax));
        });
        
        rc::check("validatePosition rejects positions outside bounds", []() {
            Vec2 worldMin(-1000.0f, -1000.0f);
            Vec2 worldMax(1000.0f, 1000.0f);
            
            Vec2 outsidePos = Vec2(*rc::gen::extremeCoordinate(), *rc::gen::extremeCoordinate());
            RC_PRE(validateVector(outsidePos));
            RC_PRE(outsidePos.x < worldMin.x || outsidePos.x > worldMax.x ||
                   outsidePos.y < worldMin.y || outsidePos.y > worldMax.y);
            
            RC_ASSERT(!validatePosition(outsidePos, worldMin, worldMax));
        });
        
        rc::check("validatePosition rejects positions with invalid components", []() {
            Vec2 worldMin(-1000.0f, -1000.0f);
            Vec2 worldMax(1000.0f, 1000.0f);
            
            float validComp = *rc::gen::inRange(worldMin.x, worldMax.x);
            float invalidComp = *rc::gen::invalidFloat();
            
            Vec2 invalidPos(invalidComp, validComp);
            RC_ASSERT(!validatePosition(invalidPos, worldMin, worldMax));
        });
    }
    
    SECTION("Position sanitization clamps to bounds") {
        rc::check("sanitizePosition clamps out-of-bounds positions", []() {
            Vec2 worldMin(-1000.0f, -1000.0f);
            Vec2 worldMax(1000.0f, 1000.0f);
            
            Vec2 outsidePos = Vec2(*rc::gen::extremeCoordinate(), *rc::gen::extremeCoordinate());
            RC_PRE(validateVector(outsidePos));
            
            Vec2 sanitized = sanitizePosition(outsidePos, worldMin, worldMax);
            RC_ASSERT(validatePosition(sanitized, worldMin, worldMax));
            RC_ASSERT(sanitized.x >= worldMin.x && sanitized.x <= worldMax.x);
            RC_ASSERT(sanitized.y >= worldMin.y && sanitized.y <= worldMax.y);
        });
        
        rc::check("sanitizePosition handles invalid components", []() {
            Vec2 worldMin(-1000.0f, -1000.0f);
            Vec2 worldMax(1000.0f, 1000.0f);
            
            float validComp = *rc::gen::inRange(worldMin.x, worldMax.x);
            float invalidComp = *rc::gen::invalidFloat();
            
            Vec2 invalidPos(invalidComp, validComp);
            Vec2 sanitized = sanitizePosition(invalidPos, worldMin, worldMax);
            
            RC_ASSERT(validatePosition(sanitized, worldMin, worldMax));
            RC_ASSERT(sanitized.x == 0.0f);  // Invalid replaced with 0, then clamped
            RC_ASSERT(sanitized.y == validComp);
        });
    }
    
    SECTION("Radius validation with type-specific constraints") {
        rc::check("validateRadius accepts valid radius values", []() {
            float radius = *rc::gen::validRadius();
            float minRadius = *rc::gen::inRange(0.1f, 1.0f);
            float maxRadius = *rc::gen::inRange(100.0f, 1000.0f);
            
            if (radius >= minRadius && radius <= maxRadius) {
                RC_ASSERT(validateRadius(radius, minRadius, maxRadius));
            }
        });
        
        rc::check("validateRadius rejects invalid radius values", []() {
            float invalidRadius = *rc::gen::invalidRadius();
            float minRadius = 0.1f;
            float maxRadius = 1000.0f;
            
            RC_ASSERT(!validateRadius(invalidRadius, minRadius, maxRadius));
        });
        
        rc::check("validateRadius rejects NaN and infinity", []() {
            float invalidRadius = *rc::gen::invalidFloat();
            RC_ASSERT(!validateRadius(invalidRadius));
        });
    }
    
    SECTION("Radius sanitization clamps to valid range") {
        rc::check("sanitizeRadius clamps out-of-range values", []() {
            float minRadius = 1.0f;
            float maxRadius = 100.0f;
            float defaultRadius = 10.0f;
            
            // Test too small
            float tooSmall = *rc::gen::inRange(-100.0f, 0.5f);
            float sanitizedSmall = sanitizeRadius(tooSmall, minRadius, maxRadius, defaultRadius);
            RC_ASSERT(sanitizedSmall >= minRadius);
            
            // Test too large
            float tooLarge = *rc::gen::inRange(200.0f, 1000.0f);
            float sanitizedLarge = sanitizeRadius(tooLarge, minRadius, maxRadius, defaultRadius);
            RC_ASSERT(sanitizedLarge <= maxRadius);
        });
        
        rc::check("sanitizeRadius handles invalid input", []() {
            float invalidRadius = *rc::gen::invalidFloat();
            float defaultRadius = 10.0f;
            
            float sanitized = sanitizeRadius(invalidRadius, 1.0f, 100.0f, defaultRadius);
            RC_ASSERT(sanitized == defaultRadius);
            RC_ASSERT(validateRadius(sanitized, 1.0f, 100.0f));
        });
    }
    
    SECTION("String validation detects invalid strings") {
        rc::check("validateString rejects empty strings", []() {
            std::string emptyStr = *rc::gen::emptyOrWhitespaceString();
            RC_ASSERT(!validateString(emptyStr.c_str(), emptyStr.length() + 1));
        });
        
        rc::check("validateString rejects non-null-terminated strings", []() {
            std::vector<char> nonNullTerm = *rc::gen::nonNullTerminatedString();
            RC_ASSERT(!validateString(nonNullTerm.data(), nonNullTerm.size()));
        });
        
        rc::check("validateString accepts valid strings", []() {
            std::string validStr = *rc::gen::validPlayerName();
            RC_ASSERT(validateString(validStr.c_str(), validStr.length() + 1));
        });
        
        rc::check("validateString rejects null pointer", []() {
            RC_ASSERT(!validateString(nullptr, 10));
        });
    }
    
    SECTION("Entity ID validation") {
        rc::check("validateEntityId rejects zero", []() {
            uint32_t zeroId = *rc::gen::invalidEntityId();
            RC_ASSERT(!validateEntityId(zeroId));
        });
        
        rc::check("validateEntityId accepts non-zero values", []() {
            uint32_t validId = *rc::gen::validEntityId();
            RC_ASSERT(validateEntityId(validId));
        });
    }
    
    SECTION("World dimension validation") {
        rc::check("validateWorldDimensions rejects invalid dimensions", []() {
            uint16_t invalidWidth = *rc::gen::invalidWorldDimension();
            uint16_t invalidHeight = *rc::gen::invalidWorldDimension();
            
            RC_ASSERT(!validateWorldDimensions(invalidWidth, 1000));
            RC_ASSERT(!validateWorldDimensions(1000, invalidHeight));
            RC_ASSERT(!validateWorldDimensions(invalidWidth, invalidHeight));
        });
        
        rc::check("validateWorldDimensions accepts valid dimensions", []() {
            uint16_t validWidth = *rc::gen::validWorldDimension();
            uint16_t validHeight = *rc::gen::validWorldDimension();
            
            RC_ASSERT(validateWorldDimensions(validWidth, validHeight));
        });
    }
    
    SECTION("Input message validation comprehensive checks") {
        rc::check("validateInput rejects messages with invalid direction components", []() {
            Input input = {};
            input.header.type = MessageType::INPUT;
            input.header.length = sizeof(Input);
            input.sequence = *rc::gen::arbitrary<uint32_t>();
            
            float validComp = *rc::gen::validDirection();
            float invalidComp = *rc::gen::invalidFloat();
            
            // Test invalid X
            input.deltaX = invalidComp;
            input.deltaY = validComp;
            RC_ASSERT(!validateInput(input));
            
            // Test invalid Y
            input.deltaX = validComp;
            input.deltaY = invalidComp;
            RC_ASSERT(!validateInput(input));
        });
        
        rc::check("validateInput rejects out-of-range direction components", []() {
            Input input = {};
            input.header.type = MessageType::INPUT;
            input.header.length = sizeof(Input);
            input.sequence = *rc::gen::arbitrary<uint32_t>();
            
            float validComp = *rc::gen::validDirection();
            float outOfRange = *rc::gen::outOfRangeDirection();
            
            // Test out-of-range X
            input.deltaX = outOfRange;
            input.deltaY = validComp;
            RC_ASSERT(!validateInput(input));
            
            // Test out-of-range Y
            input.deltaX = validComp;
            input.deltaY = outOfRange;
            RC_ASSERT(!validateInput(input));
        });
        
        rc::check("validateInput rejects very small non-zero vectors", []() {
            Input input = {};
            input.header.type = MessageType::INPUT;
            input.header.length = sizeof(Input);
            input.sequence = *rc::gen::arbitrary<uint32_t>();
            
            Vec2 tiny = *rc::gen::verySmallVector();
            RC_PRE(validateVector(tiny));
            RC_PRE(tiny.length() > 0.0f && tiny.length() < 1e-6f);
            
            input.deltaX = tiny.x;
            input.deltaY = tiny.y;
            RC_ASSERT(!validateInput(input));
        });
        
        rc::check("validateInput accepts valid input messages", []() {
            Input input = {};
            input.header.type = MessageType::INPUT;
            input.header.length = sizeof(Input);
            input.sequence = *rc::gen::arbitrary<uint32_t>();
            input.deltaX = *rc::gen::validDirection();
            input.deltaY = *rc::gen::validDirection();
            
            RC_ASSERT(validateInput(input));
        });
    }
    
    SECTION("Join request validation") {
        rc::check("validateJoinRequest rejects invalid player names", []() {
            JoinRequest request = {};
            request.header.type = MessageType::JOIN_REQUEST;
            request.header.length = sizeof(JoinRequest);
            
            std::string invalidName = *rc::gen::emptyOrWhitespaceString();
            std::strncpy(request.playerName, invalidName.c_str(), 31);
            request.playerName[31] = '\0';
            
            RC_ASSERT(!validateJoinRequest(request));
        });
        
        rc::check("validateJoinRequest accepts valid requests", []() {
            std::string validName = *rc::gen::validPlayerName();
            JoinRequest request = createJoinRequest(validName);
            
            RC_ASSERT(validateJoinRequest(request));
        });
    }
    
    SECTION("Entity data validation with comprehensive checks") {
        rc::check("validateEntityData rejects invalid entity IDs", []() {
            EntityData entity = {};
            entity.id = 0;  // Invalid
            entity.type = EntityType::PLAYER;
            entity.x = *rc::gen::validCoordinate();
            entity.y = *rc::gen::validCoordinate();
            entity.radius = *rc::gen::validRadius();
            
            RC_ASSERT(!validateEntityData(entity));
        });
        
        rc::check("validateEntityData rejects invalid coordinates", []() {
            EntityData entity = {};
            entity.id = *rc::gen::validEntityId();
            entity.type = EntityType::PLAYER;
            entity.radius = *rc::gen::validRadius();
            
            float validCoord = *rc::gen::validCoordinate();
            float invalidCoord = *rc::gen::invalidFloat();
            
            // Test invalid X
            entity.x = invalidCoord;
            entity.y = validCoord;
            RC_ASSERT(!validateEntityData(entity));
            
            // Test invalid Y
            entity.x = validCoord;
            entity.y = invalidCoord;
            RC_ASSERT(!validateEntityData(entity));
        });
        
        rc::check("validateEntityData rejects positions outside world bounds", []() {
            EntityData entity = {};
            entity.id = *rc::gen::validEntityId();
            entity.type = EntityType::PLAYER;
            entity.radius = *rc::gen::validRadius();
            
            Vec2 worldMin(-1000.0f, -1000.0f);
            Vec2 worldMax(1000.0f, 1000.0f);
            
            Vec2 outsidePos = Vec2(*rc::gen::extremeCoordinate(), *rc::gen::extremeCoordinate());
            RC_PRE(validateVector(outsidePos));
            RC_PRE(outsidePos.x < worldMin.x || outsidePos.x > worldMax.x ||
                   outsidePos.y < worldMin.y || outsidePos.y > worldMax.y);
            
            entity.x = outsidePos.x;
            entity.y = outsidePos.y;
            
            RC_ASSERT(!validateEntityData(entity, worldMin, worldMax));
        });
        
        rc::check("validateEntityData enforces type-specific radius constraints", []() {
            EntityData pellet = {};
            pellet.id = *rc::gen::validEntityId();
            pellet.type = EntityType::PELLET;
            pellet.x = *rc::gen::validCoordinate();
            pellet.y = *rc::gen::validCoordinate();
            
            // Test radius too small for pellet
            pellet.radius = 0.1f;
            RC_ASSERT(!validateEntityData(pellet));
            
            // Test radius too large for pellet
            pellet.radius = 15.0f;
            RC_ASSERT(!validateEntityData(pellet));
            
            // Test valid pellet radius
            pellet.radius = 3.0f;
            RC_ASSERT(validateEntityData(pellet));
        });
        
        rc::check("validateEntityData accepts valid entity data", []() {
            EntityData entity = {};
            entity.id = *rc::gen::validEntityId();
            entity.type = EntityType::PLAYER;
            entity.x = *rc::gen::validCoordinate();
            entity.y = *rc::gen::validCoordinate();
            entity.radius = *rc::gen::validRadius();
            
            RC_ASSERT(validateEntityData(entity));
        });
    }
    
    SECTION("Input sanitization preserves valid data and fixes invalid data") {
        rc::check("sanitizeInput normalizes large direction vectors", []() {
            Input input = {};
            input.header.type = MessageType::INPUT;
            input.header.length = sizeof(Input);
            input.sequence = *rc::gen::arbitrary<uint32_t>();
            
            Vec2 large = *rc::gen::extremelyLargeVector();
            RC_PRE(validateVector(large));
            RC_PRE(large.length() > 1.0f);
            
            input.deltaX = large.x;
            input.deltaY = large.y;
            
            RC_ASSERT(sanitizeInput(input));
            RC_ASSERT(validateInput(input));
            
            float magnitude = std::sqrt(input.deltaX * input.deltaX + input.deltaY * input.deltaY);
            RC_ASSERT(magnitude <= 1.0f + 1e-6f);
        });
        
        rc::check("sanitizeInput handles invalid direction components", []() {
            Input input = {};
            input.header.type = MessageType::INPUT;
            input.header.length = sizeof(Input);
            input.sequence = *rc::gen::arbitrary<uint32_t>();
            
            float invalidComp = *rc::gen::invalidFloat();
            input.deltaX = invalidComp;
            input.deltaY = 0.5f;
            
            RC_ASSERT(sanitizeInput(input));
            RC_ASSERT(validateInput(input));
            RC_ASSERT(input.deltaX == 0.0f);
            RC_ASSERT(input.deltaY == 0.0f);
        });
    }
    
    SECTION("Entity data sanitization fixes invalid data") {
        rc::check("sanitizeEntityData clamps positions to world bounds", []() {
            EntityData entity = {};
            entity.id = *rc::gen::validEntityId();
            entity.type = EntityType::PLAYER;
            entity.radius = *rc::gen::validRadius();
            
            Vec2 worldMin(-1000.0f, -1000.0f);
            Vec2 worldMax(1000.0f, 1000.0f);
            
            Vec2 outsidePos = Vec2(*rc::gen::extremeCoordinate(), *rc::gen::extremeCoordinate());
            RC_PRE(validateVector(outsidePos));
            
            entity.x = outsidePos.x;
            entity.y = outsidePos.y;
            
            RC_ASSERT(sanitizeEntityData(entity, worldMin, worldMax));
            RC_ASSERT(validateEntityData(entity, worldMin, worldMax));
            RC_ASSERT(entity.x >= worldMin.x && entity.x <= worldMax.x);
            RC_ASSERT(entity.y >= worldMin.y && entity.y <= worldMax.y);
        });
        
        rc::check("sanitizeEntityData fixes invalid coordinates", []() {
            EntityData entity = {};
            entity.id = *rc::gen::validEntityId();
            entity.type = EntityType::PLAYER;
            entity.radius = *rc::gen::validRadius();
            
            Vec2 worldMin(-1000.0f, -1000.0f);
            Vec2 worldMax(1000.0f, 1000.0f);
            
            float invalidCoord = *rc::gen::invalidFloat();
            entity.x = invalidCoord;
            entity.y = *rc::gen::validCoordinate();
            
            RC_ASSERT(sanitizeEntityData(entity, worldMin, worldMax));
            RC_ASSERT(validateEntityData(entity, worldMin, worldMax));
            RC_ASSERT(entity.x == 0.0f);  // Invalid replaced with 0, then clamped
        });
        
        rc::check("sanitizeEntityData fixes invalid radius", []() {
            EntityData entity = {};
            entity.id = *rc::gen::validEntityId();
            entity.type = EntityType::PLAYER;
            entity.x = *rc::gen::validCoordinate();
            entity.y = *rc::gen::validCoordinate();
            
            Vec2 worldMin(-1000.0f, -1000.0f);
            Vec2 worldMax(1000.0f, 1000.0f);
            
            float invalidRadius = *rc::gen::invalidRadius();
            entity.radius = invalidRadius;
            
            RC_ASSERT(sanitizeEntityData(entity, worldMin, worldMax));
            RC_ASSERT(validateEntityData(entity, worldMin, worldMax));
            RC_ASSERT(entity.radius > 0.0f);
            RC_ASSERT(entity.radius >= 1.0f);  // Player minimum radius
        });
    }
    
    SECTION("Rate limiting validation") {
        rc::check("validateRateLimit enforces minimum intervals", []() {
            uint64_t lastTime = *rc::gen::inRange<uint64_t>(1000, 10000);
            uint64_t minInterval = *rc::gen::inRange<uint64_t>(10, 100);
            
            // Test too soon
            uint64_t tooSoon = lastTime + minInterval - 1;
            RC_ASSERT(!validateRateLimit(lastTime, tooSoon, minInterval));
            
            // Test just right
            uint64_t justRight = lastTime + minInterval;
            RC_ASSERT(validateRateLimit(lastTime, justRight, minInterval));
            
            // Test well after
            uint64_t wellAfter = lastTime + minInterval * 2;
            RC_ASSERT(validateRateLimit(lastTime, wellAfter, minInterval));
        });
        
        rc::check("validateRateLimit handles clock going backwards", []() {
            uint64_t lastTime = *rc::gen::inRange<uint64_t>(1000, 10000);
            uint64_t currentTime = *rc::gen::inRange<uint64_t>(0, 999);
            RC_PRE(currentTime < lastTime);
            
            // Should allow message when clock goes backwards
            RC_ASSERT(validateRateLimit(lastTime, currentTime, 16));
        });
    }
    
    SECTION("Message size validation") {
        rc::check("validateMessageSize rejects oversized messages", []() {
            size_t messageSize = *rc::gen::inRange<size_t>(MAX_MESSAGE_SIZE + 1, MAX_MESSAGE_SIZE * 2);
            size_t bufferSize = *rc::gen::inRange<size_t>(messageSize, messageSize * 2);
            
            RC_ASSERT(!validateMessageSize(messageSize, bufferSize));
        });
        
        rc::check("validateMessageSize rejects zero-sized messages", []() {
            size_t bufferSize = *rc::gen::inRange<size_t>(100, 1000);
            RC_ASSERT(!validateMessageSize(0, bufferSize));
        });
        
        rc::check("validateMessageSize rejects messages larger than buffer", []() {
            size_t bufferSize = *rc::gen::inRange<size_t>(100, 1000);
            size_t messageSize = *rc::gen::inRange<size_t>(bufferSize + 1, bufferSize * 2);
            
            RC_ASSERT(!validateMessageSize(messageSize, bufferSize));
        });
        
        rc::check("validateMessageSize accepts valid message sizes", []() {
            size_t bufferSize = *rc::gen::inRange<size_t>(100, MAX_MESSAGE_SIZE);
            size_t messageSize = *rc::gen::inRange<size_t>(1, bufferSize);
            
            RC_ASSERT(validateMessageSize(messageSize, bufferSize));
        });
    }
}