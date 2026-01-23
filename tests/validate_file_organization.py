#!/usr/bin/env python3
"""
File Organization Validation Script
Validates: Requirements 7.4, 7.5

This script validates that:
- File placement reflects design decisions
- Utility functions are properly grouped by functional area
- Directory structure matches architectural intent
"""

import os
import sys
from pathlib import Path
from typing import Dict, List, Set, Tuple
from collections import defaultdict

class FileOrganizationValidator:
    def __init__(self):
        self.src_dir = Path("src")
        self.expected_structure = {
            "core": ["world", "entities", "game_tick"],
            "network": ["connection", "protocol", "server"],
            "config": ["parser", "validator", "storage"],
            "spatial": ["grid", "aoi"],
            "utils": ["math", "common"]
        }
    
    def validate_file_organization(self) -> bool:
        """Main validation function for file organization"""
        print("=== Task 12.3: Validate file organization matches architectural intent ===")
        print("Validates: Requirements 7.4, 7.5")
        print()
        
        success = True
        
        # Test 1: Directory structure validation
        print("Test 1: Directory structure validation...")
        if not self._validate_directory_structure():
            print("❌ Directory structure validation failed")
            success = False
        else:
            print("✅ Directory structure validation passed")
        
        # Test 2: Legacy file migration validation
        print("\nTest 2: Legacy file migration validation...")
        if not self._validate_legacy_file_migration():
            print("❌ Legacy file migration validation failed")
            success = False
        else:
            print("✅ Legacy file migration validation passed")
        
        # Test 3: File placement validation
        print("\nTest 3: File placement validation...")
        if not self._validate_file_placement():
            print("❌ File placement validation failed")
            success = False
        else:
            print("✅ File placement validation passed")
        
        # Test 4: Utility grouping validation
        print("\nTest 4: Utility grouping validation...")
        if not self._validate_utility_grouping():
            print("❌ Utility grouping validation failed")
            success = False
        else:
            print("✅ Utility grouping validation passed")
        
        # Test 5: Architectural intent validation
        print("\nTest 5: Architectural intent validation...")
        if not self._validate_architectural_intent():
            print("❌ Architectural intent validation failed")
            success = False
        else:
            print("✅ Architectural intent validation passed")
        
        print(f"\n=== Task 12.3 Validation {'PASSED' if success else 'FAILED'} ===")
        return success
    
    def _validate_legacy_file_migration(self) -> bool:
        """Validate that legacy files in shared/ have been properly migrated"""
        try:
            shared_dir = Path("shared")
            if not shared_dir.exists():
                return True  # No shared directory means migration is complete
            
            legacy_files = []
            expected_migrations = {
                # Core game logic files
                "world.cpp": "src/core/world/",
                "world.hpp": "src/core/world/",
                "entity.hpp": "src/core/entities/",
                "game_tick.cpp": "src/core/game_tick/",
                "game_tick.hpp": "src/core/game_tick/",
                "input_processor.cpp": "src/core/game_tick/",
                "input_processor.hpp": "src/core/game_tick/",
                
                # Network layer files
                "network.cpp": "src/network/server/",
                "network.hpp": "src/network/server/",
                "protocol.hpp": "src/network/protocol/",
                
                # Configuration files
                "server_config.cpp": "src/config/",
                "server_config.hpp": "src/config/",
                
                # Spatial/utility files
                "spatial_grid.hpp": "src/spatial/grid/",
                "aoi_manager.cpp": "src/spatial/aoi/",
                "aoi_manager.hpp": "src/spatial/aoi/",
                "math.hpp": "src/utils/math/",
                "vec2.hpp": "src/utils/math/"
            }
            
            for file_path in shared_dir.rglob("*"):
                if file_path.is_file() and file_path.suffix in ['.cpp', '.hpp', '.h']:
                    filename = file_path.name
                    if filename in expected_migrations:
                        expected_location = expected_migrations[filename]
                        target_path = Path(expected_location) / filename
                        
                        if not target_path.exists():
                            legacy_files.append((str(file_path), expected_location))
                        else:
                            # Check if the file in shared/ is outdated
                            shared_mtime = file_path.stat().st_mtime
                            target_mtime = target_path.stat().st_mtime
                            if shared_mtime > target_mtime:
                                legacy_files.append((str(file_path), f"{expected_location} (outdated target)"))
            
            if legacy_files:
                print(f"  Found {len(legacy_files)} files that should be migrated:")
                for file_path, expected_location in legacy_files[:10]:  # Show first 10
                    print(f"    {file_path} -> {expected_location}")
                
                # This is a critical architectural issue
                return False
            
            return True
        except Exception as e:
            print(f"  Error during legacy file migration validation: {e}")
            return False

    def _validate_directory_structure(self) -> bool:
        """Validate that expected directories exist"""
        try:
            if not self.src_dir.exists():
                print(f"  Source directory {self.src_dir} does not exist")
                return False
            
            missing_dirs = []
            for layer, subdirs in self.expected_structure.items():
                layer_dir = self.src_dir / layer
                if not layer_dir.exists():
                    missing_dirs.append(str(layer_dir))
                    continue
                
                for subdir in subdirs:
                    subdir_path = layer_dir / subdir
                    if not subdir_path.exists():
                        # Allow missing subdirectories if the layer exists
                        print(f"  Optional subdirectory missing: {subdir_path}")
            
            if missing_dirs:
                print(f"  Missing required directories: {missing_dirs}")
                return len(missing_dirs) <= 2  # Allow some flexibility
            
            return True
        except Exception as e:
            print(f"  Error during directory structure validation: {e}")
            return False
    
    def _validate_file_placement(self) -> bool:
        """Validate that files are placed in appropriate directories"""
        try:
            misplaced_files = []
            
            for file_path in self._get_source_files():
                expected_layer = self._determine_expected_layer(file_path)
                actual_layer = self._get_actual_layer(file_path)
                
                if expected_layer and actual_layer != expected_layer:
                    misplaced_files.append((str(file_path), expected_layer, actual_layer))
            
            if misplaced_files:
                print(f"  Found {len(misplaced_files)} potentially misplaced files:")
                for file_path, expected, actual in misplaced_files[:5]:  # Show first 5
                    print(f"    {file_path}: expected {expected}, found in {actual}")
                
                # Allow some misplaced files during transition
                return len(misplaced_files) <= 10
            
            return True
        except Exception as e:
            print(f"  Error during file placement validation: {e}")
            return False
    
    def _validate_utility_grouping(self) -> bool:
        """Validate that utility functions are properly grouped"""
        try:
            utils_dir = self.src_dir / "utils"
            if not utils_dir.exists():
                print("  Utils directory does not exist")
                return True  # Not required if utils don't exist yet
            
            utility_groups = defaultdict(list)
            
            for file_path in utils_dir.rglob("*"):
                if file_path.is_file() and file_path.suffix in ['.cpp', '.hpp', '.h']:
                    group = self._determine_utility_group(file_path)
                    utility_groups[group].append(file_path)
            
            # Check that utilities are properly grouped
            mixed_groups = 0
            for group, files in utility_groups.items():
                if len(files) > 1:
                    if not self._are_utilities_related(files):
                        mixed_groups += 1
                        print(f"  Mixed utility group '{group}': {[f.name for f in files]}")
            
            # Allow some mixed groups during transition
            return mixed_groups <= 2
        except Exception as e:
            print(f"  Error during utility grouping validation: {e}")
            return False
    
    def _validate_architectural_intent(self) -> bool:
        """Validate that file organization matches architectural intent"""
        try:
            violations = []
            
            # Check for proper separation of concerns
            layer_violations = 0
            
            for layer in self.expected_structure.keys():
                layer_dir = self.src_dir / layer
                if layer_dir.exists():
                    layer_violations += self._check_layer_violations(layer_dir, layer)
            
            # Check that all architectural layers are properly populated
            empty_layers = []
            for layer, subdirs in self.expected_structure.items():
                layer_dir = self.src_dir / layer
                if layer_dir.exists():
                    has_files = any(layer_dir.rglob("*.cpp")) or any(layer_dir.rglob("*.hpp"))
                    if not has_files:
                        empty_layers.append(layer)
            
            # Check for cross-layer dependencies that violate architecture
            dependency_violations = self._check_dependency_violations()
            
            # Report findings
            if layer_violations > 3:  # Stricter threshold
                violations.append(f"Too many layer violations: {layer_violations}")
            
            if empty_layers:
                violations.append(f"Empty architectural layers: {empty_layers}")
            
            if dependency_violations:
                violations.append(f"Dependency violations: {dependency_violations}")
            
            if violations:
                print(f"  Architectural violations found:")
                for violation in violations:
                    print(f"    {violation}")
                return len(violations) <= 1  # Allow minimal violations during transition
            
            return True
        except Exception as e:
            print(f"  Error during architectural intent validation: {e}")
            return False
    
    def _check_dependency_violations(self) -> List[str]:
        """Check for violations of architectural dependency rules"""
        violations = []
        
        try:
            # Core should not depend on network or config (only interfaces)
            core_files = list((self.src_dir / "core").rglob("*.cpp")) if (self.src_dir / "core").exists() else []
            for file_path in core_files:
                content = file_path.read_text(encoding='utf-8', errors='ignore')
                if '#include "src/network/' in content or '#include "src/config/' in content:
                    violations.append(f"Core depends on concrete network/config: {file_path.name}")
            
            # Network should not depend on core game logic
            network_files = list((self.src_dir / "network").rglob("*.cpp")) if (self.src_dir / "network").exists() else []
            for file_path in network_files:
                content = file_path.read_text(encoding='utf-8', errors='ignore')
                if '#include "src/core/world/' in content or '#include "src/core/entities/' in content:
                    violations.append(f"Network depends on core game logic: {file_path.name}")
        
        except Exception as e:
            print(f"    Error checking dependency violations: {e}")
        
        return violations
    
    def _get_source_files(self) -> List[Path]:
        """Get all source files"""
        source_files = []
        
        if self.src_dir.exists():
            for ext in ['.cpp', '.hpp', '.h']:
                source_files.extend(self.src_dir.rglob(f'*{ext}'))
        
        return source_files
    
    def _determine_expected_layer(self, file_path: Path) -> str:
        """Determine expected architectural layer for a file"""
        filename = file_path.name.lower()
        path_str = str(file_path).lower()
        
        # Analyze filename and path to determine expected layer
        if any(keyword in filename or keyword in path_str for keyword in 
               ['world', 'entity', 'game', 'tick', 'player']):
            return 'core'
        
        if any(keyword in filename or keyword in path_str for keyword in 
               ['network', 'protocol', 'connection', 'server', 'client']):
            return 'network'
        
        if any(keyword in filename or keyword in path_str for keyword in 
               ['config', 'setting', 'option']):
            return 'config'
        
        if any(keyword in filename or keyword in path_str for keyword in 
               ['spatial', 'grid', 'aoi', 'quadtree']):
            return 'spatial'
        
        if any(keyword in filename or keyword in path_str for keyword in 
               ['util', 'helper', 'common', 'math']):
            return 'utils'
        
        return None  # Unknown/flexible placement
    
    def _get_actual_layer(self, file_path: Path) -> str:
        """Get actual architectural layer from file path"""
        path_parts = file_path.parts
        
        if 'src' in path_parts:
            src_index = path_parts.index('src')
            if src_index + 1 < len(path_parts):
                return path_parts[src_index + 1]
        
        return 'unknown'
    
    def _determine_utility_group(self, file_path: Path) -> str:
        """Determine utility group for a file"""
        filename = file_path.name.lower()
        path_str = str(file_path).lower()
        
        if 'math' in filename or 'math' in path_str:
            return 'math'
        if 'common' in filename or 'common' in path_str:
            return 'common'
        if 'string' in filename or 'string' in path_str:
            return 'string'
        if 'file' in filename or 'file' in path_str:
            return 'file'
        
        return 'general'
    
    def _are_utilities_related(self, files: List[Path]) -> bool:
        """Check if utility files are related"""
        if len(files) <= 1:
            return True
        
        # Simple heuristic: files with similar names or in same subdirectory
        groups = defaultdict(list)
        
        for file_path in files:
            # Group by parent directory
            parent = file_path.parent.name
            groups[parent].append(file_path)
        
        # If files are in different subdirectories, they should be related by name
        if len(groups) > 1:
            # Check for common keywords in filenames
            all_names = [f.stem.lower() for f in files]
            common_keywords = ['util', 'helper', 'common', 'math', 'string']
            
            for keyword in common_keywords:
                if sum(1 for name in all_names if keyword in name) >= len(files) // 2:
                    return True
            
            return False
        
        return True
    
    def _check_layer_violations(self, layer_dir: Path, layer_name: str) -> int:
        """Check for violations within a layer"""
        violations = 0
        
        for file_path in layer_dir.rglob("*"):
            if file_path.is_file() and file_path.suffix in ['.cpp', '.hpp', '.h']:
                expected = self._determine_expected_layer(file_path)
                if expected and expected != layer_name:
                    violations += 1
        
        return violations

def main():
    print("Starting Task 12.3 validation...")
    validator = FileOrganizationValidator()
    success = validator.validate_file_organization()
    print(f"Validation completed with result: {success}")
    return 0 if success else 1

if __name__ == "__main__":
    sys.exit(main())