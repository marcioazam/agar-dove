/**
 * @file test_json_parser.cpp
 * @brief Tests for simple JSON parser
 *
 * Tests JSON parsing capabilities and edge cases.
 *
 * Test Coverage:
 * - Primitive types (null, bool, number, string)
 * - Objects and nested objects
 * - Arrays
 * - Escape sequences
 * - Error handling
 * - Server config parsing
 */

#include "../src/config/simple_json_parser.hpp"
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

using namespace agar::json;

TEST_CASE("JSON Parser - Primitive types", "[json][primitives]") {
    SECTION("Parse null") {
        auto result = SimpleJsonParser::parse("null");
        REQUIRE(result.has_value());
        REQUIRE(std::holds_alternative<JsonNull>(*result));
    }

    SECTION("Parse true") {
        auto result = SimpleJsonParser::parse("true");
        REQUIRE(result.has_value());
        REQUIRE(std::holds_alternative<JsonBool>(*result));
        REQUIRE(std::get<JsonBool>(*result) == true);
    }

    SECTION("Parse false") {
        auto result = SimpleJsonParser::parse("false");
        REQUIRE(result.has_value());
        REQUIRE(std::holds_alternative<JsonBool>(*result));
        REQUIRE(std::get<JsonBool>(*result) == false);
    }

    SECTION("Parse integer") {
        auto result = SimpleJsonParser::parse("42");
        REQUIRE(result.has_value());
        REQUIRE(std::holds_alternative<JsonNumber>(*result));
        REQUIRE(std::get<JsonNumber>(*result) == Catch::Approx(42.0));
    }

    SECTION("Parse negative integer") {
        auto result = SimpleJsonParser::parse("-42");
        REQUIRE(result.has_value());
        REQUIRE(std::get<JsonNumber>(*result) == Catch::Approx(-42.0));
    }

    SECTION("Parse decimal") {
        auto result = SimpleJsonParser::parse("3.14159");
        REQUIRE(result.has_value());
        REQUIRE(std::get<JsonNumber>(*result) == Catch::Approx(3.14159));
    }

    SECTION("Parse scientific notation") {
        auto result = SimpleJsonParser::parse("1.5e10");
        REQUIRE(result.has_value());
        REQUIRE(std::get<JsonNumber>(*result) == Catch::Approx(1.5e10));
    }

    SECTION("Parse string") {
        auto result = SimpleJsonParser::parse("\"hello world\"");
        REQUIRE(result.has_value());
        REQUIRE(std::holds_alternative<JsonString>(*result));
        REQUIRE(std::get<JsonString>(*result) == "hello world");
    }

    SECTION("Parse empty string") {
        auto result = SimpleJsonParser::parse("\"\"");
        REQUIRE(result.has_value());
        REQUIRE(std::get<JsonString>(*result) == "");
    }
}

TEST_CASE("JSON Parser - String escape sequences", "[json][strings]") {
    SECTION("Escaped quote") {
        auto result = SimpleJsonParser::parse("\"He said \\\"hello\\\"\"");
        REQUIRE(result.has_value());
        REQUIRE(std::get<JsonString>(*result) == "He said \"hello\"");
    }

    SECTION("Escaped backslash") {
        auto result = SimpleJsonParser::parse("\"C:\\\\path\\\\to\\\\file\"");
        REQUIRE(result.has_value());
        REQUIRE(std::get<JsonString>(*result) == "C:\\path\\to\\file");
    }

    SECTION("Escaped newline") {
        auto result = SimpleJsonParser::parse("\"line1\\nline2\"");
        REQUIRE(result.has_value());
        REQUIRE(std::get<JsonString>(*result) == "line1\nline2");
    }

    SECTION("Escaped tab") {
        auto result = SimpleJsonParser::parse("\"col1\\tcol2\"");
        REQUIRE(result.has_value());
        REQUIRE(std::get<JsonString>(*result) == "col1\tcol2");
    }

    SECTION("Multiple escapes") {
        auto result = SimpleJsonParser::parse("\"\\n\\t\\r\\\\\\\"\"");
        REQUIRE(result.has_value());
        REQUIRE(std::get<JsonString>(*result) == "\n\t\r\\\"");
    }
}

