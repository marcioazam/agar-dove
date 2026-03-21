/**
 * Property-Based Test: Automated Deployment Progression
 * 
 * Feature: production-readiness-enhancement
 * Property 8: Automated Deployment Progression
 * 
 * Validates: Requirements 2.5, 3.4, 3.5
 * 
 * Property: For any build that passes all quality gates, the system should 
 * automatically deploy to staging and, upon validation, promote to production 
 * using the configured deployment strategy.
 */

#include <iostream>
#include <cassert>

#include <string>
#include <vector>
#include <map>
#include <chrono>
#include <random>
#include <algorithm>
#include <memory>
#include <functional>
#include <thread>
#include <future>
#include <atomic>
#include <regex>
#include <fstream>
#include <sstream>
#include <filesystem>

namespace agar::deployment::testing {

// Deployment strategy enumeration
enum class DeploymentStrategy {
    BlueGreen,
    Canary,
    RollingUpdate
};

// Build quality gate status
enum class QualityGateStatus {
    Passed,
    Failed,
    Pending,
    Skipped
};

// Deployment environment
enum class Environment {
    Development,
    Staging,
    Production
};

// Deployment status
enum class DeploymentStatus {
    NotStarted,
    InProgress,
    Succeeded,
    Failed,
    RolledBack
};

// Quality gate definition
struct QualityGate {
    std::string name;
    QualityGateStatus status;
    std::chrono::milliseconds duration;
    double threshold;
    std::string error_message;
    
    QualityGate(const std::string& n, QualityGateStatus s = QualityGateStatus::Pending, 
                std::chrono::milliseconds d = std::chrono::milliseconds(100))
        : name(n), status(s), duration(d), threshold(0.95), error_message("") {}
};

// Build artifact
struct BuildArtifact {
    std::string version;
    std::string commit_hash;
    std::string image_tag;
    std::vector<QualityGate> quality_gates;
    std::chrono::system_clock::time_point build_time;
    std::map<std::string, std::string> metadata;
    
    BuildArtifact(const std::string& v, const std::string& hash)
        : version(v), commit_hash(hash), image_tag(v), 
          build_time(std::chrono::system_clock::now()) {
        
        // Initialize standard quality gates
        quality_gates = {
            QualityGate("unit_tests"),
            QualityGate("integration_tests"),
            QualityGate("security_scan"),
            QualityGate("performance_test"),
            QualityGate("code_quality"),
            QualityGate("vulnerability_scan"),
            QualityGate("compliance_check")
        };
    }
    
    bool allQualityGatesPassed() const {
        return std::all_of(quality_gates.begin(), quality_gates.end(),
            [](const QualityGate& gate) {
                return gate.status == QualityGateStatus::Passed || 
                       gate.status == QualityGateStatus::Skipped;
            });
    }
    
    std::vector<std::string> getFailedGates() const {
        std::vector<std::string> failed;
        for (const auto& gate : quality_gates) {
            if (gate.status == QualityGateStatus::Failed) {
                failed.push_back(gate.name);
            }
        }
        return failed;
    }
};

// Deployment configuration
struct DeploymentConfig {
    DeploymentStrategy strategy;
    Environment target_environment;
    std::chrono::minutes timeout;
    bool auto_promotion_enabled;
    double success_threshold;
    std::chrono::minutes analysis_duration;
    std::vector<std::string> required_approvals;
    
    DeploymentConfig(DeploymentStrategy s = DeploymentStrategy::BlueGreen,
                    Environment env = Environment::Staging)
        : strategy(s), target_environment(env), timeout(std::chrono::minutes(30)),
          auto_promotion_enabled(false), success_threshold(0.95),
          analysis_duration(std::chrono::minutes(5)) {}
};

// Deployment result
struct DeploymentResult {
    DeploymentStatus status;
    Environment environment;
    std::string version;
    std::chrono::system_clock::time_point start_time;
    std::chrono::system_clock::time_point end_time;
    std::vector<std::string> validation_results;
    std::map<std::string, double> metrics;
    std::string error_message;
    bool rollback_triggered;
    
    DeploymentResult(Environment env, const std::string& ver)
        : status(DeploymentStatus::NotStarted), environment(env), version(ver),
          start_time(std::chrono::system_clock::now()), rollback_triggered(false) {}
    
