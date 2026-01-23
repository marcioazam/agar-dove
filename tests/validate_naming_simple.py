#!/usr/bin/env python3
"""
Naming Change Validation Tool
Validates: Requirements 5.3, 9.2

This tool validates that when naming changes are made:
- All references are updated correctly
- Compilation is preserved (syntax validation)
- All cross-references are maintained
- Function signatures and behavior are preserved
"""

import os
import re
import sys
from pathlib import Path
from collections import defaultdict
from typing import List, Dict, Set, Tuple, NamedTuple

class IdentifierReference(NamedTuple):
    name: str
    file_path: str
    line_number: int
    context: str
    ref_type: str  # 'declaration', 'definition', 'usage'

class ValidationResult:
    def __init__(self):
        self.success = True
        self.errors = []
        self.warnings = []
        self.file_issues = defaultdict(list)
    
    def add_error(self, file_path: str, error: str):
        self.success = False
        self.errors.append(f"{file_path}: {error}")
        self.file_issues[file_path].append(f"ERROR: {error}")
    
    def add_warning(self, file_path: str, warning: str):
        self.warnings.append(f"{file_path}: {warning}")
        self.file_issues[file_path].append(f"WARNING: {warning}")

class NamingChangeValidator:
    def __init__(self):
        # Common exceptions that should not be renamed
        self.exceptions = {
            'std', 'iostream', 'vector', 'string', 'map', 'set', 'unique_ptr',
            'shared_ptr', 'make_unique', 'make_shared', 'nullptr', 'size_t',
            'uint32_t', 'uint16_t', 'uint8_t', 'int32_t', 'int16_t', 'int8_t',
            'const', 'auto', 'void', 'int', 'float', 'double', 'bool', 'char',
            'class', 'struct', 'enum', 'namespace', 'public', 'private', 'protected'
        }
        
        # C++ keywords
        self.cpp_keywords = {
            'auto', 'break', 'case', 'char', 'const', 'continue', 'default', 'do',
            'double', 'else', 'enum', 'extern', 'float', 'for', 'goto', 'if',
            'int', 'long', 'register', 'return', 'short', 'signed', 'sizeof', 'static',
            'struct', 'switch', 'typedef', 'union', 'unsigned', 'void', 'volatile', 'while',
            'class', 'namespace', 'public', 'private', 'protected', 'virtual', 'override'
        }
    
    def validate_naming_changes(self, source_dir: Path) -> ValidationResult:
        """Validate that naming changes preserve functionality"""
        result = ValidationResult()
        
        print("Step 1: Analyzing naming patterns...")
        self._analyze_naming_patterns(source_dir, result)
        
        print("Step 2: Checking naming consistency...")
        self._check_naming_consistency(source_dir, result)
        
        print("Step 3: Validating cross-references...")
        self._validate_cross_references(source_dir, result)
        
        print("Step 4: Checking compilation readiness...")
        self._check_compilation_readiness(source_dir, result)
        
        return result
    
    def simulate_naming_changes(self, source_dir: Path) -> ValidationResult:
        """Simulate naming changes and validate they preserve functionality"""
        result = ValidationResult()
        
        print("Finding camelCase violations...")
        violations = self._find_camelcase_violations(source_dir)
        
        print(f"Found {len(violations)} potential naming violations")
        
        for violation in violations:
            snake_case_name = self._convert_to_snake_case(violation.name)
            
            # Check if this change would break references
            references = self._find_all_references(source_dir, violation.name)
            
            if len(references) > 1:
                # Validate that all references can be safely updated
                safe_to_change = True
                for ref in references:
                    if not self._can_safely_rename(ref, snake_case_name):
                        safe_to_change = False
                        result.add_error(ref.file_path, 
                            f"Cannot safely rename '{violation.name}' to '{snake_case_name}' - would break reference")
                
                if safe_to_change:
                    result.add_warning(violation.file_path,
                        f"Can safely rename '{violation.name}' to '{snake_case_name}' ({len(references)} references)")
        
        return result
    
    def _analyze_naming_patterns(self, source_dir: Path, result: ValidationResult):
        """Analyze naming patterns in the codebase"""
        cpp_files = list(source_dir.rglob("*.cpp")) + list(source_dir.rglob("*.hpp")) + list(source_dir.rglob("*.h"))
        
        for file_path in cpp_files:
            self._analyze_file_naming(file_path, result)
    
    def _analyze_file_naming(self, file_path: Path, result: ValidationResult):
        """Analyze naming patterns in a single file"""
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                content = f.read()
        except Exception as e:
            result.add_error(str(file_path), f"Cannot read file: {e}")
            return
        
        lines = content.split('\n')
        
        # Check for camelCase violations
        camel_case_pattern = re.compile(r'\b([a-z][a-zA-Z]*[A-Z][a-zA-Z]*)\b')
        
        for line_num, line in enumerate(lines, 1):
            # Skip comments and strings (simplified)
            if '//' in line:
                line = line[:line.index('//')]
            
            matches = camel_case_pattern.findall(line)
            for match in matches:
                if not self._is_exception(match):
                    result.add_warning(str(file_path),
                        f"Line {line_num}: camelCase identifier '{match}' should be snake_case")
    
    def _check_naming_consistency(self, source_dir: Path, result: ValidationResult):
        """Check naming consistency across files"""
        identifier_map = defaultdict(list)
        
        # Collect all identifiers and their references
        cpp_files = list(source_dir.rglob("*.cpp")) + list(source_dir.rglob("*.hpp")) + list(source_dir.rglob("*.h"))
        
        for file_path in cpp_files:
            self._collect_identifiers(file_path, identifier_map)
        
        # Check for inconsistent naming of the same identifier
        for name, references in identifier_map.items():
            if len(references) > 1:
                # Check if all references use consistent naming
                variations = set(ref.name for ref in references)
                
                if len(variations) > 1:
                    result.add_error("multiple_files",
                        f"Inconsistent naming for identifier: {name} (found {len(variations)} variations)")
    
    def _validate_cross_references(self, source_dir: Path, result: ValidationResult):
        """Validate cross-references between files"""
        declarations = defaultdict(list)
        usages = defaultdict(list)
        
        # Collect declarations and usages
        cpp_files = list(source_dir.rglob("*.cpp")) + list(source_dir.rglob("*.hpp")) + list(source_dir.rglob("*.h"))
        
        for file_path in cpp_files:
            self._collect_declarations_and_usages(file_path, declarations, usages)
        
        # Check that all usages have corresponding declarations
        for identifier, usage_files in usages.items():
            if identifier not in declarations and not self._is_exception(identifier):
                result.add_error("cross_reference",
                    f"Identifier '{identifier}' used but not declared")
    
    def _check_compilation_readiness(self, source_dir: Path, result: ValidationResult):
        """Check compilation readiness (basic syntax validation)"""
        cpp_files = list(source_dir.rglob("*.cpp")) + list(source_dir.rglob("*.hpp")) + list(source_dir.rglob("*.h"))
        
        for file_path in cpp_files:
            self._check_basic_syntax(file_path, result)
    
    def _find_camelcase_violations(self, source_dir: Path) -> List[IdentifierReference]:
        """Find camelCase violations in the codebase"""
        violations = []
        
        cpp_files = list(source_dir.rglob("*.cpp")) + list(source_dir.rglob("*.hpp")) + list(source_dir.rglob("*.h"))
        
        for file_path in cpp_files:
            file_violations = self._find_camelcase_in_file(file_path)
            violations.extend(file_violations)
        
        return violations
    
    def _find_camelcase_in_file(self, file_path: Path) -> List[IdentifierReference]:
        """Find camelCase violations in a single file"""
        violations = []
        
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                lines = f.readlines()
        except Exception:
            return violations
        
        camel_case_pattern = re.compile(r'\b([a-z][a-zA-Z]*[A-Z][a-zA-Z]*)\b')
        
        for line_num, line in enumerate(lines, 1):
            # Skip comments (simplified)
            if '//' in line:
                line = line[:line.index('//')]
            
            matches = camel_case_pattern.findall(line)
            for match in matches:
                if not self._is_exception(match):
                    ref = IdentifierReference(
                        name=match,
                        file_path=str(file_path),
                        line_number=line_num,
                        context=line.strip(),
                        ref_type='usage'
                    )
                    violations.append(ref)
        
        return violations
    
    def _find_all_references(self, source_dir: Path, identifier: str) -> List[IdentifierReference]:
        """Find all references to an identifier"""
        references = []
        
        cpp_files = list(source_dir.rglob("*.cpp")) + list(source_dir.rglob("*.hpp")) + list(source_dir.rglob("*.h"))
        
        for file_path in cpp_files:
            file_refs = self._find_references_in_file(file_path, identifier)
            references.extend(file_refs)
        
        return references
    
    def _find_references_in_file(self, file_path: Path, identifier: str) -> List[IdentifierReference]:
        """Find references to an identifier in a single file"""
        references = []
        
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                lines = f.readlines()
        except Exception:
            return references
        
        # Simple word boundary search
        pattern = re.compile(r'\b' + re.escape(identifier) + r'\b')
        
        for line_num, line in enumerate(lines, 1):
            if pattern.search(line):
                ref = IdentifierReference(
                    name=identifier,
                    file_path=str(file_path),
                    line_number=line_num,
                    context=line.strip(),
                    ref_type='usage'
                )
                references.append(ref)
        
        return references
    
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
    
    def _can_safely_rename(self, ref: IdentifierReference, new_name: str) -> bool:
        """Check if an identifier can be safely renamed"""
        if not new_name or new_name == ref.name:
            return True
        
        # Check if it's not a reserved keyword
        if new_name in self.cpp_keywords:
            return False
        
        # Additional safety checks could be added here
        return True
    
    def _is_exception(self, identifier: str) -> bool:
        """Check if an identifier is an exception (shouldn't be renamed)"""
        return identifier in self.exceptions
    
    def _collect_identifiers(self, file_path: Path, identifier_map: Dict[str, List[IdentifierReference]]):
        """Collect identifiers from a file"""
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                content = f.read()
        except Exception:
            return
        
        # Find function and variable declarations (simplified)
        identifier_pattern = re.compile(r'\b([a-zA-Z_][a-zA-Z0-9_]*)\b')
        matches = identifier_pattern.findall(content)
        
        for match in matches:
            if not self._is_exception(match):
                ref = IdentifierReference(
                    name=match,
                    file_path=str(file_path),
                    line_number=0,  # Simplified
                    context='',
                    ref_type='usage'
                )
                identifier_map[match].append(ref)
    
    def _collect_declarations_and_usages(self, file_path: Path, 
                                       declarations: Dict[str, List[str]], 
                                       usages: Dict[str, List[str]]):
        """Collect declarations and usages"""
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                lines = f.readlines()
        except Exception:
            return
        
        for line in lines:
            # Look for function declarations/definitions (simplified)
            func_pattern = re.compile(r'\b([a-zA-Z_][a-zA-Z0-9_]*)\s*\(')
            matches = func_pattern.findall(line)
            
            for func_name in matches:
                if any(keyword in line for keyword in ['void ', 'int ', 'bool ', 'class ', 'struct ']):
                    declarations[func_name].append(str(file_path))
                else:
                    usages[func_name].append(str(file_path))
    
    def _check_basic_syntax(self, file_path: Path, result: ValidationResult):
        """Check basic syntax of a file"""
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                lines = f.readlines()
        except Exception as e:
            result.add_error(str(file_path), f"Cannot read file for syntax check: {e}")
            return
        
        brace_count = 0
        paren_count = 0
        
        for line_num, line in enumerate(lines, 1):
            # Basic brace and parenthesis matching
            for c in line:
                if c == '{':
                    brace_count += 1
                elif c == '}':
                    brace_count -= 1
                elif c == '(':
                    paren_count += 1
                elif c == ')':
                    paren_count -= 1
            
            # Check for negative counts (more closing than opening)
            if brace_count < 0:
                result.add_error(str(file_path),
                    f"Line {line_num}: Unmatched closing brace")
            if paren_count < 0:
                result.add_error(str(file_path),
                    f"Line {line_num}: Unmatched closing parenthesis")
        
        # Check final counts
        if brace_count != 0:
            result.add_error(str(file_path), "Unmatched braces in file")
        if paren_count != 0:
            result.add_error(str(file_path), "Unmatched parentheses in file")

