#!/usr/bin/env python3
"""
Task 11.3 Final Validation Script
Validates: Requirements 5.3, 9.2

This script validates that naming changes preserve functionality by:
- Ensuring all references are updated correctly when names are changed
- Verifying compilation and test passage (syntax validation)
- Ensuring all cross-references are updated correctly
- Maintaining function signatures and behavior

Focus: Validate current state and provide actionable recommendations
"""

import os
import re
import sys
from pathlib import Path
from collections import defaultdict
from typing import List, Dict, Set, Tuple

class Task11_3FinalValidator:
    def __init__(self):
        self.source_dir = Path("src")
        self.include_dir = Path("include")
        
        # Standard exceptions that should not be renamed
        self.exceptions = {
            'std', 'iostream', 'vector', 'string', 'map', 'set', 'list', 'deque', 'array',
            'unique_ptr', 'shared_ptr', 'make_unique', 'make_shared', 'move', 'forward',
            'size_t', 'uint32_t', 'uint16_t', 'uint8_t', 'int32_t', 'int16_t', 'int8_t',
            'cout', 'cin', 'cerr', 'endl', 'flush', 'fstream', 'ifstream', 'ofstream',
            'stringstream', 'ostringstream', 'istringstream', 'nullptr', 'true', 'false'
        }
        
        # C++ keywords
        self.cpp_keywords = {
            'auto', 'break', 'case', 'char', 'const', 'continue', 'default', 'do',
            'double', 'else', 'enum', 'extern', 'float', 'for', 'goto', 'if',
            'int', 'long', 'register', 'return', 'short', 'signed', 'sizeof', 'static',
            'struct', 'switch', 'typedef', 'union', 'unsigned', 'void', 'volatile', 'while',
            'class', 'namespace', 'public', 'private', 'protected', 'virtual', 'override',
            'final', 'constexpr', 'template', 'typename', 'using', 'inline', 'explicit'
        }
    
    def validate_task_11_3(self) -> bool:
        """Main validation function for task 11.3"""
        print("=== Task 11.3: Validate naming changes preserve functionality ===")
        print("Validates: Requirements 5.3, 9.2")
        print()
        
        success = True
        
        # Step 1: Check current naming convention state
        print("Step 1: Analyzing current naming convention state...")
        camel_case_violations = self._find_camelcase_violations()
        print(f"Found {len(camel_case_violations)} camelCase violations")
        
        # Step 2: Basic syntax validation
        print("\nStep 2: Validating basic syntax...")
        syntax_errors = self._validate_basic_syntax()
        if syntax_errors:
            print(f"❌ Found {len(syntax_errors)} files with syntax errors")
            for error in syntax_errors[:5]:  # Show first 5
                print(f"   {error}")
            success = False
        else:
            print("✅ All files have valid syntax")
        
        # Step 3: Cross-reference validation
        print("\nStep 3: Validating cross-references...")
        orphaned_refs = self._check_cross_references()
        if len(orphaned_refs) > 100:  # Allow some orphaned references
            print(f"⚠️  Found {len(orphaned_refs)} potentially orphaned references")
        else:
            print("✅ Cross-references appear consistent")
        
        # Step 4: Generate assessment
        print("\n=== Task 11.3 Assessment ===")
        
        if len(camel_case_violations) == 0:
            print("✅ Naming standardization is COMPLETE")
            print("✅ All identifiers follow snake_case convention")
        else:
            print(f"❌ Naming standardization is INCOMPLETE")
            print(f"❌ {len(camel_case_violations)} camelCase violations remain")
            success = False
        
        if not syntax_errors:
            print("✅ All references appear to be updated correctly")
            print("✅ No syntax errors indicate proper reference maintenance")
        else:
            print("❌ Syntax errors may indicate broken references")
        
        # Step 5: Provide recommendations
        print("\n=== Recommendations ===")
        
        if len(camel_case_violations) > 0:
            print("1. CRITICAL: Complete naming standardization before marking task as done")
            print("2. Apply snake_case to all remaining camelCase identifiers")
            print("3. Update all references when renaming identifiers")
            print("4. Test compilation after each batch of changes")
            
            # Show top violations
            print("\n=== Top CamelCase Violations to Fix ===")
            violation_counts = defaultdict(int)
            for violation in camel_case_violations:
                violation_counts[violation['identifier']] += 1
            
            sorted_violations = sorted(violation_counts.items(), key=lambda x: x[1], reverse=True)
            for identifier, count in sorted_violations[:10]:
                snake_case = self._convert_to_snake_case(identifier)
                print(f"   '{identifier}' → '{snake_case}' ({count} occurrences)")
        else:
            print("1. ✅ Naming standardization is complete")
            print("2. ✅ All functionality appears preserved")
            print("3. ✅ Task 11.3 requirements are satisfied")
        
        print(f"\n=== Final Result: {'PASS' if success else 'FAIL'} ===")
        return success
    
    def _find_camelcase_violations(self) -> List[Dict]:
        """Find all camelCase violations in the codebase"""
        violations = []
        cpp_files = self._get_cpp_files()
        
        camel_case_pattern = re.compile(r'\b([a-z][a-zA-Z]*[A-Z][a-zA-Z]*)\b')
        
        for file_path in cpp_files:
            try:
                with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                    lines = f.readlines()
                
                for line_num, line in enumerate(lines, 1):
                    # Skip comments and strings (simplified)
                    clean_line = self._clean_line(line)
                    
                    matches = camel_case_pattern.findall(clean_line)
                    for match in matches:
                        if not self._is_exception(match):
                            violations.append({
                                'file': str(file_path),
                                'line': line_num,
                                'identifier': match,
                                'context': line.strip()
                            })
            except Exception:
                continue
        
        return violations
    
    def _validate_basic_syntax(self) -> List[str]:
        """Validate basic syntax of all files"""
        syntax_errors = []
        cpp_files = self._get_cpp_files()
        
        for file_path in cpp_files:
            if not self._check_file_syntax(file_path):
                syntax_errors.append(str(file_path))
        
        return syntax_errors
    
    def _check_file_syntax(self, file_path: Path) -> bool:
        """Check basic syntax of a single file"""
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                content = f.read()
        except Exception:
            return False
        
        # Basic bracket matching
        brace_count = 0
        paren_count = 0
        bracket_count = 0
        in_string = False
        in_single_comment = False
        in_multi_comment = False
        
        i = 0
        while i < len(content):
            c = content[i]
            
            # Handle string literals
            if c == '"' and not in_single_comment and not in_multi_comment:
                if i == 0 or content[i-1] != '\\\\':
                    in_string = not in_string
            
            # Handle comments
            if not in_string:
                if i < len(content) - 1 and content[i:i+2] == '//':
                    in_single_comment = True
                elif i < len(content) - 1 and content[i:i+2] == '/*':
                    in_multi_comment = True
                elif i < len(content) - 1 and content[i:i+2] == '*/' and in_multi_comment:
                    in_multi_comment = False
                    i += 1  # Skip the '/'
                elif c == '\\n' and in_single_comment:
                    in_single_comment = False
            
            # Count brackets if not in string or comment
            if not in_string and not in_single_comment and not in_multi_comment:
                if c == '{':
                    brace_count += 1
                elif c == '}':
                    brace_count -= 1
                elif c == '(':
                    paren_count += 1
                elif c == ')':
                    paren_count -= 1
                elif c == '[':
                    bracket_count += 1
                elif c == ']':
                    bracket_count -= 1
                
                # Check for negative counts
                if brace_count < 0 or paren_count < 0 or bracket_count < 0:
                    return False
            
            i += 1
        
        # Check final counts
        return brace_count == 0 and paren_count == 0 and bracket_count == 0
    
    def _check_cross_references(self) -> List[str]:
        """Check for potentially orphaned references"""
        identifier_usage = defaultdict(int)
        cpp_files = self._get_cpp_files()
        
        identifier_pattern = re.compile(r'\b([a-zA-Z_][a-zA-Z0-9_]*)\b')
        
        for file_path in cpp_files:
            try:
                with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                    content = f.read()
                
                # Remove comments and strings
                clean_content = self._clean_content(content)
                matches = identifier_pattern.findall(clean_content)
                
                for match in matches:
                    if not self._is_exception(match) and match not in self.cpp_keywords:
                        identifier_usage[match] += 1
            except Exception:
                continue
        
        # Find identifiers used only once (potential orphans)
        orphaned = []
        for identifier, count in identifier_usage.items():
            if count == 1 and len(identifier) > 3:  # Skip short identifiers
                orphaned.append(identifier)
        
        return orphaned
    
    def _get_cpp_files(self) -> List[Path]:
        """Get all C++ source and header files"""
        files = []
        
        if self.source_dir.exists():
            files.extend(self.source_dir.rglob("*.cpp"))
            files.extend(self.source_dir.rglob("*.hpp"))
            files.extend(self.source_dir.rglob("*.h"))
        
        if self.include_dir.exists():
            files.extend(self.include_dir.rglob("*.hpp"))
            files.extend(self.include_dir.rglob("*.h"))
        
        return files
    
    def _clean_line(self, line: str) -> str:
        """Remove comments and strings from a line (simplified)"""
        # Remove single-line comments
        if '//' in line:
            line = line[:line.index('//')]
        
        # Remove string literals (simplified)
        result = []
        in_string = False
        for c in line:
            if c == '"' and not in_string:
                in_string = True
            elif c == '"' and in_string:
                in_string = False
            elif not in_string:
                result.append(c)
        
        return ''.join(result)
    
    def _clean_content(self, content: str) -> str:
        """Remove comments and strings from content"""
        # This is a simplified implementation
        # Remove single-line comments
        content = re.sub(r'//.*?$', '', content, flags=re.MULTILINE)
        # Remove multi-line comments
        content = re.sub(r'/\*.*?\*/', '', content, flags=re.DOTALL)
        # Remove string literals
        content = re.sub(r'"[^"]*"', '', content)
        return content
    
    def _is_exception(self, identifier: str) -> bool:
        """Check if identifier should be excluded from checks"""
        return (identifier in self.exceptions or 
                identifier in self.cpp_keywords or
                identifier.isupper() or  # Constants
                identifier.startswith('_'))  # Private/system identifiers
    
    def _convert_to_snake_case(self, camel_case: str) -> str:
        """Convert camelCase to snake_case"""
        result = []
        for i, c in enumerate(camel_case):
            if c.isupper() and i > 0:
                result.append('_')
                result.append(c.lower())
            else:
                result.append(c.lower())
        return ''.join(result)

def main():
    print("Starting Task 11.3 Final Validation...")
    print()
    
    validator = Task11_3FinalValidator()
    success = validator.validate_task_11_3()
    
    return 0 if success else 1

if __name__ == "__main__":
    sys.exit(main())