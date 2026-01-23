#!/usr/bin/env python3
"""
Legacy File Migration Script
Migrates files from shared/ to proper architectural locations

This script implements the file organization requirements:
- Requirements 7.4: File placement reflects design decisions
- Requirements 7.5: Utility functions are properly grouped
"""

import os
import shutil
from pathlib import Path
from typing import Dict, List

class LegacyFileMigrator:
    def __init__(self):
        self.shared_dir = Path("shared")
        self.migration_map = {
            # Core game logic files
            "world.cpp": "src/core/world/world.cpp",
            "world.hpp": "src/core/world/world.hpp", 
            "entity.hpp": "src/core/entities/entity.hpp",
            "game_tick.cpp": "src/core/game_tick/game_tick.cpp",
            "game_tick.hpp": "src/core/game_tick/game_tick.hpp",
            "input_processor.cpp": "src/core/game_tick/input_processor.cpp",
            "input_processor.hpp": "src/core/game_tick/input_processor.hpp",
            
            # Network layer files
            "network.cpp": "src/network/server/network.cpp",
            "network.hpp": "src/network/server/network.hpp",
            "protocol.hpp": "src/network/protocol/protocol.hpp",
            
            # Configuration files
            "server_config.cpp": "src/config/server_config.cpp",
            "server_config.hpp": "src/config/server_config.hpp",
            
            # Spatial files
            "spatial_grid.hpp": "src/spatial/grid/spatial_grid.hpp",
            "aoi_manager.cpp": "src/spatial/aoi/aoi_manager.cpp",
            "aoi_manager.hpp": "src/spatial/aoi/aoi_manager.hpp",
            
            # Utility files
            "math.hpp": "src/utils/math/math.hpp",
            "vec2.hpp": "src/utils/math/vec2.hpp"
        }
    
    def migrate_files(self) -> bool:
        """Migrate legacy files to proper architectural locations"""
        print("=== Migrating Legacy Files to Architectural Locations ===")
        print("Implements: Requirements 7.4, 7.5")
        print()
        
        if not self.shared_dir.exists():
            print("No shared/ directory found - migration already complete")
            return True
        
        migrated_files = []
        skipped_files = []
        
        for source_name, target_path in self.migration_map.items():
            source_path = self.shared_dir / source_name
            target_path_obj = Path(target_path)
            
            if source_path.exists():
                if target_path_obj.exists():
                    # Check if source is newer or different
                    if self._should_migrate(source_path, target_path_obj):
                        self._migrate_file(source_path, target_path_obj)
                        migrated_files.append((source_name, target_path))
                    else:
                        skipped_files.append((source_name, "target exists and is current"))
                else:
                    # Create target directory if needed
                    target_path_obj.parent.mkdir(parents=True, exist_ok=True)
                    self._migrate_file(source_path, target_path_obj)
                    migrated_files.append((source_name, target_path))
            else:
                skipped_files.append((source_name, "source not found"))
        
        # Report results
        if migrated_files:
            print(f"Successfully migrated {len(migrated_files)} files:")
            for source, target in migrated_files:
                print(f"  {source} -> {target}")
        
        if skipped_files:
            print(f"\nSkipped {len(skipped_files)} files:")
            for source, reason in skipped_files:
                print(f"  {source}: {reason}")
        
        print(f"\nMigration completed: {len(migrated_files)} files moved")
        return True
    
    def _should_migrate(self, source_path: Path, target_path: Path) -> bool:
        """Check if source file should overwrite target"""
        try:
            source_mtime = source_path.stat().st_mtime
            target_mtime = target_path.stat().st_mtime
            
            # Migrate if source is newer
            if source_mtime > target_mtime:
                return True
            
            # Check if files are different
            source_content = source_path.read_text(encoding='utf-8', errors='ignore')
            target_content = target_path.read_text(encoding='utf-8', errors='ignore')
            
            return source_content != target_content
        except Exception:
            return False
    
    def _migrate_file(self, source_path: Path, target_path: Path):
        """Migrate a single file"""
        try:
            # Copy file to target location
            shutil.copy2(source_path, target_path)
            print(f"  Migrated: {source_path.name} -> {target_path}")
            
            # Remove source file after successful copy
            source_path.unlink()
            
        except Exception as e:
            print(f"  Error migrating {source_path.name}: {e}")

def main():
    print("Starting legacy file migration...")
    migrator = LegacyFileMigrator()
    success = migrator.migrate_files()
    print(f"Migration completed with result: {success}")
    return 0 if success else 1

if __name__ == "__main__":
    import sys
    sys.exit(main())