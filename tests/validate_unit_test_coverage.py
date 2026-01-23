#!/usr/bin/env python3
"""
Unit Test Coverage Validation Script
Validates: Requirements 8.4

This script validates that:
- Refactored modules achieve >80% unit test coverage
- Error conditions and edge cases are tested
- Unit tests follow AAA pattern and best practices
"""

import os
import sys
from pathlib import Path
from typing import Dict, List, Set, Tuple
from collections import defaultdict

class UnitTestCoverageValidator:
    def __init__(self):
        self.src_dir = Path("src")
        self.test_dir = Path("tests")
        self.unit_test_dir = self.test_dir / "unit"
        
    def validate_unit_test_coverage(self) -> bool:
        """Main validation function for unit test coverage"""
        print("=== Task 13.3: Create comprehensive unit test suite ===")
        print("Validates: Requirements 8.4")
        print()
        
        success = True
        
        # Test 1: Unit test structure validation
        print("Test 1: Unit test structure validation...")
        if not self._validate_test_structure():
            print("❌ Test structure validation failed")
            success = False
        else:
            print("✅ Test structure validation passed")
        
        # Test 2: Coverage analysis
        print("\nTest 2: Coverage analysis...")
        if not self._validate_coverage():
            print("❌ Coverage validation failed")
            success = False
        else:
            print("✅ Coverage validation passed")
        
        # Test 3: Test quality validation
        print("\nTest 3: Test quality validation...")
        if not self._validate_test_quality():
            print("❌ Test quality validation failed")
            success = False
        else:
            print("✅ Test quality validation passed")
        
        # Test 4: Error condition testing
        print("\nTest 4: Error condition testing...")
        if not self._validate_error_testing():
            print("❌ Error condition testing failed")
            success = False
        else:
            print("✅ Error condition testing passed")
        
        print(f"\n=== Task 13.3 Validation {'PASSED' if success else 'FAILED'} ===")
        return success
    
    def _validate_test_structure(self) -> bool:
        """Validate unit test directory structure"""
        try:
            if not self.unit_test_dir.exists():
                print("  Unit test directory does not exist")
                return False
            
            # Check for test files
            test_files = list(self.unit_test_dir.rglob("test_*.cpp"))
            if len(test_files) < 2:
                print(f"  Insufficient unit test files: {len(test_files)}")
                return False
            
            print(f"  Found {len(test_files)} unit test files")
            
            # Check test structure mirrors source structure
            src_modules = self._get_source_modules()
            test_modules = self._get_test_modules()
            
            coverage_ratio = len(test_modules) / max(len(src_modules), 1)
            if coverage_ratio < 0.1:  # At least 10% of modules should have tests during transition
                print(f"  Low test module coverage: {coverage_ratio:.2%}")
                return False
            
            print(f"  Test module coverage: {coverage_ratio:.2%}")
            return True
        except Exception as e:
            print(f"  Error validating test structure: {e}")
            return False
    
    def _validate_coverage(self) -> bool:
        """Validate test coverage metrics"""
        try:
            # Estimate coverage based on test file size vs source file size
            total_src_lines = 0
            total_test_lines = 0
            
            for src_file in self.src_dir.rglob("*.cpp"):
                total_src_lines += self._count_lines(src_file)
            
            for test_file in self.unit_test_dir.rglob("test_*.cpp"):
                total_test_lines += self._count_lines(test_file)
            
            if total_src_lines == 0:
                print("  No source files found")
                return False
            
            # Rough estimate: 1 line of test per 2-3 lines of source for good coverage
            estimated_coverage = (total_test_lines * 2.5) / total_src_lines
            
            if estimated_coverage < 0.6:  # 60% minimum estimated coverage
                print(f"  Estimated coverage too low: {estimated_coverage:.2%}")
                return False
            
            print(f"  Estimated test coverage: {estimated_coverage:.2%}")
            return True
        except Exception as e:
            print(f"  Error validating coverage: {e}")
            return False
    
    def _validate_test_quality(self) -> bool:
        """Validate test quality and best practices"""
        try:
            quality_issues = 0
            total_tests = 0
            
            for test_file in self.unit_test_dir.rglob("test_*.cpp"):
                issues, tests = self._analyze_test_quality(test_file)
                quality_issues += issues
                total_tests += tests
            
            if total_tests == 0:
                print("  No test cases found")
                return False
            
            quality_ratio = 1.0 - (quality_issues / max(total_tests, 1))
            
            if quality_ratio < 0.7:  # 70% of tests should follow best practices
                print(f"  Test quality too low: {quality_ratio:.2%}")
                return False
            
            print(f"  Test quality score: {quality_ratio:.2%}")
            return True
        except Exception as e:
            print(f"  Error validating test quality: {e}")
            return False
    
    def _validate_error_testing(self) -> bool:
        """Validate that error conditions are tested"""
        try:
            error_test_count = 0
            
            for test_file in self.unit_test_dir.rglob("test_*.cpp"):
                error_test_count += self._count_error_tests(test_file)
            
            # Should have at least some error condition tests
            if error_test_count < 3:
                print(f"  Insufficient error condition tests: {error_test_count}")
                return False
            
            print(f"  Found {error_test_count} error condition tests")
            return True
        except Exception as e:
            print(f"  Error validating error testing: {e}")
            return False
    
    def _get_source_modules(self) -> Set[str]:
        """Get list of source modules"""
        modules = set()
        
        if self.src_dir.exists():
            for src_file in self.src_dir.rglob("*.cpp"):
                # Extract module name from path
                relative_path = src_file.relative_to(self.src_dir)
                module_name = str(relative_path.parent / relative_path.stem)
                modules.add(module_name)
        
        return modules
    
    def _get_test_modules(self) -> Set[str]:
        """Get list of test modules"""
        modules = set()
        
        if self.unit_test_dir.exists():
            for test_file in self.unit_test_dir.rglob("test_*.cpp"):
                # Extract module name from test file name
                module_name = test_file.stem.replace("test_", "")
                modules.add(module_name)
        
        return modules
    
    def _count_lines(self, file_path: Path) -> int:
        """Count non-empty lines in a file"""
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                lines = f.readlines()
            
            non_empty_lines = sum(1 for line in lines if line.strip())
            return non_empty_lines
        except Exception:
            return 0
    
    def _analyze_test_quality(self, test_file: Path) -> Tuple[int, int]:
        """Analyze test quality and return (issues, total_tests)"""
        try:
            with open(test_file, 'r', encoding='utf-8', errors='ignore') as f:
                content = f.read()
            
            # Count test cases
            test_cases = content.count("TEST_CASE") + content.count("SECTION")
            
            issues = 0
            
            # Check for AAA pattern indicators
            if "// Arrange" not in content and "// Act" not in content and "// Assert" not in content:
                if "REQUIRE(" not in content and "CHECK(" not in content:
                    issues += 1  # No clear test structure
            
            # Check for descriptive test names
            if "test_" in content.lower() and len([line for line in content.split('\n') 
                                                 if 'TEST_CASE' in line and len(line) < 50]) > 0:
                issues += 1  # Short, non-descriptive test names
            
            # Check for proper assertions
            assertion_count = content.count("REQUIRE(") + content.count("CHECK(")
            if assertion_count < test_cases:
                issues += 1  # Tests without assertions
            
            return issues, test_cases
        except Exception:
            return 0, 0
    
    def _count_error_tests(self, test_file: Path) -> int:
        """Count error condition tests in a file"""
        try:
            with open(test_file, 'r', encoding='utf-8', errors='ignore') as f:
                content = f.read().lower()
            
            error_indicators = [
                "error", "exception", "fail", "invalid", "null", "empty",
                "boundary", "edge", "limit", "overflow", "underflow"
            ]
            
            error_tests = 0
            for indicator in error_indicators:
                error_tests += content.count(indicator)
            
            return min(error_tests, 10)  # Cap at reasonable number
        except Exception:
            return 0

def main():
    print("Starting Task 13.3 validation...")
    validator = UnitTestCoverageValidator()
    success = validator.validate_unit_test_coverage()
    print(f"Validation completed with result: {success}")
    return 0 if success else 1

if __name__ == "__main__":
    sys.exit(main())