#!/usr/bin/env python3
"""
Comprehensive architectural compliance validation for Task 12.3

This script performs detailed validation against Requirements 7.4 and 7.5:
- Verify file placement reflects design decisions
- Check that utility functions are properly grouped
- Validate architectural layer separation
"""

import os
import sys
from pathlib import Path
from typing import Dict, List, Set

class ArchitecturalComplianceValidator:
    def __init__(self, project_root: str):
        self.project_root = Path(project_root)
        self.errors = []
        self.warnings = []
        self.success_count = 0
        self.total_checks = 0

    def check_core_layer_organization(self) -> bool:
        """Validate core layer follows game domain organization"""
        print("Checking core layer organization...")
        self.total_checks += 1
        
        core_path = self.project_root / 'src/core'
        if not core_path.exists():
            self.errors.append("Core layer directory missing")
            return False
        
        # Check game domain separation
        expected_domains = ['world', 'entities', 'game_tick']
        for domain in expected_domains:
            domain_path = core_path / domain
            if not domain_path.exists():
                self.errors.append(f"Missing core domain: {domain}")
                return False
            
            # Check domain has appropriate files
            domain_files = list(domain_path.glob('*.cpp')) + list(domain_path.glob('*.hpp'))
            if not domain_files:
                self.warnings.append(f"Core domain {domain} has no implementation files")
        
        self.success_count += 1
        return True

    def check_network_layer_organization(self) -> bool:
        """Validate network layer follows networking concerns"""
        print("Checking network layer organization...")
        self.total_checks += 1
        
        network_path = self.project_root / 'src/network'
        if not network_path.exists():
            self.errors.append("Network layer directory missing")
            return False
        
        # Check networking concern separation
        expected_concerns = ['connection', 'protocol', 'server']
        for concern in expected_concerns:
            concern_path = network_path / concern
            if not concern_path.exists():
                self.errors.append(f"Missing network concern: {concern}")
                return False
        
        # Validate protocol organization
        protocol_path = network_path / 'protocol'
        protocol_files = list(protocol_path.glob('*.hpp'))
        
        # Should have separate protocol files by functional area
        expected_protocols = ['authentication', 'game_state', 'messaging']
        for protocol_type in expected_protocols:
            found = any(protocol_type in f.name for f in protocol_files)
            if not found:
                self.warnings.append(f"No {protocol_type} protocol file found")
        
        self.success_count += 1
        return True

    def check_config_layer_organization(self) -> bool:
        """Validate configuration layer follows separation of concerns"""
        print("Checking configuration layer organization...")
        self.total_checks += 1
        
        config_path = self.project_root / 'src/config'
        if not config_path.exists():
            self.errors.append("Configuration layer directory missing")
            return False
        
        # Check configuration concern separation
        expected_concerns = ['parser', 'validator', 'storage']
        for concern in expected_concerns:
            concern_path = config_path / concern
            if not concern_path.exists():
                self.errors.append(f"Missing config concern: {concern}")
                return False
            
            # Each concern should have implementation
            impl_files = list(concern_path.glob('*.cpp'))
            if not impl_files:
                self.warnings.append(f"Config concern {concern} has no implementation")
        
        self.success_count += 1
        return True

    def check_utility_functional_grouping(self) -> bool:
        """Validate utilities are grouped by functional area (Requirement 7.5)"""
        print("Checking utility functional grouping...")
        self.total_checks += 1
        
        utils_path = self.project_root / 'src/utils'
        if not utils_path.exists():
            self.errors.append("Utils directory missing")
            return False
        
        # Check functional grouping
        expected_groups = {
            'math': ['vec2', 'math'],
            'common': ['logger', 'code_analyzer', 'refactoring_orchestrator']
        }
        
        for group, expected_files in expected_groups.items():
            group_path = utils_path / group
            if not group_path.exists():
                self.errors.append(f"Missing utility group: {group}")
                continue
            
            group_files = list(group_path.glob('*.hpp')) + list(group_path.glob('*.cpp'))
            
            # Check expected files are present
            for expected_file in expected_files:
                found = any(expected_file in f.name for f in group_files)
                if not found:
                    self.warnings.append(f"Expected utility file {expected_file} not found in {group}")
            
            # Check no unrelated files
            for group_file in group_files:
                if group_file.name.startswith('.'):
                    continue  # Skip .gitkeep files
                
                is_related = any(expected in group_file.name for expected in expected_files)
                if not is_related:
                    self.warnings.append(f"Potentially misplaced file {group_file.name} in {group}")
        
        self.success_count += 1
        return True

    def check_interface_organization(self) -> bool:
        """Validate public interfaces are properly organized"""
        print("Checking public interface organization...")
        self.total_checks += 1
        
        include_path = self.project_root / 'include/agar_server'
        if not include_path.exists():
            self.errors.append("Public interface directory missing")
            return False
        
        # Check essential interfaces are present
        essential_interfaces = [
            'interfaces.hpp',    # Core interfaces
            'di_container.hpp',  # Dependency injection
            'result.hpp',        # Error handling
            'data_types.hpp'     # Common types
        ]
        
        for interface in essential_interfaces:
            interface_path = include_path / interface
            if not interface_path.exists():
                self.errors.append(f"Missing essential interface: {interface}")
                return False
        
        # Check no implementation details in public headers
        for header_file in include_path.glob('*.hpp'):
            try:
                with open(header_file, 'r', encoding='utf-8') as f:
                    content = f.read()
                
                # Look for implementation details that shouldn't be in public headers
                if 'private:' in content and 'class' in content:
                    # This is acceptable for class definitions
                    pass
                elif '{' in content and '}' in content and 'inline' not in content:
                    # Check for function implementations
                    lines = content.split('\n')
                    in_function = False
                    for line in lines:
                        line = line.strip()
                        if line.endswith('{') and not line.startswith('//'):
                            if not any(keyword in line for keyword in ['class', 'struct', 'namespace', 'enum']):
                                self.warnings.append(f"Possible implementation in header: {header_file.name}")
                                break
                                
            except Exception as e:
                self.warnings.append(f"Could not analyze header {header_file.name}: {e}")
        
        self.success_count += 1
        return True

    def check_test_organization(self) -> bool:
        """Validate test organization matches source structure"""
        print("Checking test organization...")
        self.total_checks += 1
        
        tests_path = self.project_root / 'tests'
        if not tests_path.exists():
            self.errors.append("Tests directory missing")
            return False
        
        # Check unit test structure mirrors source
        unit_tests_path = tests_path / 'unit'
        if unit_tests_path.exists():
            # Should have unit tests for major components
            expected_unit_dirs = ['config', 'core']
            for unit_dir in expected_unit_dirs:
                unit_dir_path = unit_tests_path / unit_dir
                if not unit_dir_path.exists():
                    self.warnings.append(f"Missing unit test directory: {unit_dir}")
        
        # Check property tests are present
        property_tests = list(tests_path.glob('property_test_*.cpp'))
        if len(property_tests) < 5:  # Should have multiple property tests
            self.warnings.append(f"Only {len(property_tests)} property tests found, expected more")
        
        self.success_count += 1
        return True

    def check_dependency_direction(self) -> bool:
        """Validate dependencies flow in correct direction"""
        print("Checking dependency direction...")
        self.total_checks += 1
        
        # Define layer hierarchy (lower numbers are lower level)
        layers = {
            'utils': 0,
            'spatial': 1,
            'config': 1,
            'core': 2,
            'network': 2
        }
        
        violations = []
        
        # Check source files for include violations
        for layer_name, layer_level in layers.items():
            layer_path = self.project_root / f'src/{layer_name}'
            if not layer_path.exists():
                continue
            
            for cpp_file in layer_path.glob('**/*.cpp'):
                try:
                    with open(cpp_file, 'r', encoding='utf-8') as f:
                        content = f.read()
                    
                    for line in content.split('\n'):
                        line = line.strip()
                        if line.startswith('#include "') or line.startswith('#include "../'):
                            # Extract included path
                            include_path = line.split('"')[1]
                            
                            # Check if including from higher layer
                            for other_layer, other_level in layers.items():
                                if other_layer in include_path and other_level > layer_level:
                                    violations.append(
                                        f"{cpp_file.name} (layer {layer_level}) includes "
                                        f"{include_path} (layer {other_level})"
                                    )
                                    
                except Exception as e:
                    self.warnings.append(f"Could not analyze {cpp_file}: {e}")
        
        if violations:
            for violation in violations:
                self.errors.append(f"Dependency violation: {violation}")
            return False
        
        self.success_count += 1
        return True

    def run_validation(self) -> bool:
        """Run all architectural compliance checks"""
        print("=== Architectural Compliance Validation ===")
        print(f"Project root: {self.project_root}")
        print()
        
        checks = [
            self.check_core_layer_organization,
            self.check_network_layer_organization,
            self.check_config_layer_organization,
            self.check_utility_functional_grouping,
            self.check_interface_organization,
            self.check_test_organization,
            self.check_dependency_direction
        ]
        
        for check in checks:
            try:
                check()
            except Exception as e:
                self.errors.append(f"Check failed with exception: {e}")
        
        print(f"\n=== Validation Results ===")
        print(f"Completed: {self.success_count}/{self.total_checks} checks")
        
        if self.errors:
            print(f"\n❌ ERRORS ({len(self.errors)}):")
            for error in self.errors:
                print(f"  - {error}")
        
        if self.warnings:
            print(f"\n⚠️  WARNINGS ({len(self.warnings)}):")
            for warning in self.warnings:
                print(f"  - {warning}")
        
        success = len(self.errors) == 0 and self.success_count == self.total_checks
        
        if success:
            print("\n✅ All architectural compliance checks passed!")
            print("File placement reflects design decisions and utilities are properly grouped.")
        else:
            print(f"\n❌ Validation failed")
        
        return success

def main():
    """Main entry point"""
    project_root = os.getcwd()
    
    validator = ArchitecturalComplianceValidator(project_root)
    success = validator.run_validation()
    
    sys.exit(0 if success else 1)

if __name__ == "__main__":
    main()