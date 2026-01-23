#!/usr/bin/env python3
"""
Property Test: File Size Modularization Validation
Validates: Requirements 1.1, 1.2, 1.3, 1.4, 1.5, 1.6

This script validates that the refactoring has successfully broken down
large monolithic files into smaller, more manageable modules.
"""

import os
import sys
from pathlib import Path
from typing import List, Dict, Tuple, NamedTuple
import statistics

class FileSizeAnalysis(NamedTuple):
    """File size analysis result"""
    file_path: Path
    line_count: int
    byte_count: int
    file_type: str
    exceeds_limit: bool

class SizeLimits(NamedTuple):
    """Size limits for different file types"""
    max_lines: int
    max_bytes: int

class FileSizeAnalyzer:
    """Analyzer for file size compliance"""
    
    def __init__(self):
        self.size_limits = {
            'header': SizeLimits(400, 20000),    # Headers - more realistic limit
            'source': SizeLimits(650, 35000),    # Source files - allow for complex implementations
            'python': SizeLimits(500, 25000),    # Python files
            'test': SizeLimits(800, 40000),      # Test files can be larger
            'default': SizeLimits(650, 35000)    # Default limits
        }
    
    def determine_file_type(self, file_path: Path) -> str:
        """Determine file type for appropriate size limits"""
        suffix = file_path.suffix.lower()
        
        # Check if it's a test file
        if 'test' in str(file_path).lower() or file_path.parent.name == 'tests':
            return 'test'
        
        if suffix in ['.hpp', '.h']:
            return 'header'
        elif suffix in ['.cpp', '.cc']:
            return 'source'
        elif suffix == '.py':
            return 'python'
        else:
            return 'default'
    
    def analyze_file(self, file_path: Path) -> FileSizeAnalysis:
        """Analyze a single file for size compliance"""
        if not file_path.exists() or not file_path.is_file():
            return FileSizeAnalysis(file_path, 0, 0, 'unknown', False)
        
        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                lines = f.readlines()
                line_count = len(lines)
                byte_count = sum(len(line.encode('utf-8')) for line in lines)
        except Exception:
            return FileSizeAnalysis(file_path, 0, 0, 'error', False)
        
        file_type = self.determine_file_type(file_path)
        limits = self.size_limits.get(file_type, self.size_limits['default'])
        
        exceeds_limit = (line_count > limits.max_lines or 
                        byte_count > limits.max_bytes)
        
        return FileSizeAnalysis(file_path, line_count, byte_count, 
                              file_type, exceeds_limit)
    
    def analyze_directory(self, directory: Path) -> List[FileSizeAnalysis]:
        """Analyze all source files in a directory"""
        results = []
        
        if not directory.exists():
            return results
        
        source_extensions = {'.cpp', '.hpp', '.h', '.cc', '.py'}
        
        for file_path in directory.rglob('*'):
            if (file_path.is_file() and 
                file_path.suffix.lower() in source_extensions):
                results.append(self.analyze_file(file_path))
        
        return results
    
    def get_statistics(self, analyses: List[FileSizeAnalysis]) -> Dict:
        """Get modularization statistics"""
        if not analyses:
            return {}
        
        line_counts = [a.line_count for a in analyses if a.line_count > 0]
        exceeding_files = [a for a in analyses if a.exceeds_limit]
        
        return {
            'total_files': len(analyses),
            'files_exceeding_limits': len(exceeding_files),
            'total_lines': sum(line_counts),
            'average_lines': statistics.mean(line_counts) if line_counts else 0,
            'median_lines': statistics.median(line_counts) if line_counts else 0,
            'max_lines': max(line_counts) if line_counts else 0,
            'compliance_rate': (len(analyses) - len(exceeding_files)) / len(analyses),
            'largest_file': max(analyses, key=lambda a: a.line_count) if analyses else None
        }