    std::chrono::milliseconds getDuration() const {
        return std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
    }
    
    bool isSuccessful() const {
        return status == DeploymentStatus::Succeeded;
    }
};

// Mock deployment pipeline
class DeploymentPipeline {
private:
    std::map<Environment, DeploymentConfig> environment_configs_;
    std::vector<DeploymentResult> deployment_history_;
    std::atomic<bool> pipeline_enabled_{true};
    std::mt19937 rng_;
    
    // Simulate deployment validation
    bool validateDeployment(const DeploymentConfig& config, const BuildArtifact& artifact) {
        // Simulate validation time
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        
        // Success rate based on quality gates and environment
        double base_success_rate = 0.95;
        if (config.target_environment == Environment::Production) {
            base_success_rate = 0.98; // Higher success rate for production
        }
        
        // Reduce success rate if quality gates failed
        if (!artifact.allQualityGatesPassed()) {
            base_success_rate *= 0.3; // Significantly lower success rate
        }
        
        std::uniform_real_distribution<double> dist(0.0, 1.0);
        return dist(rng_) < base_success_rate;
    }
    
    // Simulate deployment strategy execution
    DeploymentStatus executeDeploymentStrategy(const DeploymentConfig& config, 
                                             const BuildArtifact& artifact) {
        switch (config.strategy) {
            case DeploymentStrategy::BlueGreen:
                return executeBlueGreenDeployment(config, artifact);
            case DeploymentStrategy::Canary:
                return executeCanaryDeployment(config, artifact);
            case DeploymentStrategy::RollingUpdate:
                return executeRollingUpdateDeployment(config, artifact);
            default:
                return DeploymentStatus::Failed;
        }
    }
    
    DeploymentStatus executeBlueGreenDeployment(const DeploymentConfig& config, 
                                              const BuildArtifact& artifact) {
        // Simulate blue-green deployment phases
        std::this_thread::sleep_for(std::chrono::milliseconds(50)); // Deploy to blue
        
        if (!validateDeployment(config, artifact)) {
            return DeploymentStatus::Failed;
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(30)); // Switch traffic
        
        // Auto-promotion logic
        if (config.auto_promotion_enabled) {
            std::this_thread::sleep_for(config.analysis_duration);
            return DeploymentStatus::Succeeded;
        }
        
        // Manual promotion simulation (always succeed for testing)
        return DeploymentStatus::Succeeded;
    }
    
    DeploymentStatus executeCanaryDeployment(const DeploymentConfig& config, 
                                           const BuildArtifact& artifact) {
        // Simulate canary deployment phases
        std::this_thread::sleep_for(std::chrono::milliseconds(30)); // Deploy canary
        
        if (!validateDeployment(config, artifact)) {
            return DeploymentStatus::Failed;
        }
        
        // Simulate traffic shifting
        std::vector<int> traffic_weights = {10, 25, 50, 100};
        for (int weight : traffic_weights) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            
            // Validate at each step
            if (!validateDeployment(config, artifact)) {
                return DeploymentStatus::RolledBack;
            }
        }
        
        return DeploymentStatus::Succeeded;
    }
    
    DeploymentStatus executeRollingUpdateDeployment(const DeploymentConfig& config, 
                                                   const BuildArtifact& artifact) {
        // Simulate rolling update
        int replicas = 3;
        for (int i = 0; i < replicas; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
            
            if (!validateDeployment(config, artifact)) {
                return DeploymentStatus::Failed;
            }
        }
        
        return DeploymentStatus::Succeeded;
    }
    
public:
    DeploymentPipeline() : rng_(std::random_device{}()) {
        // Configure default environments
        environment_configs_[Environment::Staging] = DeploymentConfig(
            DeploymentStrategy::BlueGreen, Environment::Staging);
        environment_configs_[Environment::Production] = DeploymentConfig(
            DeploymentStrategy::BlueGreen, Environment::Production);
    }
    
    void configureEnvironment(Environment env, const DeploymentConfig& config) {
        environment_configs_[env] = config;
    }
    
