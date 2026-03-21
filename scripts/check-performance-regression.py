#!/usr/bin/env python3
"""
Performance Regression Detection Script

This script analyzes benchmark results and detects performance regressions
by comparing current results against baseline metrics.
"""

import json
import sys
import os
from typing import Dict, List, Optional, Tuple
from dataclasses import dataclass
from pathlib import Path

@dataclass
class BenchmarkResult:
    name: str
    real_time: float
    cpu_time: float
    time_unit: str
    iterations: int
    
@dataclass
class PerformanceThresholds:
    latency_increase_threshold: float = 0.10  # 10% increase
    memory_increase_threshold: float = 0.15   # 15% increase
    throughput_decrease_threshold: float = 0.10  # 10% decrease

class PerformanceAnalyzer:
    def __init__(self, thresholds: PerformanceThresholds = None):
        self.thresholds = thresholds or PerformanceThresholds()
        self.baseline_file = "performance-baseline.json"
    
    def load_benchmark_results(self, results_file: str) -> List[BenchmarkResult]:
        """Load benchmark results from JSON file."""
        try:
            with open(results_file, 'r') as f:
                data = json.load(f)
            
            results = []
            for benchmark in data.get('benchmarks', []):
                result = BenchmarkResult(
                    name=benchmark['name'],
                    real_time=benchmark['real_time'],
                    cpu_time=benchmark['cpu_time'],
                    time_unit=benchmark['time_unit'],
                    iterations=benchmark['iterations']
                )
                results.append(result)
            
            return results
        except Exception as e:
            print(f"Error loading benchmark results: {e}")
            return []
    
    def load_baseline(self) -> Dict[str, BenchmarkResult]:
        """Load baseline performance metrics."""
        if not os.path.exists(self.baseline_file):
            print(f"No baseline file found at {self.baseline_file}")
            return {}
        
        try:
            with open(self.baseline_file, 'r') as f:
                data = json.load(f)
            
            baseline = {}
            for name, metrics in data.items():
                baseline[name] = BenchmarkResult(
                    name=name,
                    real_time=metrics['real_time'],
                    cpu_time=metrics['cpu_time'],
                    time_unit=metrics['time_unit'],
                    iterations=metrics['iterations']
                )
            
            return baseline
        except Exception as e:
            print(f"Error loading baseline: {e}")
            return {}
    
    def save_baseline(self, results: List[BenchmarkResult]):
        """Save current results as new baseline."""
        baseline_data = {}
        for result in results:
            baseline_data[result.name] = {
                'real_time': result.real_time,
                'cpu_time': result.cpu_time,
                'time_unit': result.time_unit,
                'iterations': result.iterations
            }
        
        try:
            with open(self.baseline_file, 'w') as f:
                json.dump(baseline_data, f, indent=2)
            print(f"Baseline saved to {self.baseline_file}")
        except Exception as e:
            print(f"Error saving baseline: {e}")
    
    def analyze_regression(self, current: List[BenchmarkResult], 
                          baseline: Dict[str, BenchmarkResult]) -> Tuple[bool, List[str]]:
        """Analyze performance regression between current and baseline results."""
        regressions = []
        has_regression = False
        
        for result in current:
            if result.name not in baseline:
                print(f"New benchmark: {result.name}")
                continue
            
            baseline_result = baseline[result.name]
            
            # Calculate performance change
            real_time_change = (result.real_time - baseline_result.real_time) / baseline_result.real_time
            cpu_time_change = (result.cpu_time - baseline_result.cpu_time) / baseline_result.cpu_time
            
            # Check for regressions
            if real_time_change > self.thresholds.latency_increase_threshold:
                regression_msg = (f"REGRESSION: {result.name} real_time increased by "
                                f"{real_time_change:.1%} (threshold: {self.thresholds.latency_increase_threshold:.1%})")
                regressions.append(regression_msg)
                has_regression = True
            
            if cpu_time_change > self.thresholds.latency_increase_threshold:
                regression_msg = (f"REGRESSION: {result.name} cpu_time increased by "
                                f"{cpu_time_change:.1%} (threshold: {self.thresholds.latency_increase_threshold:.1%})")
                regressions.append(regression_msg)
                has_regression = True
            
            # Report improvements
            if real_time_change < -0.05:  # 5% improvement
                print(f"IMPROVEMENT: {result.name} real_time improved by {abs(real_time_change):.1%}")
            
            if cpu_time_change < -0.05:  # 5% improvement
                print(f"IMPROVEMENT: {result.name} cpu_time improved by {abs(cpu_time_change):.1%}")
        
        return has_regression, regressions
    
    def check_latency_requirements(self, results: List[BenchmarkResult]) -> bool:
        """Check if latency requirements are met."""
        latency_benchmarks = [r for r in results if 'latency' in r.name.lower()]
        
        for result in latency_benchmarks:
            # Convert to milliseconds if needed
            time_ms = result.real_time
            if result.time_unit == 'us':
                time_ms = result.real_time / 1000.0
            elif result.time_unit == 'ns':
                time_ms = result.real_time / 1000000.0
            
            # Check sub-millisecond requirement
            if time_ms >= 1.0:
                print(f"LATENCY VIOLATION: {result.name} = {time_ms:.3f}ms (should be < 1ms)")
                return False
        
        return True
    
    def generate_report(self, current: List[BenchmarkResult], 
                       baseline: Dict[str, BenchmarkResult]) -> str:
        """Generate performance analysis report."""
        report = []
        report.append("=== Performance Analysis Report ===")
        report.append(f"Analyzed {len(current)} benchmarks")
        report.append("")
        
        # Current results summary
        report.append("Current Results:")
        for result in current:
            time_unit = result.time_unit
            report.append(f"  {result.name}: {result.real_time:.3f} {time_unit}")
        
        report.append("")
        
        # Regression analysis
        if baseline:
            has_regression, regressions = self.analyze_regression(current, baseline)
            
            if has_regression:
                report.append("⚠️  PERFORMANCE REGRESSIONS DETECTED:")
                for regression in regressions:
                    report.append(f"  {regression}")
            else:
                report.append("✅ No performance regressions detected")
        else:
            report.append("ℹ️  No baseline available for comparison")
        
        report.append("")
        
        # Latency requirements check
        latency_ok = self.check_latency_requirements(current)
        if latency_ok:
            report.append("✅ Latency requirements met")
        else:
            report.append("❌ Latency requirements violated")
        
        return "\n".join(report)

