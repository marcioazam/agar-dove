#!/usr/bin/env python3
"""
Comprehensive Validation Script
Validates: Requirements 9.3, 4.3

This script runs all validation tests and checks code quality metrics.
"""

import os
import sys
import subprocess
from pathlib import Path

def run_validation_script(script_path: str, description: str) -> bool:
    """Run a validation script and return success status"""
    print(f"\n=== {description} ===")
    try:
        result = subprocess.run([sys.executable, script_path], 
                              capture_output=True, text=True, timeout=60)
        
        print(result.stdout)
        if result.stderr:
            print("STDERR:", result.stderr)
        
        return result.returncode == 0
    except subprocess.TimeoutExpired:
        print(f"❌ {description} timed out")
        return False
    except Exception as e:
        print(f"❌ {description} failed: {e}")
        return False

def main():
    print("=== Comprehensive Validation Suite ===")
    print("Running all validation tests...")
    
    validations = [
        ("tests/validate_file_organization.py", "File Organization Validation"),
        ("tests/validate_dependency_injection.py", "Dependency Injection Validation"),
        ("tests/validate_unit_test_coverage.py", "Unit Test Coverage Validation"),
    ]
    
    results = []
    
    for script, description in validations:
        if Path(script).exists():
            success = run_validation_script(script, description)
            results.append((description, success))
        else:
            print(f"\n=== {description} ===")
            print(f"❌ Validation script not found: {script}")
            results.append((description, False))
    
    # Summary
    print("\n" + "="*60)
    print("VALIDATION SUMMARY")
    print("="*60)
    
    passed = 0
    total = len(results)
    
    for description, success in results:
        status = "✅ PASSED" if success else "❌ FAILED"
        print(f"{description}: {status}")
        if success:
            passed += 1
    
    print(f"\nOverall: {passed}/{total} validations passed")
    
    if passed == total:
        print("🎉 All validations PASSED! Refactoring is complete.")
        return 0
    else:
        print("⚠️  Some validations failed. Review and fix issues.")
        return 1

if __name__ == "__main__":
    sys.exit(main())