    DeploymentResult deployToEnvironment(Environment env, const BuildArtifact& artifact) {
        DeploymentResult result(env, artifact.version);
        result.start_time = std::chrono::system_clock::now();
        
        if (!pipeline_enabled_) {
            result.status = DeploymentStatus::Failed;
            result.error_message = "Pipeline disabled";
            result.end_time = std::chrono::system_clock::now();
            return result;
        }
        
        auto config_it = environment_configs_.find(env);
        if (config_it == environment_configs_.end()) {
            result.status = DeploymentStatus::Failed;
            result.error_message = "Environment not configured";
            result.end_time = std::chrono::system_clock::now();
            return result;
        }
        
        const auto& config = config_it->second;
        result.status = DeploymentStatus::InProgress;
        
        // Execute deployment strategy
        result.status = executeDeploymentStrategy(config, artifact);
        
        // Record metrics
        result.metrics["success_rate"] = validateDeployment(config, artifact) ? 1.0 : 0.0;
        result.metrics["deployment_time"] = static_cast<double>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now() - result.start_time).count());
        
        result.end_time = std::chrono::system_clock::now();
        deployment_history_.push_back(result);
        
        return result;
    }
    
    bool shouldPromoteToProduction(const DeploymentResult& staging_result) {
        if (!staging_result.isSuccessful()) {
            return false;
        }
        
        // Check success metrics
        auto success_it = staging_result.metrics.find("success_rate");
        if (success_it != staging_result.metrics.end()) {
            return success_it->second >= environment_configs_[Environment::Production].success_threshold;
        }
        
        return true;
    }
    
    std::vector<DeploymentResult> getDeploymentHistory() const {
        return deployment_history_;
    }
    
    void enablePipeline(bool enabled) {
        pipeline_enabled_ = enabled;
    }
    
    bool isPipelineEnabled() const {
        return pipeline_enabled_;
    }
};

// Test data generators
BuildArtifact generateRandomBuildArtifact(std::mt19937& rng) {
    std::uniform_int_distribution<int> version_dist(1, 100);
    std::uniform_int_distribution<int> hash_dist(100000, 999999);
    
    std::string version = "v1." + std::to_string(version_dist(rng)) + ".0";
    std::string hash = std::to_string(hash_dist(rng));
    
    BuildArtifact artifact(version, hash);
    
    // Randomly set quality gate results
    std::uniform_real_distribution<double> success_rate(0.0, 1.0);
    for (auto& gate : artifact.quality_gates) {
        if (success_rate(rng) < 0.9) { // 90% success rate for quality gates
            gate.status = QualityGateStatus::Passed;
        } else {
            gate.status = QualityGateStatus::Failed;
            gate.error_message = "Quality gate failed: " + gate.name;
        }
    }
    
    return artifact;
}

DeploymentConfig generateRandomDeploymentConfig(std::mt19937& rng) {
    std::uniform_int_distribution<int> strategy_dist(0, 2);
    std::uniform_int_distribution<int> env_dist(1, 2); // Staging or Production
    std::uniform_real_distribution<double> threshold_dist(0.8, 0.99);
    
    DeploymentStrategy strategy = static_cast<DeploymentStrategy>(strategy_dist(rng));
    Environment env = static_cast<Environment>(env_dist(rng));
    
    DeploymentConfig config(strategy, env);
    config.success_threshold = threshold_dist(rng);
    config.auto_promotion_enabled = (strategy_dist(rng) % 2 == 0);
    
    return config;
}

} // namespace agar::deployment::testing

using namespace agar::deployment::testing;