def main():
    if len(sys.argv) < 2:
        print("Usage: python check-performance-regression.py <benchmark_results.json> [--save-baseline]")
        sys.exit(1)
    
    results_file = sys.argv[1]
    save_baseline = '--save-baseline' in sys.argv
    
    if not os.path.exists(results_file):
        print(f"Benchmark results file not found: {results_file}")
        sys.exit(1)
    
    analyzer = PerformanceAnalyzer()
    
    # Load current results
    current_results = analyzer.load_benchmark_results(results_file)
    if not current_results:
        print("No benchmark results found")
        sys.exit(1)
    
    # Load baseline
    baseline = analyzer.load_baseline()
    
    # Generate and print report
    report = analyzer.generate_report(current_results, baseline)
    print(report)
    
    # Check for regressions
    exit_code = 0
    if baseline:
        has_regression, regressions = analyzer.analyze_regression(current_results, baseline)
        if has_regression:
            print("\n❌ Build failed due to performance regression")
            exit_code = 1
    
    # Check latency requirements
    if not analyzer.check_latency_requirements(current_results):
        print("\n❌ Build failed due to latency requirement violation")
        exit_code = 1
    
    # Save baseline if requested
    if save_baseline:
        analyzer.save_baseline(current_results)
    
    sys.exit(exit_code)

if __name__ == "__main__":
    main()