TEST_CASE("JSON Parser - Objects", "[json][objects]") {
    SECTION("Empty object") {
        auto result = SimpleJsonParser::parse("{}");
        REQUIRE(result.has_value());
        REQUIRE(std::holds_alternative<JsonObject>(*result));

        auto& obj = std::get<JsonObject>(*result);
        REQUIRE(obj.values.empty());
    }

    SECTION("Simple object") {
        auto result = SimpleJsonParser::parse("{\"key\": \"value\"}");
        REQUIRE(result.has_value());

        auto& obj = std::get<JsonObject>(*result);
        REQUIRE(obj.has("key"));
        REQUIRE(std::get<JsonString>(obj.get("key")) == "value");
    }

    SECTION("Object with multiple fields") {
        auto result = SimpleJsonParser::parse(R"({
            "name": "Alice",
            "age": 30,
            "active": true
        })");
        REQUIRE(result.has_value());

        auto& obj = std::get<JsonObject>(*result);
        REQUIRE(std::get<JsonString>(obj.get("name")) == "Alice");
        REQUIRE(std::get<JsonNumber>(obj.get("age")) == Catch::Approx(30.0));
        REQUIRE(std::get<JsonBool>(obj.get("active")) == true);
    }

    SECTION("Nested objects") {
        auto result = SimpleJsonParser::parse(R"({
            "user": {
                "name": "Bob",
                "email": "bob@example.com"
            }
        })");
        REQUIRE(result.has_value());

        auto& obj = std::get<JsonObject>(*result);
        auto user = obj.getObject("user");
        REQUIRE(user.has_value());
        REQUIRE(std::get<JsonString>(user->get("name")) == "Bob");
    }
}

TEST_CASE("JSON Parser - Arrays", "[json][arrays]") {
    SECTION("Empty array") {
        auto result = SimpleJsonParser::parse("[]");
        REQUIRE(result.has_value());
        REQUIRE(std::holds_alternative<JsonArray>(*result));

        auto& arr = std::get<JsonArray>(*result);
        REQUIRE(arr.size() == 0);
    }

    SECTION("Number array") {
        auto result = SimpleJsonParser::parse("[1, 2, 3, 4, 5]");
        REQUIRE(result.has_value());

        auto& arr = std::get<JsonArray>(*result);
        REQUIRE(arr.size() == 5);
        REQUIRE(std::get<JsonNumber>(arr[0]) == Catch::Approx(1.0));
        REQUIRE(std::get<JsonNumber>(arr[4]) == Catch::Approx(5.0));
    }

    SECTION("String array") {
        auto result = SimpleJsonParser::parse("[\"apple\", \"banana\", \"cherry\"]");
        REQUIRE(result.has_value());

        auto& arr = std::get<JsonArray>(*result);
        REQUIRE(arr.size() == 3);
        REQUIRE(std::get<JsonString>(arr[0]) == "apple");
        REQUIRE(std::get<JsonString>(arr[2]) == "cherry");
    }

    SECTION("Mixed type array") {
        auto result = SimpleJsonParser::parse("[1, \"two\", true, null]");
        REQUIRE(result.has_value());

        auto& arr = std::get<JsonArray>(*result);
        REQUIRE(arr.size() == 4);
        REQUIRE(std::holds_alternative<JsonNumber>(arr[0]));
        REQUIRE(std::holds_alternative<JsonString>(arr[1]));
        REQUIRE(std::holds_alternative<JsonBool>(arr[2]));
        REQUIRE(std::holds_alternative<JsonNull>(arr[3]));
    }

    SECTION("Nested arrays") {
        auto result = SimpleJsonParser::parse("[[1, 2], [3, 4]]");
        REQUIRE(result.has_value());

        auto& arr = std::get<JsonArray>(*result);
        REQUIRE(arr.size() == 2);

        auto& inner1 = std::get<JsonArray>(arr[0]);
        REQUIRE(inner1.size() == 2);
        REQUIRE(std::get<JsonNumber>(inner1[0]) == Catch::Approx(1.0));
    }
}

TEST_CASE("JSON Parser - Whitespace handling", "[json][whitespace]") {
    SECTION("Leading whitespace") {
        auto result = SimpleJsonParser::parse("   {\"key\": \"value\"}");
        REQUIRE(result.has_value());
    }

    SECTION("Trailing whitespace") {
        auto result = SimpleJsonParser::parse("{\"key\": \"value\"}   ");
        REQUIRE(result.has_value());
    }

    SECTION("Whitespace around values") {
        auto result = SimpleJsonParser::parse("{ \"key\" : \"value\" }");
        REQUIRE(result.has_value());
    }

    SECTION("Newlines and tabs") {
        auto result = SimpleJsonParser::parse("{\n\t\"key\":\n\t\"value\"\n}");
        REQUIRE(result.has_value());
    }
}