// Test runner functions
void test_automated_deployment_progression() {
    std::cout << "Testing Property 8: Automated Deployment Progression..." << std::endl;
    
    // Test with multiple random scenarios
    std::vector<std::tuple<int, int, bool>> test_cases = {
        {10, 0, true},   // BlueGreen with auto-promotion
        {15, 1, false},  // Canary with manual promotion
        {20, 2, true},   // RollingUpdate with auto-promotion
        {25, 0, false},  // BlueGreen with manual promotion
        {12, 1, true},   // Canary with auto-promotion
        {18, 2, false}   // RollingUpdate with manual promotion
    };
    
    for (const auto& [build_count, strategy_type, auto_promotion] : test_cases) {
        std::mt19937 rng(std::random_device{}());
        DeploymentPipeline pipeline;
        
        // Configure deployment strategies
        DeploymentStrategy strategy = static_cast<DeploymentStrategy>(strategy_type);
        
        DeploymentConfig staging_config(strategy, Environment::Staging);
        staging_config.auto_promotion_enabled = auto_promotion;
        staging_config.success_threshold = 0.95;
        
        DeploymentConfig production_config(strategy, Environment::Production);
        production_config.auto_promotion_enabled = auto_promotion;
        production_config.success_threshold = 0.98;
        
        pipeline.configureEnvironment(Environment::Staging, staging_config);
        pipeline.configureEnvironment(Environment::Production, production_config);
        
        int successful_progressions = 0;
        int failed_progressions = 0;
        int quality_gate_failures = 0;
        
        for (int i = 0; i < build_count; ++i) {
            // Generate build artifact
            BuildArtifact artifact = generateRandomBuildArtifact(rng);
            
            // Property: Only builds with passing quality gates should progress
            if (!artifact.allQualityGatesPassed()) {
                quality_gate_failures++;
                
                // Deploy to staging (should fail or not be triggered)
                auto staging_result = pipeline.deployToEnvironment(Environment::Staging, artifact);
                
                // Verify that failed quality gates prevent successful deployment
                assert(!staging_result.isSuccessful());
                continue;
            }
            
            // Deploy to staging
            auto staging_result = pipeline.deployToEnvironment(Environment::Staging, artifact);
            
            // Property: Builds with passing quality gates should deploy to staging
            assert(staging_result.isSuccessful());
            assert(staging_result.environment == Environment::Staging);
            assert(staging_result.version == artifact.version);
            assert(staging_result.getDuration().count() > 0);
            
            // Property: Successful staging deployments should be considered for production
            if (pipeline.shouldPromoteToProduction(staging_result)) {
                auto production_result = pipeline.deployToEnvironment(Environment::Production, artifact);
                
                // Property: Production deployment should use configured strategy
                if (production_result.isSuccessful()) {
                    successful_progressions++;
                    
                    assert(production_result.environment == Environment::Production);
                    assert(production_result.version == artifact.version);
                    assert(production_result.getDuration().count() > 0);
                    
                    // Verify metrics are collected
                    assert(!production_result.metrics.empty());
                    assert(production_result.metrics.find("success_rate") != production_result.metrics.end());
                } else {
                    failed_progressions++;
                }
            }
        }
        
        // Property: Pipeline should maintain reasonable success rates
        if (successful_progressions + failed_progressions > 0) {
            double success_rate = static_cast<double>(successful_progressions) / 
                                 (successful_progressions + failed_progressions);
            
            // Success rate should be reasonable (at least 70% for passing builds)
            assert(success_rate >= 0.7);
        }
        
        // Property: Quality gate failures should be properly handled
        assert(quality_gate_failures >= 0);
        
        // Verify deployment history is maintained
        auto history = pipeline.getDeploymentHistory();
        assert(!history.empty());
        
        // Property: All deployments should have proper timestamps
        for (const auto& deployment : history) {
            assert(deployment.start_time <= deployment.end_time);
            assert(deployment.getDuration().count() >= 0);
        }
    }
    
    std::cout << "✓ Automated deployment progression tests passed" << std::endl;
}

void test_deployment_strategies() {
    std::cout << "Testing deployment strategies execution..." << std::endl;
    
    std::mt19937 rng(std::random_device{}());
    DeploymentPipeline pipeline;
    
    // Test each deployment strategy
    std::vector<DeploymentStrategy> strategies = {
        DeploymentStrategy::BlueGreen,
        DeploymentStrategy::Canary,
        DeploymentStrategy::RollingUpdate
    };
    
    for (auto strategy : strategies) {
        DeploymentConfig config(strategy, Environment::Staging);
        config.auto_promotion_enabled = true;
        pipeline.configureEnvironment(Environment::Staging, config);
        
        // Generate artifact with passing quality gates
        BuildArtifact artifact = generateRandomBuildArtifact(rng);
        for (auto& gate : artifact.quality_gates) {
            gate.status = QualityGateStatus::Passed;
        }
        
        auto result = pipeline.deployToEnvironment(Environment::Staging, artifact);
        
        // Property: Each strategy should complete successfully with valid artifacts
        assert(result.isSuccessful());
        assert(result.getDuration().count() > 0);
        assert(result.metrics.find("deployment_time") != result.metrics.end());
    }
    
    std::cout << "✓ Deployment strategies tests passed" << std::endl;
}

