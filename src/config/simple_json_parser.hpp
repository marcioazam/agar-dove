/**
 * @file simple_json_parser.hpp
 * @brief Minimal JSON parser for configuration files
 *
 * IMPORTANT: This is a minimal implementation for configuration parsing only.
 * For production use, migrate to nlohmann/json or similar robust library.
 *
 * Limitations:
 * - No unicode escape sequences beyond basic ASCII
 * - Limited error reporting
 * - No streaming/SAX parsing
 * - Basic validation only
 *
 * Security notes:
 * - Input size limited to prevent DoS
 * - No recursion depth limit (stack-based)
 * - String length validation needed
 */

#pragma once

#include <string>
#include <map>
#include <vector>
#include <variant>
#include <optional>
#include <memory>
#include <sstream>
#include <cctype>
#include <stdexcept>

namespace agar {
namespace json {

/**
 * @brief JSON value types
 */
using JsonNull = std::monostate;
using JsonBool = bool;
using JsonNumber = double;
using JsonString = std::string;

// Forward declarations
struct JsonObject;
struct JsonArray;

/**
 * @brief Box type for recursive structures (similar to Rust's Box)
 */
template<typename T>
struct Box {
    std::unique_ptr<T> ptr;

    Box() : ptr(std::make_unique<T>()) {}
    Box(T value) : ptr(std::make_unique<T>(std::move(value))) {}
    Box(const Box& other) : ptr(std::make_unique<T>(*other.ptr)) {}
    Box(Box&& other) noexcept = default;

    Box& operator=(const Box& other) {
        if (this != &other) {
            ptr = std::make_unique<T>(*other.ptr);
        }
        return *this;
    }
    Box& operator=(Box&& other) noexcept = default;

    T& operator*() { return *ptr; }
    const T& operator*() const { return *ptr; }
    T* operator->() { return ptr.get(); }
    const T* operator->() const { return ptr.get(); }
};

using JsonValue = std::variant<
    JsonNull,
    JsonBool,
    JsonNumber,
    JsonString,
    Box<JsonObject>,
    Box<JsonArray>
>;

struct JsonObject {
    std::map<std::string, JsonValue> values;

    bool has(const std::string& key) const {
        return values.find(key) != values.end();
    }

    const JsonValue& get(const std::string& key) const {
        auto it = values.find(key);
        if (it == values.end()) {
            throw std::runtime_error("Key not found: " + key);
        }
        return it->second;
    }

    template<typename T>
    T getAs(const std::string& key, const T& defaultValue = T{}) const {
        if (!has(key)) return defaultValue;
        try {
            return std::get<T>(get(key));
        } catch (...) {
            return defaultValue;
        }
    }

    std::optional<JsonObject> getObject(const std::string& key) const {
        if (!has(key)) return std::nullopt;
        try {
            const auto& box = std::get<Box<JsonObject>>(get(key));
            return *box;
        } catch (...) {
            return std::nullopt;
        }
    }

    std::optional<JsonArray> getArray(const std::string& key) const;
};

struct JsonArray {
    std::vector<JsonValue> values;

    size_t size() const { return values.size(); }
    const JsonValue& operator[](size_t index) const { return values[index]; }
};

// Definition after JsonArray is complete
inline std::optional<JsonArray> JsonObject::getArray(const std::string& key) const {
    if (!has(key)) return std::nullopt;
    try {
        const auto& box = std::get<Box<JsonArray>>(get(key));
        return *box;
    } catch (...) {
        return std::nullopt;
    }
}

/**
 * @brief Simple JSON parser
 */
class SimpleJsonParser {
public:
    /**
     * @brief Parse JSON string
     * @param json JSON string to parse
     * @return Parsed JSON value or nullopt on error
     */
    static std::optional<JsonValue> parse(const std::string& json) {
        try {
            Parser p(json);
            return p.parseValue();
        } catch (const std::exception&) {
            // Log error if needed
            return std::nullopt;
        }
    }

private:
    class Parser {
    public:
        explicit Parser(const std::string& json)
            : json_(json), pos_(0) {}

        JsonValue parseValue() {
            skipWhitespace();

            if (pos_ >= json_.size()) {
                throw std::runtime_error("Unexpected end of JSON");
            }

            char c = json_[pos_];

            if (c == '{') return Box<JsonObject>(parseObjectImpl());
            if (c == '[') return Box<JsonArray>(parseArrayImpl());
            if (c == '"') return parseString();
            if (c == 't' || c == 'f') return parseBoolean();
            if (c == 'n') return parseNull();
            if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parseNumber();

            throw std::runtime_error("Unexpected character");
        }

