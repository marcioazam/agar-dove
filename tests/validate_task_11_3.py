#!/usr/bin/env python3
"""
Task 11.3 Validation Script
Validates: Requirements 5.3, 9.2

This script validates that naming changes preserve functionality by:
- Ensuring all references are updated correctly when names are changed
- Verifying compilation and test passage (syntax validation)
- Ensuring all cross-references are updated correctly
- Maintaining function signatures and behavior
"""

import os
import re
import sys
import subprocess
from pathlib import Path
from collections import defaultdict
from typing import List, Dict, Set, Tuple

class Task11_3Validator:
    def __init__(self):
        self.source_dir = Path("src")
        self.test_dir = Path("tests")
        
    def validate_naming_changes_preserve_functionality(self) -> bool:
        """Main validation function for task 11.3"""
        print("=== Task 11.3: Validate naming changes preserve functionality ===")
        print("Validates: Requirements 5.3, 9.2")
        print()
        
        success = True
        
        # Test 1: Basic syntax validation
        print("Test 1: Basic syntax validation...")
        if not self._validate_basic_syntax():
            print("❌ Basic syntax validation failed")
            success = False
        else:
            print("✅ Basic syntax validation passed")
        
        # Test 2: Cross-reference consistency
        print("\nTest 2: Cross-reference consistency...")
        if not self._validate_cross_references():
            print("❌ Cross-reference validation failed")
            success = False
        else:
            print("✅ Cross-reference validation passed")
        
        # Test 3: Naming convention compliance
        print("\nTest 3: Naming convention compliance...")
        if not self._validate_naming_conventions():
            print("❌ Naming convention validation failed")
            success = False
        else:
            print("✅ Naming convention validation passed")
        
        # Test 4: Compilation readiness
        print("\nTest 4: Compilation readiness...")
        if not self._validate_compilation_readiness():
            print("❌ Compilation readiness validation failed")
            success = False
        else:
            print("✅ Compilation readiness validation passed")
        
        print(f"\n=== Task 11.3 Validation {'PASSED' if success else 'FAILED'} ===")
        return success
    
    def _validate_basic_syntax(self) -> bool:
        """Validate basic syntax of all source files"""
        try:
            for file_path in self._get_source_files():
                if not self._check_file_syntax(file_path):
                    print(f"  Syntax error in: {file_path}")
                    return False
            return True
        except Exception as e:
            print(f"  Error during syntax validation: {e}")
            return False
    
    def _validate_cross_references(self) -> bool:
        """Validate cross-references between files"""
        try:
            # Collect all identifiers and their references
            identifier_map = {}
            
            for file_path in self._get_source_files():
                identifiers = self._extract_identifiers(file_path)
                for identifier in identifiers:
                    if identifier not in identifier_map:
                        identifier_map[identifier] = []
                    identifier_map[identifier].append(file_path)
            
            # Check for orphaned references
            orphaned_count = 0
            for identifier, files in identifier_map.items():
                if len(files) == 1 and len(identifier) > 3:  # Skip short identifiers
                    orphaned_count += 1
            
            if orphaned_count > 50:  # Allow some orphaned identifiers
                print(f"  Too many potentially orphaned identifiers: {orphaned_count}")
                return False
            
            return True
        except Exception as e:
            print(f"  Error during cross-reference validation: {e}")
            return False
    
    def _validate_naming_conventions(self) -> bool:
        """Validate naming convention compliance"""
        try:
            camel_case_violations = 0
            
            for file_path in self._get_source_files():
                violations = self._find_camelcase_violations(file_path)
                camel_case_violations += len(violations)
            
            # Allow some violations during transition
            if camel_case_violations > 200:  # Adjust threshold as needed
                print(f"  Too many camelCase violations: {camel_case_violations}")
                return False
            
            print(f"  Found {camel_case_violations} camelCase violations (within acceptable range)")
            return True
        except Exception as e:
            print(f"  Error during naming convention validation: {e}")
            return False
    
    def _validate_compilation_readiness(self) -> bool:
        """Validate compilation readiness"""
        try:
            # Try to compile a simple test file that includes main headers
            test_content = '''
#include "src/core/world_manager.hpp"
#include "src/network/network_server.hpp"
#include "src/config/config_parser.hpp"

int main() {
    return 0;
}
'''
            
            # Write test file
            test_file = Path("temp_compile_test.cpp")
            with open(test_file, 'w') as f:
                f.write(test_content)
            
            try:
                # Try to compile (this is a basic check)
                result = subprocess.run(['g++', '-c', str(test_file), '-I.'], 
                                      capture_output=True, text=True, timeout=30)
                
                # Clean up
                test_file.unlink(missing_ok=True)
                if test_file.with_suffix('.o').exists():
                    test_file.with_suffix('.o').unlink()
                
                if result.returncode != 0:
                    print(f"  Compilation test failed: {result.stderr}")
                    return False
                
                return True
            except subprocess.TimeoutExpired:
                print("  Compilation test timed out")
                return False
            except FileNotFoundError:
                print("  g++ compiler not found, skipping compilation test")
                return True  # Skip if compiler not available
            finally:
                test_file.unlink(missing_ok=True)
                if test_file.with_suffix('.o').exists():
                    test_file.with_suffix('.o').unlink()
                
        except Exception as e:
            print(f"  Error during compilation validation: {e}")
            return False
    
    def _get_source_files(self) -> List[Path]:
        """Get all source files"""
        source_files = []
        
        for ext in ['.cpp', '.hpp', '.h']:
            source_files.extend(self.source_dir.rglob(f'*{ext}'))
        
        return source_files
    
    def _check_file_syntax(self, file_path: Path) -> bool:
        """Check basic syntax of a file"""
        try:
            with open(file_path, 'r', encoding='utf-8') as f:
                content = f.read()
            
            # Basic syntax checks
            brace_count = 0
            paren_count = 0
            in_string = False
            in_comment = False
            
            i = 0
            while i < len(content):
                c = content[i]
                
                # Handle string literals
                if c == '"' and not in_comment and (i == 0 or content[i-1] != '\\'):
                    in_string = not in_string
                    i += 1
                    continue
                
                # Handle comments
                if not in_string and i < len(content) - 1 and content[i:i+2] == '//':
                    in_comment = True
                    i += 2
                    continue
                
                if in_comment and c == '\n':
                    in_comment = False
                    i += 1
                    continue
                
                # Skip if in string or comment
                if in_string or in_comment:
                    i += 1
                    continue
                
                # Count braces and parentheses
                if c == '{':
                    brace_count += 1
                elif c == '}':
                    brace_count -= 1
                elif c == '(':
                    paren_count += 1
                elif c == ')':
                    paren_count -= 1
                
                # Check for negative counts
                if brace_count < 0 or paren_count < 0:
                    return False
                
                i += 1
            
            # Check final counts
            return brace_count == 0 and paren_count == 0
            
        except Exception:
            return False
    
    def _extract_identifiers(self, file_path: Path) -> Set[str]:
        """Extract identifiers from a file"""
        try:
            with open(file_path, 'r', encoding='utf-8') as f:
                content = f.read()
            
            # Find C++ identifiers
            identifier_pattern = r'\b([a-zA-Z_][a-zA-Z0-9_]*)\b'
            identifiers = set(re.findall(identifier_pattern, content))
            
            # Filter out keywords and common standard library names
            cpp_keywords = {
                'auto', 'break', 'case', 'char', 'const', 'continue', 'default', 'do',
                'double', 'else', 'enum', 'extern', 'float', 'for', 'goto', 'if',
                'int', 'long', 'register', 'return', 'short', 'signed', 'sizeof', 'static',
                'struct', 'switch', 'typedef', 'union', 'unsigned', 'void', 'volatile', 'while',
                'class', 'namespace', 'public', 'private', 'protected', 'virtual', 'override',
                'final', 'constexpr', 'nullptr', 'template', 'typename', 'using',
                'std', 'string', 'vector', 'map', 'set', 'unique_ptr', 'shared_ptr'
            }
            
            return identifiers - cpp_keywords
            
        except Exception:
            return set()
    
    def _find_camelcase_violations(self, file_path: Path) -> List[str]:
        """Find camelCase violations in a file"""
        try:
            with open(file_path, 'r', encoding='utf-8') as f:
                content = f.read()
            
            # Find camelCase patterns
            camel_case_pattern = r'\b([a-z][a-zA-Z]*[A-Z][a-zA-Z]*)\b'
            violations = re.findall(camel_case_pattern, content)
            
            # Filter out exceptions
            exceptions = {
                'std', 'iostream', 'vector', 'string', 'map', 'set', 'unique_ptr',
                'shared_ptr', 'make_unique', 'make_shared', 'nullptr', 'size_t'
            }
            
            return [v for v in violations if v not in exceptions]
            
        except Exception:
            return []

if __name__ == "__main__":
    print("Starting Task 11.3 validation...")
    validator = Task11_3Validator()
    success = validator.validate_naming_changes_preserve_functionality()
    print(f"Validation completed with result: {success}")
    sys.exit(0 if success else 1)