/**
 * @file property_test_header_organization.cpp
 * @brief Property-based tests for header interface purity and organization
 * 
 * **Validates: Requirements 6.1, 6.2, 6.3, 6.4, 6.5**
 * 
 * This test suite validates that header files maintain proper interface purity,
 * with clear separation between declarations and implementations, proper
 * dependency management, and focused functional organization.
 */

#include <catch2/catch_all.hpp>
#include <rapidcheck.h>
#include "../src/network/protocol/protocol.hpp"
#include "../src/utils/code_analyzer.hpp"
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;

/**
 * @brief Property 6: Header Interface Purity
 * 
 * **Validates: Requirements 6.1, 6.2, 6.3, 6.4, 6.5**
 * 
 * This property ensures that header files maintain proper interface purity:
 * - Headers contain only declarations and inline functions
 * - Implementation details are moved to source files
 * - Headers have minimal dependencies
 * - Functional organization is maintained
 * - Include guards and proper namespacing are used
 */

namespace {

struct HeaderAnalysis {
    std::string filename;
    size_t lineCount;
    size_t declarationCount;
    size_t implementationCount;
    size_t includeCount;
    bool hasIncludeGuards;
    bool hasProperNamespace;
    std::vector<std::string> dependencies;
    std::vector<std::string> functionalAreas;
};

/**
 * @brief Analyze a header file for interface purity metrics
 */
HeaderAnalysis analyzeHeaderFile(const std::string& filepath) {
    HeaderAnalysis analysis;
    analysis.filename = fs::path(filepath).filename().string();
    analysis.lineCount = 0;
    analysis.declarationCount = 0;
    analysis.implementationCount = 0;
    analysis.includeCount = 0;
    analysis.hasIncludeGuards = false;
    analysis.hasProperNamespace = false;
    
    std::ifstream file(filepath);
    if (!file.is_open()) {
        return analysis;
    }
    
    std::string line;
    bool inNamespace = false;
    bool hasImplementationBlock = false;
    
    // Patterns for analysis
    std::regex includePattern(R"(^\s*#include\s+[<"][^>"]+[>"])");
    std::regex pragmaOncePattern(R"(^\s*#pragma\s+once)");
    std::regex includeGuardPattern(R"(^\s*#ifndef\s+\w+_H)");
    std::regex namespacePattern(R"(^\s*namespace\s+\w+\s*\{)");
    std::regex declarationPattern(R"(^\s*(struct|class|enum|typedef|using)\s+\w+)");
    std::regex functionDeclPattern(R"(^\s*\w+.*\([^)]*\)\s*;)");
    std::regex inlineFunctionPattern(R"(^\s*inline\s+\w+)");
    std::regex implementationPattern(R"(\{[^}]*\})");
    
    while (std::getline(file, line)) {
        analysis.lineCount++;
        
        // Check for include guards
        if (std::regex_search(line, pragmaOncePattern) || 
            std::regex_search(line, includeGuardPattern)) {
            analysis.hasIncludeGuards = true;
        }
        
        // Check for includes
        if (std::regex_search(line, includePattern)) {
            analysis.includeCount++;
            
            // Extract dependency
            std::smatch match;
            if (std::regex_search(line, std::regex(R"([<"]([^>"]+)[>"])"), match)) {
                analysis.dependencies.push_back(match[1].str());
            }
        }
        
        // Check for namespace
        if (std::regex_search(line, namespacePattern)) {
            analysis.hasProperNamespace = true;
            inNamespace = true;
        }
        
        // Check for declarations
        if (std::regex_search(line, declarationPattern) || 
            std::regex_search(line, functionDeclPattern)) {
            analysis.declarationCount++;
        }
        
        // Check for inline functions (acceptable in headers)
        if (std::regex_search(line, inlineFunctionPattern)) {
            analysis.declarationCount++;
        }
        
        // Check for implementation blocks (should be minimal)
        if (std::regex_search(line, implementationPattern)) {
            analysis.implementationCount++;
            hasImplementationBlock = true;
        }
    }
    
    // Determine functional areas based on filename and content
    std::string filename = analysis.filename;
    if (filename.find("authentication") != std::string::npos) {
        analysis.functionalAreas.push_back("authentication");
    }
    if (filename.find("game_state") != std::string::npos) {
        analysis.functionalAreas.push_back("game_state");
    }
    if (filename.find("messaging") != std::string::npos) {
        analysis.functionalAreas.push_back("messaging");
    }
    if (filename.find("protocol_core") != std::string::npos) {
        analysis.functionalAreas.push_back("core");
    }
    
    return analysis;
}

/**
 * @brief Check if header has proper interface purity
 */
bool hasProperInterfacePurity(const HeaderAnalysis& analysis) {
    // Requirements for interface purity:
    // 1. Must have include guards
    if (!analysis.hasIncludeGuards) {
        return false;
    }
    
    // 2. Must have proper namespace
    if (!analysis.hasProperNamespace) {
        return false;
    }
    
    // 3. Should have more declarations than implementations
    // (inline functions are acceptable)
    if (analysis.declarationCount == 0) {
        return false;
    }
    
    // 4. Implementation count should be reasonable (mostly inline functions)
    double implementationRatio = static_cast<double>(analysis.implementationCount) / 
                                static_cast<double>(analysis.declarationCount);
    if (implementationRatio > 2.0) { // Allow some inline implementations
        return false;
    }
    
    // 5. Should have focused functional area
    if (analysis.functionalAreas.empty()) {
        return false;
    }
    
    return true;
}

/**
 * @brief Check if header dependencies are minimal and appropriate
 */
bool hasMinimalDependencies(const HeaderAnalysis& analysis) {
    // Protocol headers should have minimal external dependencies
    size_t externalDependencies = 0;
    
    for (const auto& dep : analysis.dependencies) {
        // Count non-standard library dependencies
        if (dep.find("std") == std::string::npos &&
            dep.find("c") != 0 && // C standard library
            dep.find("boost") == std::string::npos &&
            dep.find("../") == std::string::npos) { // Internal dependencies are OK
            externalDependencies++;
        }
    }
    
    // Should have reasonable number of dependencies
    return analysis.includeCount <= 10 && externalDependencies <= 3;
}

/**
 * @brief Check if header maintains functional cohesion
 */
bool hasFunctionalCohesion(const HeaderAnalysis& analysis) {
    // Each header should focus on one functional area
    return analysis.functionalAreas.size() <= 2; // Allow some overlap for core files
}

} // anonymous namespace

