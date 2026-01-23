#!/usr/bin/env python3
"""
Legacy File Cleanup Script
Removes duplicate and legacy files after successful refactoring

This script safely removes files that are no longer needed:
- Duplicate implementations (game_tick.cpp vs game_tick_refactored.cpp)
- Legacy test files that reference old paths
- Temporary files created during refactoring
"""

import os
import sys
from pathlib import Path
from typing import List, Tuple

class LegacyFileCleanup:
    def __init__(self, project_root: str = "."):
        self.project_root = Path(project_root)
        self.files_to_remove = []
        self.files_to_keep = []
        self.backup_created = False
        
    def identify_legacy_files(self) -> List[Tuple[str, str]]:
        """Identify files that can be safely removed"""
        legacy_files = []
        
        # 1. Duplicate game_tick implementations
        game_tick_original = self.project_root / "src/core/game_tick/game_tick.cpp"
        game_tick_refactored = self.project_root / "src/core/game_tick/game_tick_refactored.cpp"
        
        if game_tick_original.exists() and game_tick_refactored.exists():
            # Keep the refactored version, remove the original
            legacy_files.append((str(game_tick_original), "Duplicate: replaced by game_tick_refactored.cpp"))
            legacy_files.append((str(game_tick_original.with_suffix('.hpp')), "Duplicate: replaced by game_tick_refactored.hpp"))
        
        # 2. Test files that reference shared/ directory (legacy paths)
        test_files_with_shared_refs = [
            "tests/test_integration.cpp",
            "tests/test_game_tick.cpp"
        ]
        
        for test_file in test_files_with_shared_refs:
            test_path = self.project_root / test_file
            if test_path.exists():
                try:
                    content = test_path.read_text(encoding='utf-8')
                    if '../shared/' in content:
                        legacy_files.append((str(test_path), "Contains legacy shared/ references"))
                except Exception:
                    pass
        
        # 3. Temporary/backup files
        temp_patterns = [
            "**/*_backup.*",
            "**/*_old.*",
            "**/*_temp.*",
            "**/*.bak",
            "**/*~"
        ]
        
        for pattern in temp_patterns:
            for temp_file in self.project_root.glob(pattern):
                if temp_file.is_file():
                    legacy_files.append((str(temp_file), f"Temporary file: {pattern}"))
        
        # 4. Empty .gitkeep files in populated directories
        for gitkeep in self.project_root.glob("**/.gitkeep"):
            parent_dir = gitkeep.parent
            other_files = [f for f in parent_dir.iterdir() if f.name != '.gitkeep']
            if other_files:
                legacy_files.append((str(gitkeep), "Directory no longer empty"))
        
        # 5. Legacy main.cpp and server files that reference shared/
        server_files = [
            "server/main.cpp"
        ]
        
        for server_file in server_files:
            server_path = self.project_root / server_file
            if server_path.exists():
                try:
                    content = server_path.read_text(encoding='utf-8')
                    if '../shared/' in content:
                        legacy_files.append((str(server_path), "Contains legacy shared/ references"))
                except Exception:
                    pass
        
        # 6. Root-level test files
        root_test_files = [
            "test_collision_simple.cpp",
            "debug_validation.py"
        ]
        
        for test_file in root_test_files:
            test_path = self.project_root / test_file
            if test_path.exists():
                legacy_files.append((str(test_path), "Root-level test file (should be in tests/)"))
        
        return legacy_files
    
    def analyze_dependencies(self, file_path: str) -> List[str]:
        """Analyze if a file is referenced by other files"""
        dependencies = []
        file_name = Path(file_path).name
        
        # Search for references in all source files
        for source_file in self.project_root.glob("**/*.cpp"):
            if source_file == Path(file_path):
                continue
            try:
                content = source_file.read_text(encoding='utf-8')
                if file_name in content or str(Path(file_path).stem) in content:
                    dependencies.append(str(source_file))
            except Exception:
                pass
        
        for header_file in self.project_root.glob("**/*.hpp"):
            if header_file == Path(file_path):
                continue
            try:
                content = header_file.read_text(encoding='utf-8')
                if file_name in content or str(Path(file_path).stem) in content:
                    dependencies.append(str(header_file))
            except Exception:
                pass
        
        return dependencies
    
    def create_backup(self) -> bool:
        """Create backup of files before deletion"""
        backup_dir = self.project_root / "backup_legacy_files"
        backup_dir.mkdir(exist_ok=True)
        
        print(f"Creating backup in {backup_dir}...")
        
        for file_path, reason in self.files_to_remove:
            try:
                source = Path(file_path)
                if source.exists():
                    # Create relative path structure in backup
                    rel_path = source.relative_to(self.project_root)
                    backup_path = backup_dir / rel_path
                    backup_path.parent.mkdir(parents=True, exist_ok=True)
                    
                    # Copy file to backup
                    import shutil
                    shutil.copy2(source, backup_path)
                    print(f"  Backed up: {rel_path}")
            except Exception as e:
                print(f"  Error backing up {file_path}: {e}")
                return False
        
        self.backup_created = True
        return True
    
    def cleanup_legacy_files(self, dry_run: bool = True) -> bool:
        """Remove legacy files (with optional dry run)"""
        print("=== Legacy File Cleanup ===")
        print(f"Project root: {self.project_root}")
        print(f"Mode: {'DRY RUN' if dry_run else 'ACTUAL CLEANUP'}")
        print()
        
        # Identify legacy files
        legacy_files = self.identify_legacy_files()
        
        if not legacy_files:
            print("✅ No legacy files found - cleanup not needed")
            return True
        
        print(f"Found {len(legacy_files)} potential legacy files:")
        
        # Analyze each file
        safe_to_remove = []
        requires_review = []
        
        for file_path, reason in legacy_files:
            dependencies = self.analyze_dependencies(file_path)
            
            print(f"\n📁 {file_path}")
            print(f"   Reason: {reason}")
            
            if dependencies:
                print(f"   ⚠️  Referenced by {len(dependencies)} files:")
                for dep in dependencies[:3]:  # Show first 3 dependencies
                    print(f"      - {dep}")
                if len(dependencies) > 3:
                    print(f"      ... and {len(dependencies) - 3} more")
                requires_review.append((file_path, reason, dependencies))
            else:
                print(f"   ✅ No dependencies found - safe to remove")
                safe_to_remove.append((file_path, reason))
        
        self.files_to_remove = safe_to_remove
        
        print(f"\n=== Cleanup Summary ===")
        print(f"Safe to remove: {len(safe_to_remove)} files")
        print(f"Requires review: {len(requires_review)} files")
        
        if requires_review:
            print(f"\n⚠️  Files requiring manual review:")
            for file_path, reason, deps in requires_review:
                print(f"  - {file_path}: {reason}")
        
        if not safe_to_remove:
            print("✅ No files can be safely auto-removed")
            return True
        
        if not dry_run:
            # Create backup first
            if not self.create_backup():
                print("❌ Backup creation failed - aborting cleanup")
                return False
            
            # Remove safe files
            removed_count = 0
            for file_path, reason in safe_to_remove:
                try:
                    file_obj = Path(file_path)
                    if file_obj.exists():
                        file_obj.unlink()
                        print(f"  ✅ Removed: {file_path}")
                        removed_count += 1
                except Exception as e:
                    print(f"  ❌ Error removing {file_path}: {e}")
            
            print(f"\n✅ Cleanup completed: {removed_count} files removed")
            if self.backup_created:
                print(f"📦 Backup created in: backup_legacy_files/")
        
        return True

def main():
    """Main entry point"""
    import argparse
    
    parser = argparse.ArgumentParser(description="Clean up legacy files after refactoring")
    parser.add_argument("--execute", action="store_true", 
                       help="Actually remove files (default is dry run)")
    parser.add_argument("--project-root", default=".", 
                       help="Project root directory (default: current directory)")
    
    args = parser.parse_args()
    
    cleanup = LegacyFileCleanup(args.project_root)
    success = cleanup.cleanup_legacy_files(dry_run=not args.execute)
    
    return 0 if success else 1

if __name__ == "__main__":
    sys.exit(main())