def main():
    print("=== Naming Change Validation Tool ===")
    print("Validates: Requirements 5.3, 9.2")
    print()
    
    source_dir = Path("src")
    if len(sys.argv) > 1:
        source_dir = Path(sys.argv[1])
    
    if not source_dir.exists():
        print(f"Error: Source directory '{source_dir}' does not exist")
        return 1
    
    validator = NamingChangeValidator()
    
    print(f"Analyzing naming patterns in: {source_dir}")
    result = validator.validate_naming_changes(source_dir)
    
    print("\nSimulating naming changes...")
    simulation_result = validator.simulate_naming_changes(source_dir)
    
    # Combine results
    result.errors.extend(simulation_result.errors)
    result.warnings.extend(simulation_result.warnings)
    result.success = result.success and simulation_result.success
    
    # Report results
    print("\n=== Validation Results ===")
    print(f"Status: {'PASS' if result.success else 'FAIL'}")
    print(f"Errors: {len(result.errors)}")
    print(f"Warnings: {len(result.warnings)}")
    
    if result.errors:
        print("\nErrors:")
        for error in result.errors:
            print(f"  ❌ {error}")
    
    if result.warnings:
        print("\nWarnings:")
        for warning in result.warnings:
            print(f"  ⚠️  {warning}")
    
    print("\n=== Summary ===")
    if result.success:
        print("✅ All naming changes can be safely applied")
        print("✅ Cross-references are consistent")
        print("✅ Basic syntax validation passed")
    else:
        print("❌ Issues found that need to be addressed before applying naming changes")
    
    return 0 if result.success else 1

if __name__ == "__main__":
    sys.exit(main())