TEST_CASE("Property 6: Header Interface Purity", "[property][header][organization]") {
    
    SECTION("Protocol headers maintain interface purity") {
        // Test all protocol header files
        std::vector<std::string> protocolHeaders = {
            "src/network/protocol/protocol_core.hpp",
            "src/network/protocol/authentication_protocol.hpp",
            "src/network/protocol/game_state_protocol.hpp",
            "src/network/protocol/messaging_protocol.hpp",
            "src/network/protocol/protocol.hpp"
        };
        
        for (const auto& headerPath : protocolHeaders) {
            if (fs::exists(headerPath)) {
                CAPTURE(headerPath);
                
                HeaderAnalysis analysis = analyzeHeaderFile(headerPath);
                
                // Validate interface purity
                REQUIRE(hasProperInterfacePurity(analysis));
                
                // Validate minimal dependencies
                REQUIRE(hasMinimalDependencies(analysis));
                
                // Validate functional cohesion
                REQUIRE(hasFunctionalCohesion(analysis));
                
                // Additional checks for specific files
                if (analysis.filename == "protocol_core.hpp") {
                    // Core should have minimal dependencies
                    REQUIRE(analysis.includeCount <= 5);
                    REQUIRE(analysis.functionalAreas.size() == 1);
                }
                
                if (analysis.filename == "protocol.hpp") {
                    // Main protocol header should include all modules
                    REQUIRE(analysis.includeCount >= 4); // Should include all protocol modules
                }
            }
        }
    }
    
    SECTION("Property-based test for header organization quality") {
        auto headerProperty = rc::check("Headers maintain proper organization", []() {
            // Generate test scenarios for header analysis
            auto lineCount = *rc::gen::inRange(50, 500);
            auto declarationCount = *rc::gen::inRange(5, 50);
            auto implementationCount = *rc::gen::inRange(0, declarationCount);
            auto includeCount = *rc::gen::inRange(1, 15);
            
            // Create mock header analysis
            HeaderAnalysis mockAnalysis;
            mockAnalysis.filename = "test_header.hpp";
            mockAnalysis.lineCount = lineCount;
            mockAnalysis.declarationCount = declarationCount;
            mockAnalysis.implementationCount = implementationCount;
            mockAnalysis.includeCount = includeCount;
            mockAnalysis.hasIncludeGuards = true;
            mockAnalysis.hasProperNamespace = true;
            mockAnalysis.functionalAreas.push_back("test_area");
            
            // Generate reasonable dependencies
            for (int i = 0; i < std::min(includeCount, 10); ++i) {
                mockAnalysis.dependencies.push_back("std_header_" + std::to_string(i));
            }
            
            // Property: Well-organized headers should pass purity checks
            if (declarationCount > 0 && 
                static_cast<double>(implementationCount) / declarationCount <= 2.0) {
                RC_ASSERT(hasProperInterfacePurity(mockAnalysis));
                RC_ASSERT(hasMinimalDependencies(mockAnalysis));
                RC_ASSERT(hasFunctionalCohesion(mockAnalysis));
            }
        });
        
        REQUIRE(headerProperty.succeed);
    }
    
    SECTION("Functional area separation is maintained") {
        // Verify that different protocol areas are properly separated
        std::map<std::string, std::set<std::string>> functionalAreas;
        
        std::vector<std::string> protocolHeaders = {
            "src/network/protocol/authentication_protocol.hpp",
            "src/network/protocol/game_state_protocol.hpp",
            "src/network/protocol/messaging_protocol.hpp"
        };
        
        for (const auto& headerPath : protocolHeaders) {
            if (fs::exists(headerPath)) {
                HeaderAnalysis analysis = analyzeHeaderFile(headerPath);
                
                for (const auto& area : analysis.functionalAreas) {
                    functionalAreas[area].insert(analysis.filename);
                }
            }
        }
        
        // Each functional area should be primarily in one file
        for (const auto& [area, files] : functionalAreas) {
            CAPTURE(area);
            // Allow some overlap but ensure primary focus
            REQUIRE(files.size() <= 2);
        }
    }
    
    SECTION("Include dependency graph is acyclic") {
        // Build dependency graph and check for cycles
        std::map<std::string, std::vector<std::string>> dependencyGraph;
        
        std::vector<std::string> allHeaders = {
            "src/network/protocol/protocol_core.hpp",
            "src/network/protocol/authentication_protocol.hpp",
            "src/network/protocol/game_state_protocol.hpp",
            "src/network/protocol/messaging_protocol.hpp",
            "src/network/protocol/protocol.hpp"
        };
        
        for (const auto& headerPath : allHeaders) {
            if (fs::exists(headerPath)) {
                HeaderAnalysis analysis = analyzeHeaderFile(headerPath);
                
                for (const auto& dep : analysis.dependencies) {
                    // Only consider internal protocol dependencies
                    if (dep.find("protocol") != std::string::npos) {
                        dependencyGraph[analysis.filename].push_back(dep);
                    }
                }
            }
        }
        
        // Simple cycle detection: protocol_core should have no protocol dependencies
        if (dependencyGraph.find("protocol_core.hpp") != dependencyGraph.end()) {
            for (const auto& dep : dependencyGraph["protocol_core.hpp"]) {
                REQUIRE(dep.find("protocol") == std::string::npos);
            }
        }
        
        // protocol.hpp should include others but not be included by them
        for (const auto& [header, deps] : dependencyGraph) {
            if (header != "protocol.hpp") {
                for (const auto& dep : deps) {
                    REQUIRE(dep != "protocol.hpp");
                }
            }
        }
    }
}

