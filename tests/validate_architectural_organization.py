#!/usr/bin/env python3
"""
Validation script for Task 12.3: Validate file organization matches architectural intent

This script verifies that the current file organization matches the target architecture
defined in the design document, checking:
1. Directory structure matches architectural layers
2. Files are placed in appropriate directories
3. Dependency flow follows hierarchy
4. Utility functions are properly grouped
"""

import os
import sys
from pathlib import Path
from typing import Dict, List, Set, Tuple

class ArchitecturalValidator:
    def __init__(self, project_root: str):
        self.project_root = Path(project_root)
        self.errors = []
        self.warnings = []
        
        # Expected architectural structure from design document
        self.expected_structure = {
            'src/core': ['world', 'entities', 'game_tick'],
            'src/network': ['connection', 'protocol', 'server'],
            'src/config': ['parser', 'validator', 'storage'],
            'src/spatial': ['grid', 'aoi'],
            'src/utils': ['math', 'common'],
            'include/agar_server': [],  # Public interfaces
            'tests/unit': ['config', 'core']  # Unit test structure
        }
        
        # Files that should be in specific locations (excluding test files)
        self.expected_file_locations = {
            # Core game logic (source files only)
            'entity_manager.cpp': 'src/core/entities',
            'entity_manager.hpp': 'src/core/entities',
            'entity.hpp': 'src/core/entities',
            'world_manager.cpp': 'src/core/world',
            'world_manager.hpp': 'src/core/world',
            'world_state.cpp': 'src/core/world',
            'world_state.hpp': 'src/core/world',
            'game_tick.cpp': 'src/core/game_tick',
            'game_tick.hpp': 'src/core/game_tick',
            'tick_scheduler.cpp': 'src/core/game_tick',
            'tick_scheduler.hpp': 'src/core/game_tick',
            'event_processor.cpp': 'src/core/game_tick',
            'event_processor.hpp': 'src/core/game_tick',
            'game_state_updater.cpp': 'src/core/game_tick',
            'game_state_updater.hpp': 'src/core/game_tick',
            
            # Network layer (source files only)
            'connection_manager.cpp': 'src/network/connection',
            'connection_manager.hpp': 'src/network/connection',
            'protocol_handler.cpp': 'src/network/protocol',
            'protocol_handler.hpp': 'src/network/protocol',
            'network_server.cpp': 'src/network/server',
            'network_server.hpp': 'src/network/server',
            'message_interface.hpp': 'src/network/protocol',
            
            # Configuration (source files only)
            'config_parser.cpp': 'src/config/parser',
            'config_parser.hpp': 'src/config/parser',
            'config_validator.cpp': 'src/config/validator',
            'config_validator.hpp': 'src/config/validator',
            'config_storage.cpp': 'src/config/storage',
            'config_storage.hpp': 'src/config/storage',
            
            # Spatial (source files only)
            'spatial_grid.hpp': 'src/spatial/grid',
            'aoi_manager.cpp': 'src/spatial/aoi',
            'aoi_manager.hpp': 'src/spatial/aoi',
            'spatial_manager.cpp': 'src/spatial',
            'spatial_manager.hpp': 'src/spatial',
            
            # Utils (source files only)
            'vec2.hpp': 'src/utils/math',
            'math.hpp': 'src/utils/math',
            'logger.hpp': 'src/utils/common',
            
            # Public interfaces
            'interfaces.hpp': 'include/agar_server',
            'di_container.hpp': 'include/agar_server',
            'result.hpp': 'include/agar_server',
            'data_types.hpp': 'include/agar_server'
        }

    def validate_directory_structure(self) -> bool:
        """Validate that the directory structure matches architectural layers"""
        print("Validating directory structure...")
        
        success = True
        for expected_dir, subdirs in self.expected_structure.items():
            dir_path = self.project_root / expected_dir
            
            if not dir_path.exists():
                self.errors.append(f"Missing expected directory: {expected_dir}")
                success = False
                continue
                
            if not dir_path.is_dir():
                self.errors.append(f"Expected directory but found file: {expected_dir}")
                success = False
                continue
                
            # Check expected subdirectories
            for subdir in subdirs:
                subdir_path = dir_path / subdir
                if not subdir_path.exists():
                    self.errors.append(f"Missing expected subdirectory: {expected_dir}/{subdir}")
                    success = False
                elif not subdir_path.is_dir():
                    self.errors.append(f"Expected subdirectory but found file: {expected_dir}/{subdir}")
                    success = False
        
        return success

    def validate_file_placement(self) -> bool:
        """Validate that files are placed in appropriate directories"""
        print("Validating file placement...")
        
        success = True
        
        # Find all source files (excluding tests)
        source_files = []
        for pattern in ['**/*.cpp', '**/*.hpp']:
            for file_path in self.project_root.glob(pattern):
                # Skip test files
                if 'tests' not in str(file_path):
                    source_files.append(file_path)
        
        # Check each expected file location
        for file_name, expected_location in self.expected_file_locations.items():
            found_files = []
            
            # Find files matching the exact name
            for source_file in source_files:
                if source_file.name == file_name:
                    found_files.append(source_file)
            
            if not found_files:
                self.warnings.append(f"File not found: {file_name}")
                continue
            
            # Check if files are in expected location
            expected_path = self.project_root / expected_location
            for found_file in found_files:
                if not str(found_file).startswith(str(expected_path)):
                    self.errors.append(
                        f"File {found_file.name} found in {found_file.parent} "
                        f"but expected in {expected_location}"
                    )
                    success = False
        
        return success

    def validate_dependency_flow(self) -> bool:
        """Validate that dependencies flow in one direction through hierarchy"""
        print("Validating dependency flow...")
        
        # Define architectural layers (higher number = higher level)
        layer_hierarchy = {
            'src/utils': 0,      # Lowest level - utilities
            'src/spatial': 1,    # Spatial operations
            'src/config': 1,     # Configuration (same level as spatial)
            'src/core': 2,       # Core game logic
            'src/network': 2,    # Network layer (same level as core)
            'server': 3          # Application layer (highest)
        }
        
        success = True
        
        # Check include statements in source files
        for cpp_file in self.project_root.glob('**/*.cpp'):
            if 'tests' in str(cpp_file):
                continue  # Skip test files
                
            try:
                with open(cpp_file, 'r', encoding='utf-8') as f:
                    content = f.read()
                
                # Find the layer of this file
                file_layer = None
                for layer_path, layer_level in layer_hierarchy.items():
                    if layer_path in str(cpp_file):
                        file_layer = layer_level
                        break
                
                if file_layer is None:
                    continue  # Skip files not in defined layers
                
                # Check includes
                for line in content.split('\n'):
                    line = line.strip()
                    if line.startswith('#include') and not line.startswith('#include <'):
                        # Extract included file path
                        include_path = line.split('"')[1] if '"' in line else None
                        if not include_path:
                            continue
                        
                        # Determine layer of included file
                        included_layer = None
                        for layer_path, layer_level in layer_hierarchy.items():
                            if layer_path in include_path:
                                included_layer = layer_level
                                break
                        
                        # Check if dependency violates hierarchy
                        if included_layer is not None and included_layer > file_layer:
                            self.errors.append(
                                f"Dependency violation in {cpp_file.name}: "
                                f"includes {include_path} (higher layer)"
                            )
                            success = False
                            
            except Exception as e:
                self.warnings.append(f"Could not analyze {cpp_file}: {e}")
        
        return success

    def validate_utility_grouping(self) -> bool:
        """Validate that utility functions are properly grouped by functional area"""
        print("Validating utility function grouping...")
        
        success = True
        utils_path = self.project_root / 'src/utils'
        
        if not utils_path.exists():
            self.errors.append("Utils directory not found")
            return False
        
        # Check math utilities
        math_path = utils_path / 'math'
        if math_path.exists():
            math_files = list(math_path.glob('*.hpp')) + list(math_path.glob('*.cpp'))
            for math_file in math_files:
                if 'math' not in math_file.name.lower() and 'vec' not in math_file.name.lower():
                    self.warnings.append(
                        f"Non-math file in math directory: {math_file.name}"
                    )
        
        # Check common utilities
        common_path = utils_path / 'common'
        if common_path.exists():
            common_files = list(common_path.glob('*.hpp')) + list(common_path.glob('*.cpp'))
            expected_common = ['logger', 'code_analyzer', 'refactoring_orchestrator']
            
            for common_file in common_files:
                if not any(expected in common_file.name.lower() for expected in expected_common):
                    self.warnings.append(
                        f"Unexpected file in common utilities: {common_file.name}"
                    )
        
        return success

    def run_validation(self) -> bool:
        """Run all validation checks"""
        print("=== Architectural Organization Validation ===")
        print(f"Project root: {self.project_root}")
        print()
        
        all_checks = [
            self.validate_directory_structure(),
            self.validate_file_placement(),
            self.validate_dependency_flow(),
            self.validate_utility_grouping()
        ]
        
        success = all(all_checks)
        
        print("\n=== Validation Results ===")
        
        if self.errors:
            print(f"\n❌ ERRORS ({len(self.errors)}):")
            for error in self.errors:
                print(f"  - {error}")
        
        if self.warnings:
            print(f"\n⚠️  WARNINGS ({len(self.warnings)}):")
            for warning in self.warnings:
                print(f"  - {warning}")
        
        if success and not self.errors:
            print("\n✅ All architectural organization checks passed!")
            print("File organization matches architectural intent.")
        else:
            print(f"\n❌ Validation failed with {len(self.errors)} errors")
        
        return success and len(self.errors) == 0

def main():
    """Main entry point"""
    project_root = os.getcwd()
    
    validator = ArchitecturalValidator(project_root)
    success = validator.run_validation()
    
    sys.exit(0 if success else 1)

if __name__ == "__main__":
    main()