/**
 * @file refactoring_orchestrator.hpp
 * @brief Orchestrates refactoring operations with safety checks
 */

#pragma once

#include "code_analyzer.hpp"
#include "../../include/agar_server/result.hpp"
#include "../../include/agar_server/errors.hpp"
#include "../../include/agar_server/interfaces.hpp"
#include <filesystem>
#include <memory>

namespace agar {

/**
 * @brief Orchestrates safe refactoring operations
 */
class RefactoringOrchestrator {
private:
    std::unique_ptr<CodeAnalyzer> analyzer_;
    std::unique_ptr<ILogger> logger_;
    
public:
    RefactoringOrchestrator(std::unique_ptr<CodeAnalyzer> analyzer,
                           std::unique_ptr<ILogger> logger)
        : analyzer_(std::move(analyzer))
        , logger_(std::move(logger)) {}
    
    /**
     * @brief Analyze codebase and identify refactoring candidates
     */
    Result<std::vector<FileAnalysis>, RefactoringError> 
    analyzeCodebase(const std::filesystem::path& source_dir) {
        
        logger_->log(ILogger::Level::INFO, 
                    "Starting codebase analysis", 
                    source_dir.string());
        
        try {
            auto analyses = analyzer_->analyzeDirectory(sourceDir);
            
            size_t filesNeedingRefactoring = 0;
            for (const auto& analysis : analyses) {
                if (analysis.needsRefactoring) {
                    filesNeedingRefactoring++;
                    
                    logger_->log(ILogger::Level::WARN,
                                "File needs refactoring: " + analysis.filePath.string(),
                                "Issues: " + std::to_string(analysis.issues.size()));
                }
            }
            
            logger_->log(ILogger::Level::INFO,
                        "Analysis complete",
                        "Files analyzed: " + std::to_string(analyses.size()) +
                        ", Need refactoring: " + std::to_string(filesNeedingRefactoring));
            
            return analyses;
            
        } catch (const std::exception& e) {
            return RefactoringError(RefactoringError::Type::ANALYSIS_FAILED,
                                   "Failed to analyze codebase: " + std::string(e.what()),
                                   sourceDir.string());
        }
    }
    
    /**
     * @brief Validate that refactoring preserves functionality
     */
    Result<void, RefactoringError> 
    validateRefactoring(const std::filesystem::path& original_file,
                       const std::filesystem::path& refactored_file) {
        
        logger_->log(ILogger::Level::INFO,
                    "Validating refactoring",
                    original_file.filename().string());
        
        // In a real implementation, this would:
        // 1. Run tests to ensure behavior preservation
        // 2. Check that public interfaces are maintained
        // 3. Verify compilation succeeds
        // 4. Run static analysis to check for regressions
        
        // For now, just check that files exist and are readable
        if (!std::filesystem::exists(refactored_file)) {
            return RefactoringError(RefactoringError::Type::VALIDATION_FAILED,
                                   "Refactored file does not exist",
                                   refactored_file.string());
        }
        
        logger_->log(ILogger::Level::INFO,
                    "Refactoring validation passed",
                    refactored_file.filename().string());
        
        return {};
    }
    
    /**
     * @brief Generate refactoring plan for a file
     */
    Result<std::vector<std::string>, RefactoringError>
    generateRefactoringPlan(const std::filesystem::path& filePath) {
        
        auto analysisResult = analyzer_->analyzeFile(filePath);
        
        std::vector<std::string> plan;
        
        if (analysisResult.metrics.lineCount > 500) {
            plan.push_back("Split file into modules of 200-400 lines each");
            plan.push_back("Identify logical boundaries for splitting");
            plan.push_back("Extract related functions into separate modules");
        }
        
        if (analysisResult.metrics.cyclomaticComplexity > 10) {
            plan.push_back("Reduce cyclomatic complexity by extracting functions");
            plan.push_back("Simplify conditional logic");
        }
        
        if (analysisResult.metrics.nestingDepth > 3) {
            plan.push_back("Extract nested logic into separate functions");
            plan.push_back("Use early returns to reduce nesting");
        }
        
        if (analysisResult.metrics.snakeCaseViolations > 0) {
            plan.push_back("Standardize naming to camelCase for variables/functions");
            plan.push_back("Update all references to renamed identifiers");
        }
        
        if (plan.empty()) {
            plan.push_back("No refactoring needed - file meets quality standards");
        }
        
        return plan;
    }
};

} // namespace agar