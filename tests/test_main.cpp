#include <iostream>
#include <cassert>
#include <vector>
#include <string>
#include <cstring>

// We need to include the parsing logic from main.cpp
// For testing purposes, we'll extract the relevant parts

namespace agar {

// Copy the structures and functions we need to test from main.cpp
struct ClientConfig {
    std::string host = "127.0.0.1";
    uint16_t port = 7777;
    std::string playerName = "Player";
    bool showHelp = false;
    bool showVersion = false;
    bool verbose = false;
    
    bool isValid() const {
        return !host.empty() && 
               port > 0 && port <= 65535 && 
               !playerName.empty() && 
               playerName.length() <= 31; // MAX_PLAYER_NAME_LENGTH
    }
    
    std::string getValidationError() const {
        if (host.empty()) return "Host cannot be empty";
        if (port == 0) return "Port must be greater than 0";
        if (port > 65535) return "Port must be less than 65536";
        if (playerName.empty()) return "Player name cannot be empty";
        if (playerName.length() > 31) {
            return "Player name too long (max 31 characters)";
        }
        return "";
    }
};

// Copy the parseArguments function from main.cpp
ClientConfig parseArguments(int argc, char* argv[]) {
    ClientConfig config;
    
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        
        if (arg == "--help" || arg == "-h") {
            config.showHelp = true;
        }
        else if (arg == "--version" || arg == "-v") {
            config.showVersion = true;
        }
        else if (arg == "--verbose") {
            config.verbose = true;
        }
        else if (arg == "--host" && i + 1 < argc) {
            config.host = argv[++i];
        }
        else if (arg == "--port" && i + 1 < argc) {
            int port = std::atoi(argv[++i]);
            if (port > 0 && port <= 65535) {
                config.port = static_cast<uint16_t>(port);
            } else {
                config.showHelp = true;
            }
        }
        else if (arg == "--name" && i + 1 < argc) {
            config.playerName = argv[++i];
        }
        else if (arg.starts_with("--host=")) {
            config.host = arg.substr(7);
        }
        else if (arg.starts_with("--port=")) {
            int port = std::atoi(arg.substr(7).c_str());
            if (port > 0 && port <= 65535) {
                config.port = static_cast<uint16_t>(port);
            } else {
                config.showHelp = true;
            }
        }
        else if (arg.starts_with("--name=")) {
            config.playerName = arg.substr(7);
        }
        else {
            config.showHelp = true;
        }
    }
    
    return config;
}

} // namespace agar

using namespace agar;

// Simple test framework
class TestFramework {
private:
    static int tests_run;
    static int tests_passed;
    static std::string current_test;

public:
    static void start_test(const std::string& name) {
        current_test = name;
        tests_run++;
        std::cout << "Running test: " << name << "... ";
    }
    
    static void assert_true(bool condition, const std::string& message = "") {
        if (!condition) {
            std::cout << "FAILED\n";
            std::cout << "  Assertion failed: " << message << std::endl;
            throw std::runtime_error("Test failed: " + current_test);
        }
    }
    
    static void pass_test() {
        tests_passed++;
        std::cout << "PASSED\n";
    }
    
    static void print_summary() {
        std::cout << "\n=== Test Summary ===\n";
        std::cout << "Tests run: " << tests_run << std::endl;
        std::cout << "Tests passed: " << tests_passed << std::endl;
        std::cout << "Tests failed: " << (tests_run - tests_passed) << std::endl;
        
        if (tests_passed == tests_run) {
            std::cout << "All tests PASSED!\n";
        } else {
            std::cout << "Some tests FAILED!\n";
        }
    }
    
    static bool all_tests_passed() {
        return tests_passed == tests_run;
    }
};

int TestFramework::tests_run = 0;
int TestFramework::tests_passed = 0;
std::string TestFramework::current_test = "";

// Helper function to create argv array from vector of strings
class ArgvHelper {
public:
    std::vector<char*> argv;
    std::vector<std::string> args;
    
    ArgvHelper(const std::vector<std::string>& arguments) {
        args = arguments;
        argv.reserve(args.size());
        for (auto& arg : args) {
            argv.push_back(const_cast<char*>(arg.c_str()));
        }
    }
    
    char** data() { return argv.data(); }
    int size() const { return static_cast<int>(argv.size()); }
};

