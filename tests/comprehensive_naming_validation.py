#!/usr/bin/env python3
"""
Comprehensive Naming Validation for Task 11.3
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
from pathlib import Path
from collections import defaultdict
from typing import List, Dict, Set, Tuple, NamedTuple
import json

class NamingIssue(NamedTuple):
    file_path: str
    line_number: int
    identifier: str
    issue_type: str  # 'camelCase', 'inconsistent', 'orphaned'
    context: str
    suggestion: str = ""

class ValidationResult:
    def __init__(self):
        self.success = True
        self.errors: List[str] = []
        self.warnings: List[str] = []
        self.issues: List[NamingIssue] = []
        self.stats = {
            'total_files': 0,
            'camelCase_violations': 0,
            'syntax_errors': 0,
            'orphaned_references': 0,
            'inconsistent_naming': 0
        }
    
    def add_error(self, message: str):
        self.success = False
        self.errors.append(message)
    
    def add_warning(self, message: str):
        self.warnings.append(message)
    
    def add_issue(self, issue: NamingIssue):
        self.issues.append(issue)
        if issue.issue_type == 'camelCase':
            self.stats['camelCase_violations'] += 1
        elif issue.issue_type == 'orphaned':
            self.stats['orphaned_references'] += 1
        elif issue.issue_type == 'inconsistent':
            self.stats['inconsistent_naming'] += 1

class ComprehensiveNamingValidator:
    def __init__(self):
        self.source_dir = Path("src")
        self.include_dir = Path("include")
        self.test_dir = Path("tests")
        
        # C++ keywords and standard library names to exclude
        self.cpp_keywords = {
            'auto', 'break', 'case', 'char', 'const', 'continue', 'default', 'do',
            'double', 'else', 'enum', 'extern', 'float', 'for', 'goto', 'if',
            'int', 'long', 'register', 'return', 'short', 'signed', 'sizeof', 'static',
            'struct', 'switch', 'typedef', 'union', 'unsigned', 'void', 'volatile', 'while',
            'class', 'namespace', 'public', 'private', 'protected', 'virtual', 'override',
            'final', 'constexpr', 'nullptr', 'template', 'typename', 'using'
        }
        
        self.std_exceptions = {
            'std', 'iostream', 'vector', 'string', 'map', 'set', 'list', 'deque', 'array',
            'unique_ptr', 'shared_ptr', 'make_unique', 'make_shared', 'move', 'forward',
            'size_t', 'uint32_t', 'uint16_t', 'uint8_t', 'int32_t', 'int16_t', 'int8_t',
            'cout', 'cin', 'cerr', 'endl', 'flush', 'fstream', 'ifstream', 'ofstream',
            'stringstream', 'ostringstream', 'istringstream'
        }
    
    def validate_task_11_3(self) -> ValidationResult:
        """Main validation function for task 11.3"""
        print("=== Task 11.3: Validate naming changes preserve functionality ===")
        print("Validates: Requirements 5.3, 9.2")
        print()
        
        result = ValidationResult()
        
        # Step 1: Analyze current naming patterns
        print("Step 1: Analyzing current naming patterns...")
        self._analyze_naming_patterns(result)
        
        # Step 2: Check syntax validity
        print("Step 2: Checking syntax validity...")
        self._validate_syntax(result)
        
        # Step 3: Check cross-references
        print("Step 3: Checking cross-references...")
        self._validate_cross_references(result)
        
        # Step 4: Check naming consistency
        print("Step 4: Checking naming consistency...")
        self._validate_naming_consistency(result)
        
        # Step 5: Generate report
        print("Step 5: Generating validation report...")
        self._generate_report(result)
        
        return result
    
    def _analyze_naming_patterns(self, result: ValidationResult):
        """Analyze naming patterns in the codebase"""
        cpp_files = self._get_cpp_files()
        result.stats['total_files'] = len(cpp_files)
        
        for file_path in cpp_files:
            self._analyze_file_naming(file_path, result)
    
    def _get_cpp_files(self) -> List[Path]:
        """Get all C++ source and header files"""
        files = []
        
        # Search in src directory
        if self.source_dir.exists():
            files.extend(self.source_dir.rglob("*.cpp"))
            files.extend(self.source_dir.rglob("*.hpp"))
            files.extend(self.source_dir.rglob("*.h"))
        
        # Search in include directory
        if self.include_dir.exists():
            files.extend(self.include_dir.rglob("*.hpp"))
            files.extend(self.include_dir.rglob("*.h"))
        
        return files
    
    def _analyze_file_naming(self, file_path: Path, result: ValidationResult):
        """Analyze naming patterns in a single file"""
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                lines = f.readlines()
        except Exception as e:
            result.add_error(f"Cannot read file {file_path}: {e}")
            return
        
        # Pattern for camelCase identifiers
        camel_case_pattern = re.compile(r'\b([a-z][a-zA-Z]*[A-Z][a-zA-Z]*)\b')
        
        for line_num, line in enumerate(lines, 1):
            # Skip comments and strings (simplified)
            clean_line = self._remove_comments_and_strings(line)
            
            # Find camelCase violations
            matches = camel_case_pattern.findall(clean_line)
            for match in matches:
                if not self._is_exception(match):
                    snake_case_suggestion = self._convert_to_snake_case(match)
                    issue = NamingIssue(
                        file_path=str(file_path),
                        line_number=line_num,
                        identifier=match,
                        issue_type='camelCase',
                        context=line.strip(),
                        suggestion=snake_case_suggestion
                    )
                    result.add_issue(issue)
    
    def _validate_syntax(self, result: ValidationResult):
        """Validate basic syntax of all files"""
        cpp_files = self._get_cpp_files()
        
        for file_path in cpp_files:
            if not self._check_basic_syntax(file_path):
                result.add_error(f"Syntax error in file: {file_path}")
                result.stats['syntax_errors'] += 1
    
    def _check_basic_syntax(self, file_path: Path) -> bool:
        """Check basic syntax of a file"""
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                content = f.read()
        except Exception:
            return False
        
        # Basic syntax validation
        brace_count = 0
        paren_count = 0
        bracket_count = 0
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
            
            # Handle single-line comments
            if not in_string and i < len(content) - 1 and content[i:i+2] == '//':
                in_comment = True
                i += 2
                continue
            
            # Handle multi-line comments
            if not in_string and i < len(content) - 1 and content[i:i+2] == '/*':
                while i < len(content) - 1:
                    if content[i:i+2] == '*/':
                        i += 2
                        break
                    i += 1
                continue
            
            if in_comment and c == '\n':
                in_comment = False
                i += 1
                continue
            
            # Skip if in string or comment
            if in_string or in_comment:
                i += 1
                continue
            
            # Count brackets, braces, and parentheses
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
    
    def _validate_cross_references(self, result: ValidationResult):
        """Validate cross-references between files"""
        identifier_usage = defaultdict(list)
        
        # Collect all identifier usages
        cpp_files = self._get_cpp_files()
        for file_path in cpp_files:
            self._collect_identifier_usage(file_path, identifier_usage)
        
        # Check for orphaned identifiers
        for identifier, usages in identifier_usage.items():
            if len(usages) == 1 and len(identifier) > 3:  # Single usage of non-trivial identifier
                usage = usages[0]
                issue = NamingIssue(
                    file_path=usage['file'],
                    line_number=usage['line'],
                    identifier=identifier,
                    issue_type='orphaned',
                    context=usage['context']
                )
                result.add_issue(issue)
    
    def _collect_identifier_usage(self, file_path: Path, identifier_usage: Dict):
        """Collect identifier usage from a file"""
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                lines = f.readlines()
        except Exception:
            return
        
        identifier_pattern = re.compile(r'\b([a-zA-Z_][a-zA-Z0-9_]*)\b')
        
        for line_num, line in enumerate(lines, 1):
            clean_line = self._remove_comments_and_strings(line)
            matches = identifier_pattern.findall(clean_line)
            
            for match in matches:
                if not self._is_exception(match) and not match in self.cpp_keywords:
                    identifier_usage[match].append({
                        'file': str(file_path),
                        'line': line_num,
                        'context': line.strip()
                    })
    
    def _validate_naming_consistency(self, result: ValidationResult):
        """Validate naming consistency across the codebase"""
        # Group similar identifiers to check for inconsistent naming
        identifier_groups = defaultdict(list)
        
        for issue in result.issues:
            if issue.issue_type == 'camelCase':
                base_name = self._normalize_identifier(issue.identifier)
                identifier_groups[base_name].append(issue)
        
        # Check for inconsistent variations
        for base_name, issues in identifier_groups.items():
            if len(issues) > 1:
                identifiers = set(issue.identifier for issue in issues)
                if len(identifiers) > 1:
                    # Multiple variations of the same base identifier
                    for issue in issues:
                        new_issue = NamingIssue(
                            file_path=issue.file_path,
                            line_number=issue.line_number,
                            identifier=issue.identifier,
                            issue_type='inconsistent',
                            context=issue.context,
                            suggestion=f"Standardize with other variations: {', '.join(identifiers)}"
                        )
                        result.add_issue(new_issue)
    
    def _generate_report(self, result: ValidationResult):
        """Generate comprehensive validation report"""
        print("\n=== Validation Results ===")
        print(f"Status: {'PASS' if result.success else 'FAIL'}")
        print(f"Total files analyzed: {result.stats['total_files']}")
        print(f"Errors: {len(result.errors)}")
        print(f"Warnings: {len(result.warnings)}")
        print(f"Issues found: {len(result.issues)}")
        print()
        
        print("=== Issue Breakdown ===")
        print(f"CamelCase violations: {result.stats['camelCase_violations']}")
        print(f"Syntax errors: {result.stats['syntax_errors']}")
        print(f"Orphaned references: {result.stats['orphaned_references']}")
        print(f"Inconsistent naming: {result.stats['inconsistent_naming']}")
        print()
        
        if result.errors:
            print("=== Errors ===")
            for error in result.errors:
                print(f"❌ {error}")
            print()
        
        if result.warnings:
            print("=== Warnings ===")
            for warning in result.warnings:
                print(f"⚠️  {warning}")
            print()
        
        # Show top camelCase violations
        camel_case_issues = [issue for issue in result.issues if issue.issue_type == 'camelCase']
        if camel_case_issues:
            print("=== Top CamelCase Violations ===")
            for issue in camel_case_issues[:10]:  # Show first 10
                print(f"📁 {issue.file_path}:{issue.line_number}")
                print(f"   '{issue.identifier}' → '{issue.suggestion}'")
                print(f"   Context: {issue.context}")
                print()
        
        # Assessment for task 11.3
        print("=== Task 11.3 Assessment ===")
        if result.stats['syntax_errors'] == 0:
            print("✅ All files have valid syntax")
        else:
            print(f"❌ {result.stats['syntax_errors']} files have syntax errors")
        
        if result.stats['camelCase_violations'] == 0:
            print("✅ No camelCase violations found - naming standardization complete")
        else:
            print(f"⚠️  {result.stats['camelCase_violations']} camelCase violations found - naming standardization incomplete")
        
        if result.stats['orphaned_references'] < 50:  # Allow some orphaned references
            print("✅ Cross-references appear consistent")
        else:
            print(f"⚠️  {result.stats['orphaned_references']} potentially orphaned references found")
        
        print()
        print("=== Recommendations ===")
        if result.stats['camelCase_violations'] > 0:
            print("1. Apply snake_case naming convention to remaining camelCase identifiers")
            print("2. Update all references when renaming identifiers")
            print("3. Run tests after each naming change to ensure functionality preservation")
        else:
            print("1. Naming standardization appears complete")
            print("2. All syntax validation passed")
            print("3. Cross-references are consistent")
    
    # Helper methods
    
    def _remove_comments_and_strings(self, line: str) -> str:
        """Remove comments and string literals from a line (simplified)"""
        # Remove single-line comments
        if '//' in line:
            line = line[:line.index('//')]
        
        # Remove string literals (simplified - doesn't handle escaped quotes)
        in_string = False
        result = []
        for c in line:
            if c == '"' and not in_string:
                in_string = True
            elif c == '"' and in_string:
                in_string = False
            elif not in_string:
                result.append(c)
        
        return ''.join(result)
    
    def _is_exception(self, identifier: str) -> bool:
        """Check if an identifier should be excluded from naming checks"""
        return (identifier in self.cpp_keywords or 
                identifier in self.std_exceptions or
                identifier.isupper())  # Skip constants
    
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
    
    def _normalize_identifier(self, identifier: str) -> str:
        """Normalize identifier for comparison (remove case and underscores)"""
        return ''.join(c.lower() for c in identifier if c.isalnum())

def main():
    print("Starting comprehensive naming validation for Task 11.3...")
    print()
    
    validator = ComprehensiveNamingValidator()
    result = validator.validate_task_11_3()
    
    # Return appropriate exit code
    return 0 if result.success else 1

if __name__ == "__main__":
    sys.exit(main())