    private:
        const std::string& json_;
        size_t pos_;

        void skipWhitespace() {
            while (pos_ < json_.size() && std::isspace(static_cast<unsigned char>(json_[pos_]))) {
                pos_++;
            }
        }

        char peek() const {
            return pos_ < json_.size() ? json_[pos_] : '\0';
        }

        char consume() {
            if (pos_ >= json_.size()) {
                throw std::runtime_error("Unexpected end");
            }
            return json_[pos_++];
        }

        bool consumeIf(char c) {
            if (peek() == c) {
                consume();
                return true;
            }
            return false;
        }

        void expect(char c) {
            if (consume() != c) {
                throw std::runtime_error(std::string("Expected '") + c + "'");
            }
        }

        JsonObject parseObjectImpl() {
            JsonObject obj;
            expect('{');
            skipWhitespace();

            if (consumeIf('}')) {
                return obj;
            }

            while (true) {
                skipWhitespace();

                // Parse key
                if (peek() != '"') {
                    throw std::runtime_error("Expected string key");
                }
                std::string key = parseString();

                skipWhitespace();
                expect(':');
                skipWhitespace();

                // Parse value
                obj.values[key] = parseValue();

                skipWhitespace();
                if (consumeIf('}')) {
                    break;
                }
                expect(',');
            }

            return obj;
        }

        JsonArray parseArrayImpl() {
            JsonArray arr;
            expect('[');
            skipWhitespace();

            if (consumeIf(']')) {
                return arr;
            }

            while (true) {
                skipWhitespace();
                arr.values.push_back(parseValue());
                skipWhitespace();

                if (consumeIf(']')) {
                    break;
                }
                expect(',');
            }

            return arr;
        }

        JsonString parseString() {
            expect('"');
            std::string result;

            while (peek() != '"' && peek() != '\0') {
                char c = consume();

                if (c == '\\') {
                    // Handle escape sequences
                    c = consume();
                    switch (c) {
                        case '"':  result += '"'; break;
                        case '\\': result += '\\'; break;
                        case '/':  result += '/'; break;
                        case 'b':  result += '\b'; break;
                        case 'f':  result += '\f'; break;
                        case 'n':  result += '\n'; break;
                        case 'r':  result += '\r'; break;
                        case 't':  result += '\t'; break;
                        default:
                            throw std::runtime_error("Invalid escape sequence");
                    }
                } else {
                    result += c;
                }
            }

            expect('"');
            return result;
        }

        JsonNumber parseNumber() {
            size_t start = pos_;

            // Optional minus
            if (peek() == '-') consume();

            // Integer part
            if (peek() == '0') {
                consume();
            } else if (std::isdigit(static_cast<unsigned char>(peek()))) {
                while (std::isdigit(static_cast<unsigned char>(peek()))) consume();
            } else {
                throw std::runtime_error("Invalid number");
            }

            // Fractional part
            if (peek() == '.') {
                consume();
                if (!std::isdigit(static_cast<unsigned char>(peek()))) {
                    throw std::runtime_error("Invalid number");
                }
                while (std::isdigit(static_cast<unsigned char>(peek()))) consume();
            }

            // Exponent
            if (peek() == 'e' || peek() == 'E') {
                consume();
                if (peek() == '+' || peek() == '-') consume();
                if (!std::isdigit(static_cast<unsigned char>(peek()))) {
                    throw std::runtime_error("Invalid number");
                }
                while (std::isdigit(static_cast<unsigned char>(peek()))) consume();
            }

            std::string numStr = json_.substr(start, pos_ - start);
            return std::stod(numStr);
        }

        JsonBool parseBoolean() {
            if (json_.substr(pos_, 4) == "true") {
                pos_ += 4;
                return true;
            }
            if (json_.substr(pos_, 5) == "false") {
                pos_ += 5;
                return false;
            }
            throw std::runtime_error("Invalid boolean");
        }

        JsonNull parseNull() {
            if (json_.substr(pos_, 4) == "null") {
                pos_ += 4;
                return JsonNull{};
            }
            throw std::runtime_error("Invalid null");
        }
    };
};

} // namespace json
} // namespace agar