// Property Test: Command-line argument processing
// **Property 2: Command-line argument processing**
// **Validates: Requirements 2.2**
void test_command_line_argument_processing() {
    TestFramework::start_test("Property 2: Command-line argument processing");
    
    // Test default values
    {
        ArgvHelper args({"program"});
        ClientConfig config = parseArguments(args.size(), args.data());
        
        TestFramework::assert_true(config.host == "127.0.0.1", "Default host should be 127.0.0.1");
        TestFramework::assert_true(config.port == 7777, "Default port should be 7777");
        TestFramework::assert_true(config.playerName == "Player", "Default player name should be Player");
        TestFramework::assert_true(!config.showHelp, "Help should not be shown by default");
        TestFramework::assert_true(!config.showVersion, "Version should not be shown by default");
        TestFramework::assert_true(!config.verbose, "Verbose should be false by default");
    }
    
    // Test help flags
    {
        ArgvHelper args1({"program", "--help"});
        ClientConfig config1 = parseArguments(args1.size(), args1.data());
        TestFramework::assert_true(config1.showHelp, "--help should set showHelp to true");
        
        ArgvHelper args2({"program", "-h"});
        ClientConfig config2 = parseArguments(args2.size(), args2.data());
        TestFramework::assert_true(config2.showHelp, "-h should set showHelp to true");
    }
    
    // Test version flags
    {
        ArgvHelper args1({"program", "--version"});
        ClientConfig config1 = parseArguments(args1.size(), args1.data());
        TestFramework::assert_true(config1.showVersion, "--version should set showVersion to true");
        
        ArgvHelper args2({"program", "-v"});
        ClientConfig config2 = parseArguments(args2.size(), args2.data());
        TestFramework::assert_true(config2.showVersion, "-v should set showVersion to true");
    }
    
    // Test verbose flag
    {
        ArgvHelper args({"program", "--verbose"});
        ClientConfig config = parseArguments(args.size(), args.data());
        TestFramework::assert_true(config.verbose, "--verbose should set verbose to true");
    }
    
    // Test host argument (space syntax)
    {
        ArgvHelper args({"program", "--host", "192.168.1.100"});
        ClientConfig config = parseArguments(args.size(), args.data());
        TestFramework::assert_true(config.host == "192.168.1.100", "--host should set host correctly");
    }
    
    // Test host argument (equals syntax)
    {
        ArgvHelper args({"program", "--host=localhost"});
        ClientConfig config = parseArguments(args.size(), args.data());
        TestFramework::assert_true(config.host == "localhost", "--host= should set host correctly");
    }
    
    // Test port argument (space syntax)
    {
        ArgvHelper args({"program", "--port", "8080"});
        ClientConfig config = parseArguments(args.size(), args.data());
        TestFramework::assert_true(config.port == 8080, "--port should set port correctly");
    }
    
    // Test port argument (equals syntax)
    {
        ArgvHelper args({"program", "--port=9000"});
        ClientConfig config = parseArguments(args.size(), args.data());
        TestFramework::assert_true(config.port == 9000, "--port= should set port correctly");
    }
    
    // Test name argument (space syntax)
    {
        ArgvHelper args({"program", "--name", "TestPlayer"});
        ClientConfig config = parseArguments(args.size(), args.data());
        TestFramework::assert_true(config.playerName == "TestPlayer", "--name should set player name correctly");
    }
    
    // Test name argument (equals syntax)
    {
        ArgvHelper args({"program", "--name=MyPlayer"});
        ClientConfig config = parseArguments(args.size(), args.data());
        TestFramework::assert_true(config.playerName == "MyPlayer", "--name= should set player name correctly");
    }
    
    // Test multiple arguments
    {
        ArgvHelper args({"program", "--host", "example.com", "--port", "1234", "--name", "MultiTest", "--verbose"});
        ClientConfig config = parseArguments(args.size(), args.data());
        
        TestFramework::assert_true(config.host == "example.com", "Multiple args: host should be set");
        TestFramework::assert_true(config.port == 1234, "Multiple args: port should be set");
        TestFramework::assert_true(config.playerName == "MultiTest", "Multiple args: name should be set");
        TestFramework::assert_true(config.verbose, "Multiple args: verbose should be set");
    }
    
    // Test invalid port (should trigger help)
    {
        ArgvHelper args({"program", "--port", "99999"});
        ClientConfig config = parseArguments(args.size(), args.data());
        TestFramework::assert_true(config.showHelp, "Invalid port should trigger help");
    }
    
    // Test invalid argument (should trigger help)
    {
        ArgvHelper args({"program", "--invalid"});
        ClientConfig config = parseArguments(args.size(), args.data());
        TestFramework::assert_true(config.showHelp, "Invalid argument should trigger help");
    }
    
    TestFramework::pass_test();
}