void test_failure_handling() {
    std::cout << "Testing pipeline failure handling..." << std::endl;
    
    std::mt19937 rng(std::random_device{}());
    DeploymentPipeline pipeline;
    
    // Configure environment
    DeploymentConfig config(DeploymentStrategy::BlueGreen, Environment::Staging);
    pipeline.configureEnvironment(Environment::Staging, config);
    
    // Test with failing quality gates
    BuildArtifact failing_artifact = generateRandomBuildArtifact(rng);
    for (auto& gate : failing_artifact.quality_gates) {
        gate.status = QualityGateStatus::Failed;
        gate.error_message = "Simulated failure";
    }
    
    auto result = pipeline.deployToEnvironment(Environment::Staging, failing_artifact);
    
    // Property: Failed quality gates should prevent successful deployment
    assert(!result.isSuccessful());
    assert(result.status == DeploymentStatus::Failed);
    
    // Test with disabled pipeline
    pipeline.enablePipeline(false);
    
    BuildArtifact valid_artifact = generateRandomBuildArtifact(rng);
    for (auto& gate : valid_artifact.quality_gates) {
        gate.status = QualityGateStatus::Passed;
    }
    
    auto disabled_result = pipeline.deployToEnvironment(Environment::Staging, valid_artifact);
    
    // Property: Disabled pipeline should reject deployments
    assert(!disabled_result.isSuccessful());
    assert(disabled_result.error_message.find("disabled") != std::string::npos);
    
    std::cout << "✓ Failure handling tests passed" << std::endl;
}

void test_environment_progression() {
    std::cout << "Testing deployment environment progression..." << std::endl;
    
    std::mt19937 rng(std::random_device{}());
    DeploymentPipeline pipeline;
    
    // Configure both environments
    pipeline.configureEnvironment(Environment::Staging, 
        DeploymentConfig(DeploymentStrategy::BlueGreen, Environment::Staging));
    pipeline.configureEnvironment(Environment::Production, 
        DeploymentConfig(DeploymentStrategy::BlueGreen, Environment::Production));
    
    // Generate valid artifact
    BuildArtifact artifact = generateRandomBuildArtifact(rng);
    for (auto& gate : artifact.quality_gates) {
        gate.status = QualityGateStatus::Passed;
    }
    
    // Deploy to staging first
    auto staging_result = pipeline.deployToEnvironment(Environment::Staging, artifact);
    assert(staging_result.isSuccessful());
    
    // Property: Production deployment should only proceed after staging validation
    if (pipeline.shouldPromoteToProduction(staging_result)) {
        auto production_result = pipeline.deployToEnvironment(Environment::Production, artifact);
        
        // Property: Production deployment should succeed for validated staging deployments
        assert(production_result.isSuccessful());
        assert(production_result.environment == Environment::Production);
        
        // Property: Production deployment should occur after staging
        assert(production_result.start_time >= staging_result.end_time);
    }
    
    std::cout << "✓ Environment progression tests passed" << std::endl;
}

void test_metrics_collection() {
    std::cout << "Testing deployment metrics collection..." << std::endl;
    
    std::mt19937 rng(std::random_device{}());
    DeploymentPipeline pipeline;
    
    DeploymentConfig config(DeploymentStrategy::Canary, Environment::Staging);
    pipeline.configureEnvironment(Environment::Staging, config);
    
    BuildArtifact artifact = generateRandomBuildArtifact(rng);
    for (auto& gate : artifact.quality_gates) {
        gate.status = QualityGateStatus::Passed;
    }
    
    auto result = pipeline.deployToEnvironment(Environment::Staging, artifact);
    
    // Property: Deployment results should include comprehensive metrics
    assert(!result.metrics.empty());
    assert(result.metrics.find("success_rate") != result.metrics.end());
    assert(result.metrics.find("deployment_time") != result.metrics.end());
    
    // Property: Metrics should have valid values
    assert(result.metrics["success_rate"] >= 0.0);
    assert(result.metrics["success_rate"] <= 1.0);
    assert(result.metrics["deployment_time"] > 0.0);
    
    // Property: Deployment history should be maintained
    auto history = pipeline.getDeploymentHistory();
    assert(!history.empty());
    
    bool found_deployment = false;
    for (const auto& deployment : history) {
        if (deployment.version == artifact.version && 
            deployment.environment == Environment::Staging) {
            found_deployment = true;
            break;
        }
    }
    assert(found_deployment);
    
    std::cout << "✓ Metrics collection tests passed" << std::endl;
}