TEST_CASE("JSON Parser - Error handling", "[json][errors]") {
    SECTION("Invalid JSON syntax") {
        auto result = SimpleJsonParser::parse("{invalid}");
        REQUIRE_FALSE(result.has_value());
    }

    SECTION("Unclosed object") {
        auto result = SimpleJsonParser::parse("{\"key\": \"value\"");
        REQUIRE_FALSE(result.has_value());
    }

    SECTION("Unclosed array") {
        auto result = SimpleJsonParser::parse("[1, 2, 3");
        REQUIRE_FALSE(result.has_value());
    }

    SECTION("Unclosed string") {
        auto result = SimpleJsonParser::parse("\"unclosed");
        REQUIRE_FALSE(result.has_value());
    }

    SECTION("Invalid escape sequence") {
        auto result = SimpleJsonParser::parse("\"\\x\"");
        REQUIRE_FALSE(result.has_value());
    }

    SECTION("Empty input") {
        auto result = SimpleJsonParser::parse("");
        REQUIRE_FALSE(result.has_value());
    }

    SECTION("Invalid number") {
        auto result = SimpleJsonParser::parse("123.456.789");
        REQUIRE_FALSE(result.has_value());
    }
}

TEST_CASE("JSON Parser - JsonObject helper methods", "[json][object]") {
    auto result = SimpleJsonParser::parse(R"({
        "string": "value",
        "number": 42,
        "bool": true,
        "nested": {
            "key": "nested_value"
        },
        "array": [1, 2, 3]
    })");
    REQUIRE(result.has_value());

    auto& obj = std::get<JsonObject>(*result);

    SECTION("has() method") {
        REQUIRE(obj.has("string"));
        REQUIRE(obj.has("number"));
        REQUIRE_FALSE(obj.has("nonexistent"));
    }

    SECTION("getAs() with existing key") {
        REQUIRE(obj.getAs<JsonString>("string") == "value");
        REQUIRE(obj.getAs<JsonNumber>("number") == Catch::Approx(42.0));
        REQUIRE(obj.getAs<JsonBool>("bool") == true);
    }

    SECTION("getAs() with default value") {
        REQUIRE(obj.getAs<JsonString>("nonexistent", "default") == "default");
        REQUIRE(obj.getAs<JsonNumber>("nonexistent", 99.0) == Catch::Approx(99.0));
    }

    SECTION("getObject() method") {
        auto nested = obj.getObject("nested");
        REQUIRE(nested.has_value());
        REQUIRE(std::get<JsonString>(nested->get("key")) == "nested_value");
    }

    SECTION("getObject() with nonexistent key") {
        auto result = obj.getObject("nonexistent");
        REQUIRE_FALSE(result.has_value());
    }

    SECTION("getArray() method") {
        auto array = obj.getArray("array");
        REQUIRE(array.has_value());
        REQUIRE(array->size() == 3);
    }

    SECTION("getArray() with nonexistent key") {
        auto result = obj.getArray("nonexistent");
        REQUIRE_FALSE(result.has_value());
    }
}

TEST_CASE("JSON Parser - Server configuration parsing", "[json][config]") {
    std::string config_json = R"({
        "network": {
            "bindAddress": "0.0.0.0",
            "port": 8080,
            "maxConnections": 1000,
            "enableEncryption": false
        },
        "world": {
            "width": 2000.0,
            "height": 2000.0,
            "pelletCount": 500
        },
        "security": {
            "enableAntiCheat": true,
            "maxPlayersPerIP": 5,
            "bannedIPs": ["192.168.1.100", "10.0.0.50"]
        }
    })";

    SECTION("Parse complete config") {
        auto result = SimpleJsonParser::parse(config_json);
        REQUIRE(result.has_value());

        auto& root = std::get<JsonObject>(*result);
        REQUIRE(root.has("network"));
        REQUIRE(root.has("world"));
        REQUIRE(root.has("security"));
    }

    SECTION("Extract network config") {
        auto result = SimpleJsonParser::parse(config_json);
        auto& root = std::get<JsonObject>(*result);

        auto network = root.getObject("network");
        REQUIRE(network.has_value());
        REQUIRE(network->getAs<JsonString>("bindAddress") == "0.0.0.0");
        REQUIRE(network->getAs<JsonNumber>("port") == Catch::Approx(8080.0));
        REQUIRE(network->getAs<JsonNumber>("maxConnections") == Catch::Approx(1000.0));
        REQUIRE(network->getAs<JsonBool>("enableEncryption") == false);
    }

    SECTION("Extract world config") {
        auto result = SimpleJsonParser::parse(config_json);
        auto& root = std::get<JsonObject>(*result);

        auto world = root.getObject("world");
        REQUIRE(world.has_value());
        REQUIRE(world->getAs<JsonNumber>("width") == Catch::Approx(2000.0));
        REQUIRE(world->getAs<JsonNumber>("height") == Catch::Approx(2000.0));
        REQUIRE(world->getAs<JsonNumber>("pelletCount") == Catch::Approx(500.0));
    }

    SECTION("Extract security config with arrays") {
        auto result = SimpleJsonParser::parse(config_json);
        auto& root = std::get<JsonObject>(*result);

        auto security = root.getObject("security");
        REQUIRE(security.has_value());
        REQUIRE(security->getAs<JsonBool>("enableAntiCheat") == true);
        REQUIRE(security->getAs<JsonNumber>("maxPlayersPerIP") == Catch::Approx(5.0));

        auto banned_ips = security->getArray("bannedIPs");
        REQUIRE(banned_ips.has_value());
        REQUIRE(banned_ips->size() == 2);
        REQUIRE(std::get<JsonString>((*banned_ips)[0]) == "192.168.1.100");
        REQUIRE(std::get<JsonString>((*banned_ips)[1]) == "10.0.0.50");
    }
}