// Test configuration validation
void test_config_validation() {
    TestFramework::start_test("Configuration validation");
    
    // Test valid configuration
    {
        ClientConfig config;
        config.host = "localhost";
        config.port = 8080;
        config.playerName = "ValidPlayer";
        
        TestFramework::assert_true(config.isValid(), "Valid config should pass validation");
        TestFramework::assert_true(config.getValidationError().empty(), "Valid config should have no error message");
    }
    
    // Test invalid configurations
    {
        // Empty host
        ClientConfig config1;
        config1.host = "";
        TestFramework::assert_true(!config1.isValid(), "Empty host should fail validation");
        TestFramework::assert_true(!config1.getValidationError().empty(), "Empty host should have error message");
        
        // Invalid port (0)
        ClientConfig config2;
        config2.port = 0;
        TestFramework::assert_true(!config2.isValid(), "Port 0 should fail validation");
        TestFramework::assert_true(!config2.getValidationError().empty(), "Port 0 should have error message");
        
        // Invalid port (too high) - we need to test this differently since uint16_t truncates
        ClientConfig config3;
        // We'll test the validation in parseArguments instead
        ArgvHelper invalidPortArgs({"program", "--port", "70000"});
        ClientConfig invalidPortConfig = parseArguments(invalidPortArgs.size(), invalidPortArgs.data());
        TestFramework::assert_true(invalidPortConfig.showHelp, "Port > 65535 should trigger help in parsing");
        
        // Empty player name
        ClientConfig config4;
        config4.playerName = "";
        TestFramework::assert_true(!config4.isValid(), "Empty player name should fail validation");
        TestFramework::assert_true(!config4.getValidationError().empty(), "Empty player name should have error message");
        
        // Player name too long
        ClientConfig config5;
        config5.playerName = "ThisPlayerNameIsWayTooLongAndShouldFailValidation";
        TestFramework::assert_true(!config5.isValid(), "Long player name should fail validation");
        TestFramework::assert_true(!config5.getValidationError().empty(), "Long player name should have error message");
    }
    
    TestFramework::pass_test();
}

// Test edge cases
void test_edge_cases() {
    TestFramework::start_test("Edge cases");
    
    // Test empty arguments
    {
        ArgvHelper args({"program"});
        ClientConfig config = parseArguments(args.size(), args.data());
        TestFramework::assert_true(config.isValid(), "Empty arguments should result in valid default config");
    }
    
    // Test missing argument values
    {
        ArgvHelper args({"program", "--host"});
        ClientConfig config = parseArguments(args.size(), args.data());
        // Should not crash and should use default host
        TestFramework::assert_true(config.host == "127.0.0.1", "Missing host value should use default");
    }
    
    // Test boundary port values
    {
        ArgvHelper args1({"program", "--port", "1"});
        ClientConfig config1 = parseArguments(args1.size(), args1.data());
        TestFramework::assert_true(config1.port == 1, "Port 1 should be valid");
        
        ArgvHelper args2({"program", "--port", "65535"});
        ClientConfig config2 = parseArguments(args2.size(), args2.data());
        TestFramework::assert_true(config2.port == 65535, "Port 65535 should be valid");
    }
    
    // Test special characters in player name
    {
        ArgvHelper args({"program", "--name=Player123_-"});
        ClientConfig config = parseArguments(args.size(), args.data());
        TestFramework::assert_true(config.playerName == "Player123_-", "Special characters in name should work");
    }
    
    TestFramework::pass_test();
}

int main() {
    std::cout << "=== Main Application Property Tests ===\n\n";
    
    try {
        test_command_line_argument_processing();
        test_config_validation();
        test_edge_cases();
        
        TestFramework::print_summary();
        return TestFramework::all_tests_passed() ? 0 : 1;
        
    } catch (const std::exception& e) {
        std::cout << "Test failed with exception: " << e.what() << std::endl;
        TestFramework::print_summary();
        return 1;
    }
}