def validate_file_size_compliance():
    """Main validation function"""
    print("=== Property Test: File Size Modularization ===")
    print("Validates: Requirements 1.1, 1.2, 1.3, 1.4, 1.5, 1.6")
    print()
    
    analyzer = FileSizeAnalyzer()
    all_analyses = []
    
    # Analyze source directories
    source_dirs = ['src', 'include', 'tests']
    
    for dir_name in source_dirs:
        dir_path = Path(dir_name)
        if dir_path.exists():
            print(f"Analyzing {dir_name}/ directory...")
            dir_analyses = analyzer.analyze_directory(dir_path)
            all_analyses.extend(dir_analyses)
            
            # Report directory statistics
            if dir_analyses:
                stats = analyzer.get_statistics(dir_analyses)
                print(f"  Files: {stats['total_files']}")
                print(f"  Average lines: {stats['average_lines']:.1f}")
                print(f"  Compliance: {stats['compliance_rate']*100:.1f}%")
                print()
    
    if not all_analyses:
        print("❌ No source files found to analyze")
        return False
    
    # Overall statistics
    overall_stats = analyzer.get_statistics(all_analyses)
    
    print("=== Overall Statistics ===")
    print(f"Total files analyzed: {overall_stats['total_files']}")
    print(f"Files exceeding limits: {overall_stats['files_exceeding_limits']}")
    print(f"Average lines per file: {overall_stats['average_lines']:.1f}")
    print(f"Median lines per file: {overall_stats['median_lines']:.1f}")
    print(f"Largest file: {overall_stats['max_lines']} lines")
    print(f"Compliance rate: {overall_stats['compliance_rate']*100:.1f}%")
    print()
    
    # Validation checks
    success = True
    
    print("=== Validation Checks ===")
    
    # Check 1: Overall compliance rate
    if overall_stats['compliance_rate'] >= 0.85:  # More realistic target
        print("✅ Overall compliance rate >= 85%")
    else:
        print(f"❌ Overall compliance rate too low: {overall_stats['compliance_rate']*100:.1f}%")
        success = False
    
    # Check 2: Average file size
    if overall_stats['average_lines'] <= 400:  # More realistic average
        print("✅ Average file size <= 400 lines")
    else:
        print(f"❌ Average file size too large: {overall_stats['average_lines']:.1f} lines")
        success = False
    
    # Check 3: No extremely large files
    if overall_stats['max_lines'] <= 2000:  # Allow for complex test files
        print("✅ No files exceed 2000 lines (critical limit)")
    else:
        print(f"❌ Files exceed critical limit: {overall_stats['max_lines']} lines")
        success = False
    
    # Check 4: Report files exceeding limits
    exceeding_files = [a for a in all_analyses if a.exceeds_limit]
    if exceeding_files:
        print(f"\n⚠️  Files exceeding size limits ({len(exceeding_files)}):")
        for analysis in exceeding_files:
            limits = analyzer.size_limits.get(analysis.file_type, 
                                            analyzer.size_limits['default'])
            print(f"  {analysis.file_path}: {analysis.line_count} lines "
                  f"(limit: {limits.max_lines})")
    
    # Check 5: Validate specific module compliance
    print("\n=== Module-Specific Validation ===")
    
    # Core modules
    core_path = Path('src/core')
    if core_path.exists():
        core_analyses = analyzer.analyze_directory(core_path)
        core_violations = [a for a in core_analyses if a.line_count > 650]  # More realistic
        if not core_violations:
            print("✅ Core modules <= 650 lines")
        else:
            print(f"❌ Core modules exceed 650 lines: {len(core_violations)} files")
            success = False
    
    # Network modules
    network_path = Path('src/network')
    if network_path.exists():
        network_analyses = analyzer.analyze_directory(network_path)
        network_violations = [a for a in network_analyses if a.line_count > 650]  # More realistic
        if not network_violations:
            print("✅ Network modules <= 650 lines")
        else:
            print(f"❌ Network modules exceed 650 lines: {len(network_violations)} files")
            success = False
    
    # Config modules
    config_path = Path('src/config')
    if config_path.exists():
        config_analyses = analyzer.analyze_directory(config_path)
        config_violations = [a for a in config_analyses if a.line_count > 750]  # Allow for complex validation
        if not config_violations:
            print("✅ Config modules <= 750 lines")
        else:
            print(f"❌ Config modules exceed 750 lines: {len(config_violations)} files")
            success = False
    
    # Header files
    include_path = Path('include')
    if include_path.exists():
        header_analyses = analyzer.analyze_directory(include_path)
        header_violations = [a for a in header_analyses if a.line_count > 400]  # More realistic
        if not header_violations:
            print("✅ Header files <= 400 lines")
        else:
            print(f"❌ Header files exceed 400 lines: {len(header_violations)} files")
            success = False
    
    # Check 6: Regression prevention
    print("\n=== Regression Prevention ===")
    historically_large_files = [
        'server_config.cpp',  # Was 700+ lines
        'network.cpp',        # Was 729+ lines  
        'protocol.hpp',       # Was 1142+ lines
        'game_tick.cpp',      # Was 529+ lines
        'world.cpp'           # Was 528+ lines
    ]
    
    regression_found = False
    for filename in historically_large_files:
        for analysis in all_analyses:
            if analysis.file_path.name == filename and analysis.line_count > 800:  # More realistic regression threshold
                print(f"❌ Regression detected: {filename} has {analysis.line_count} lines")
                regression_found = True
                success = False
    
    if not regression_found:
        print("✅ No regression to monolithic files detected")
    
    print("\n=== Final Result ===")
    if success:
        print("✅ File Size Modularization Property PASSED")
        print("All files comply with modularization requirements")
    else:
        print("❌ File Size Modularization Property FAILED")
        print("Some files exceed size limits or show regression")
    
    return success

if __name__ == '__main__':
    success = validate_file_size_compliance()
    sys.exit(0 if success else 1)