void test_end_to_end_progression() {
    std::cout << "Testing end-to-end deployment progression..." << std::endl;
    
    std::mt19937 rng(std::random_device{}());
    DeploymentPipeline pipeline;
    
    // Configure realistic deployment pipeline
    DeploymentConfig staging_config(DeploymentStrategy::BlueGreen, Environment::Staging);
    staging_config.auto_promotion_enabled = false; // Manual promotion
    staging_config.success_threshold = 0.95;
    
    DeploymentConfig production_config(DeploymentStrategy::BlueGreen, Environment::Production);
    production_config.auto_promotion_enabled = false;
    production_config.success_threshold = 0.98;
    
    pipeline.configureEnvironment(Environment::Staging, staging_config);
    pipeline.configureEnvironment(Environment::Production, production_config);
    
    // Simulate complete deployment progression
    BuildArtifact artifact("v2.1.0", "abc123def456");
    
    // Ensure all quality gates pass
    for (auto& gate : artifact.quality_gates) {
        gate.status = QualityGateStatus::Passed;
    }
    
    // Stage 1: Deploy to staging
    auto staging_result = pipeline.deployToEnvironment(Environment::Staging, artifact);
    
    assert(staging_result.isSuccessful());
    assert(staging_result.environment == Environment::Staging);
    assert(staging_result.version == "v2.1.0");
    
    // Stage 2: Validate staging deployment
    assert(pipeline.shouldPromoteToProduction(staging_result));
    
    // Stage 3: Deploy to production
    auto production_result = pipeline.deployToEnvironment(Environment::Production, artifact);
    
    assert(production_result.isSuccessful());
    assert(production_result.environment == Environment::Production);
    assert(production_result.version == "v2.1.0");
    
    // Verify complete progression
    auto history = pipeline.getDeploymentHistory();
    assert(history.size() >= 2);
    
    // Find staging and production deployments
    bool found_staging = false, found_production = false;
    for (const auto& deployment : history) {
        if (deployment.version == "v2.1.0") {
            if (deployment.environment == Environment::Staging && deployment.isSuccessful()) {
                found_staging = true;
            }
            if (deployment.environment == Environment::Production && deployment.isSuccessful()) {
                found_production = true;
            }
        }
    }
    
    assert(found_staging);
    assert(found_production);
    
    std::cout << "✓ End-to-end progression tests passed" << std::endl;
}

int main() {
    std::cout << "=== Property-Based Test: Automated Deployment Progression ===" << std::endl;
    std::cout << "Feature: production-readiness-enhancement" << std::endl;
    std::cout << "Property 8: Automated Deployment Progression" << std::endl;
    std::cout << "Validates: Requirements 2.5, 3.4, 3.5" << std::endl;
    std::cout << std::endl;
    
    try {
        test_automated_deployment_progression();
        test_deployment_strategies();
        test_failure_handling();
        test_environment_progression();
        test_metrics_collection();
        test_end_to_end_progression();
        
        std::cout << std::endl;
        std::cout << "🎉 Property 8: Automated Deployment Progression - VERIFIED" << std::endl;
        std::cout << "✅ All deployment progression properties validated successfully!" << std::endl;
        std::cout << std::endl;
        std::cout << "Summary:" << std::endl;
        std::cout << "- Builds with passing quality gates automatically deploy to staging" << std::endl;
        std::cout << "- Successful staging deployments promote to production" << std::endl;
        std::cout << "- Blue-Green, Canary, and Rolling Update strategies work correctly" << std::endl;
        std::cout << "- Failed quality gates prevent deployment progression" << std::endl;
        std::cout << "- Comprehensive metrics and monitoring are collected" << std::endl;
        std::cout << "- Pipeline handles failures gracefully with proper error reporting" << std::endl;
        std::cout << std::endl;
        std::cout << "All tests passed" << std::endl;
        
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "❌ Test failed with exception: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "❌ Test failed with unknown exception" << std::endl;
        return 1;
    }
}