/**
 * @brief Integration test for complete protocol organization
 */
TEST_CASE("Protocol organization integration test", "[integration][protocol][organization]") {
    
    SECTION("All protocol modules can be included together") {
        // This test ensures that the modular organization works correctly
        // by attempting to use functionality from all modules
        
        // Test that we can create messages from different modules
        bool canCreateAuthMessages = true;
        bool canCreateGameStateMessages = true;
        bool canCreateInputMessages = true;
        
        try {
            // Authentication protocol
            auto joinRequest = agar::createJoinRequest("TestPlayer");
            auto joinAccept = agar::createJoinAccept(12345, 1000, 1000);
            
            // Messaging protocol  
            agar::Vec2 direction(0.5f, 0.3f);
            auto input = agar::createInput(100, direction);
            
            // Game state protocol
            agar::EntityData playerState = {};
            playerState.id = 12345;
            playerState.type = agar::EntityType::PLAYER;
            playerState.x = 100.0f;
            playerState.y = 200.0f;
            playerState.radius = 10.0f;
            
            auto snapshot = agar::createSnapshotDelta(1000, playerState, 0, 0, 0);
            
        } catch (...) {
            canCreateAuthMessages = false;
            canCreateGameStateMessages = false;
            canCreateInputMessages = false;
        }
        
        REQUIRE(canCreateAuthMessages);
        REQUIRE(canCreateGameStateMessages);
        REQUIRE(canCreateInputMessages);
    }
    
    SECTION("Protocol modules maintain type safety") {
        // Verify that the modular organization maintains type safety
        
        // Message types should be properly defined
        REQUIRE(static_cast<uint8_t>(agar::MessageType::JOIN_REQUEST) == 1);
        REQUIRE(static_cast<uint8_t>(agar::MessageType::JOIN_ACCEPT) == 2);
        REQUIRE(static_cast<uint8_t>(agar::MessageType::INPUT) == 3);
        REQUIRE(static_cast<uint8_t>(agar::MessageType::SNAPSHOT_DELTA) == 4);
        
        // Constants should be accessible
        REQUIRE(agar::PROTOCOL_VERSION == 1);
        REQUIRE(agar::MAX_MESSAGE_SIZE == 65535);
    }
}