TEST_CASE("JSON Parser - Edge cases", "[json][edge]") {
    SECTION("Very large number") {
        auto result = SimpleJsonParser::parse("1.7976931348623157e+308");
        REQUIRE(result.has_value());
        REQUIRE(std::holds_alternative<JsonNumber>(*result));
    }

    SECTION("Very small number") {
        auto result = SimpleJsonParser::parse("2.2250738585072014e-308");
        REQUIRE(result.has_value());
        REQUIRE(std::holds_alternative<JsonNumber>(*result));
    }

    SECTION("Zero") {
        auto result = SimpleJsonParser::parse("0");
        REQUIRE(result.has_value());
        REQUIRE(std::get<JsonNumber>(*result) == Catch::Approx(0.0));
    }

    SECTION("Negative zero") {
        auto result = SimpleJsonParser::parse("-0");
        REQUIRE(result.has_value());
    }

    SECTION("Object with trailing comma (invalid)") {
        auto result = SimpleJsonParser::parse("{\"key\": \"value\",}");
        REQUIRE_FALSE(result.has_value());
    }

    SECTION("Array with trailing comma (invalid)") {
        auto result = SimpleJsonParser::parse("[1, 2, 3,]");
        REQUIRE_FALSE(result.has_value());
    }

    SECTION("Deeply nested structure") {
        std::string deep_json = "{\"a\":{\"b\":{\"c\":{\"d\":{\"e\":\"value\"}}}}}";
        auto result = SimpleJsonParser::parse(deep_json);
        REQUIRE(result.has_value());

        auto& root = std::get<JsonObject>(*result);
        auto a = root.getObject("a");
        REQUIRE(a.has_value());

        auto b = a->getObject("b");
        REQUIRE(b.has_value());

        auto c = b->getObject("c");
        REQUIRE(c.has_value());

        auto d = c->getObject("d");
        REQUIRE(d.has_value());

        REQUIRE(std::get<JsonString>(d->get("e")) == "value");
    }
}

TEST_CASE("JSON Parser - Real-world examples", "[json][realworld]") {
    SECTION("Partial config with missing sections") {
        std::string partial_json = R"({
            "network": {
                "port": 9090
            }
        })";

        auto result = SimpleJsonParser::parse(partial_json);
        REQUIRE(result.has_value());

        auto& root = std::get<JsonObject>(*result);
        auto network = root.getObject("network");
        REQUIRE(network.has_value());
        REQUIRE(network->getAs<JsonNumber>("port") == Catch::Approx(9090.0));

        // Missing sections return nullopt
        REQUIRE_FALSE(root.getObject("world").has_value());
    }

    SECTION("IP address list") {
        std::string ip_json = R"({
            "bannedIPs": [
                "192.168.1.100",
                "10.0.0.50",
                "172.16.0.10"
            ]
        })";

        auto result = SimpleJsonParser::parse(ip_json);
        REQUIRE(result.has_value());

        auto& root = std::get<JsonObject>(*result);
        auto ips = root.getArray("bannedIPs");
        REQUIRE(ips.has_value());
        REQUIRE(ips->size() == 3);
    }

    SECTION("Mixed configuration types") {
        std::string mixed_json = R"({
            "server": {
                "name": "Production Server",
                "enabled": true,
                "maxPlayers": 1000,
                "settings": {
                    "pvp": true,
                    "difficulty": 5.5
                }
            }
        })";

        auto result = SimpleJsonParser::parse(mixed_json);
        REQUIRE(result.has_value());

        auto& root = std::get<JsonObject>(*result);
        auto server = root.getObject("server");
        REQUIRE(server.has_value());

        auto settings = server->getObject("settings");
        REQUIRE(settings.has_value());
        REQUIRE(settings->getAs<JsonBool>("pvp") == true);
        REQUIRE(settings->getAs<JsonNumber>("difficulty") == Catch::Approx(5.5));
    }
}
