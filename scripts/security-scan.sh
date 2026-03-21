#!/bin/bash
# Security scanning script for local development and CI/CD
set -euo pipefail

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Configuration
BUILD_DIR="build-security"
RESULTS_DIR="security-results"
TIMESTAMP=$(date +%Y%m%d_%H%M%S)

echo -e "${GREEN}=== Agar-lite Security Scanner ===${NC}"
echo "Timestamp: $(date)"
echo "Build directory: $BUILD_DIR"
echo "Results directory: $RESULTS_DIR"
echo

# Create directories
mkdir -p "$BUILD_DIR" "$RESULTS_DIR"

# Function to check if command exists
command_exists() {
    command -v "$1" >/dev/null 2>&1
}

# Function to run security scan
run_scan() {
    local tool="$1"
    local description="$2"
    local command="$3"
    
    echo -e "${YELLOW}Running $description...${NC}"
    
    if command_exists "$tool"; then
        if eval "$command"; then
            echo -e "${GREEN}✓ $description completed${NC}"
        else
            echo -e "${RED}✗ $description failed${NC}"
            return 1
        fi
    else
        echo -e "${YELLOW}⚠ $tool not found, skipping $description${NC}"
    fi
    echo
}

# Configure build for analysis
echo -e "${YELLOW}Configuring build for security analysis...${NC}"
cd "$BUILD_DIR"
cmake -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
      -DBUILD_TESTS=ON \
      -DCMAKE_CXX_FLAGS="-g -O0 -fno-omit-frame-pointer" \
      .. || {
    echo -e "${RED}✗ CMake configuration failed${NC}"
    exit 1
}

# Build project
echo -e "${YELLOW}Building project...${NC}"
make -j$(nproc) || {
    echo -e "${YELLOW}⚠ Build completed with warnings/errors${NC}"
}
cd ..

# Static Analysis with Clang Static Analyzer
run_scan "scan-build" "Clang Static Analyzer" \
    "cd $BUILD_DIR && scan-build --status-bugs -o ../$RESULTS_DIR/clang-analyzer make -j$(nproc)"

# Cppcheck static analysis
run_scan "cppcheck" "Cppcheck Static Analysis" \
    "cppcheck --enable=all --std=c++20 --platform=unix64 \
     --suppress=missingIncludeSystem --suppress=unusedFunction \
     --xml --xml-version=2 \
     --output-file=$RESULTS_DIR/cppcheck-$TIMESTAMP.xml \
     --project=$BUILD_DIR/compile_commands.json 2>&1"

# Clang-tidy analysis
run_scan "clang-tidy" "Clang-Tidy Analysis" \
    "find src client shared include -name '*.cpp' -o -name '*.hpp' | \
     xargs clang-tidy -p $BUILD_DIR --format-style=file \
     > $RESULTS_DIR/clang-tidy-$TIMESTAMP.txt 2>&1"

# AddressSanitizer build and test
echo -e "${YELLOW}Building with AddressSanitizer...${NC}"
mkdir -p build-asan
cd build-asan
cmake -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_CXX_FLAGS="-fsanitize=address -fno-omit-frame-pointer -g" \
      -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address" \
      -DBUILD_TESTS=ON \
      .. && make -j$(nproc) || {
    echo -e "${YELLOW}⚠ AddressSanitizer build failed${NC}"
}

# Run tests with AddressSanitizer
if [ -d "bin" ]; then
    echo -e "${YELLOW}Running tests with AddressSanitizer...${NC}"
    export ASAN_OPTIONS="detect_leaks=1:abort_on_error=1:check_initialization_order=1"
    
    for test_exe in bin/*test*; do
        if [ -x "$test_exe" ]; then
            echo "Running $(basename "$test_exe")..."
            timeout 60s "$test_exe" > "../$RESULTS_DIR/asan-$(basename "$test_exe")-$TIMESTAMP.log" 2>&1 || {
                echo -e "${RED}✗ AddressSanitizer detected issues in $(basename "$test_exe")${NC}"
            }
        fi
    done
fi
cd ..

# Memory leak detection with Valgrind
if command_exists "valgrind" && [ -d "$BUILD_DIR/bin" ]; then
    echo -e "${YELLOW}Running Valgrind memory leak detection...${NC}"
    
    for test_exe in $BUILD_DIR/bin/*test*; do
        if [ -x "$test_exe" ]; then
            echo "Checking $(basename "$test_exe") for memory leaks..."
            timeout 120s valgrind --tool=memcheck \
                --leak-check=full \
                --show-leak-kinds=all \
                --track-origins=yes \
                --xml=yes \
                --xml-file="$RESULTS_DIR/valgrind-$(basename "$test_exe")-$TIMESTAMP.xml" \
                "$test_exe" > /dev/null 2>&1 || {
                echo -e "${YELLOW}⚠ Valgrind analysis completed with warnings${NC}"
            }
        fi
    done
fi

# Secret scanning
echo -e "${YELLOW}Scanning for hardcoded secrets...${NC}"
{
    echo "=== Secret Scanning Results ==="
    echo "Timestamp: $(date)"
    echo
    
    # Check for common secret patterns
    echo "Checking for potential secrets..."
    grep -r -i -n -E "(password|secret|key|token|api_key|private_key)" \
         --include="*.cpp" --include="*.hpp" --include="*.h" --include="*.c" \
         --exclude-dir=".git" --exclude-dir="build*" --exclude-dir="third_party" \
         . || echo "No obvious secrets found"
    
    echo
    echo "Checking for hardcoded credentials..."
    grep -r -n -E "(admin|root|password|123456|qwerty)" \
         --include="*.cpp" --include="*.hpp" --include="*.h" \
         --exclude-dir=".git" --exclude-dir="build*" \
         . || echo "No hardcoded credentials found"
    
} > "$RESULTS_DIR/secret-scan-$TIMESTAMP.txt"

# Dependency vulnerability check
echo -e "${YELLOW}Checking dependencies for vulnerabilities...${NC}"
{
    echo "=== Dependency Vulnerability Check ==="
    echo "Timestamp: $(date)"
    echo
    
    # Check vcpkg dependencies if present
    if [ -f "vcpkg.json" ]; then
        echo "Found vcpkg.json dependencies:"
        cat vcpkg.json
        echo
        echo "Note: Manual verification required for dependency vulnerabilities"
    fi
    
    # Check for known vulnerable patterns in CMakeLists.txt
    if [ -f "CMakeLists.txt" ]; then
        echo "Checking CMakeLists.txt for potential issues..."
        grep -n -i "find_package\|target_link_libraries" CMakeLists.txt || echo "No package dependencies found"
    fi
    
} > "$RESULTS_DIR/dependency-check-$TIMESTAMP.txt"

# Generate summary report
echo -e "${YELLOW}Generating security summary report...${NC}"
{
    echo "=== Agar-lite Security Scan Summary ==="
    echo "Scan Date: $(date)"
    echo "Scan ID: $TIMESTAMP"
    echo
    
    echo "=== Scan Results ==="
    
    # Count issues from different tools
    if [ -f "$RESULTS_DIR/cppcheck-$TIMESTAMP.xml" ]; then
        CPPCHECK_ERRORS=$(grep -c "<error" "$RESULTS_DIR/cppcheck-$TIMESTAMP.xml" 2>/dev/null || echo "0")
        echo "Cppcheck Issues: $CPPCHECK_ERRORS"
    fi
    
    if [ -f "$RESULTS_DIR/clang-tidy-$TIMESTAMP.txt" ]; then
        CLANG_TIDY_WARNINGS=$(grep -c "warning:" "$RESULTS_DIR/clang-tidy-$TIMESTAMP.txt" 2>/dev/null || echo "0")
        echo "Clang-Tidy Warnings: $CLANG_TIDY_WARNINGS"
    fi
    
    # Check for AddressSanitizer issues
    ASAN_ISSUES=0
    for asan_log in $RESULTS_DIR/asan-*-$TIMESTAMP.log; do
        if [ -f "$asan_log" ] && grep -q "ERROR: AddressSanitizer" "$asan_log"; then
            ASAN_ISSUES=$((ASAN_ISSUES + 1))
        fi
    done
    echo "AddressSanitizer Issues: $ASAN_ISSUES"
    
    echo
    echo "=== Recommendations ==="
    
    if [ "$CPPCHECK_ERRORS" -gt 0 ]; then
        echo "- Review Cppcheck findings in $RESULTS_DIR/cppcheck-$TIMESTAMP.xml"
    fi
    
    if [ "$CLANG_TIDY_WARNINGS" -gt 0 ]; then
        echo "- Address Clang-Tidy warnings in $RESULTS_DIR/clang-tidy-$TIMESTAMP.txt"
    fi
    
    if [ "$ASAN_ISSUES" -gt 0 ]; then
        echo "- CRITICAL: Fix AddressSanitizer issues before deployment"
    fi
    
    echo "- Review secret scan results in $RESULTS_DIR/secret-scan-$TIMESTAMP.txt"
    echo "- Verify dependency security in $RESULTS_DIR/dependency-check-$TIMESTAMP.txt"
    
    echo
    echo "=== Next Steps ==="
    echo "1. Review all generated reports in $RESULTS_DIR/"
    echo "2. Fix critical and high-severity issues"
    echo "3. Update security documentation if needed"
    echo "4. Re-run scan after fixes"
    
} > "$RESULTS_DIR/security-summary-$TIMESTAMP.txt"

# Display summary
echo -e "${GREEN}=== Security Scan Complete ===${NC}"
echo "Results saved to: $RESULTS_DIR/"
echo "Summary report: $RESULTS_DIR/security-summary-$TIMESTAMP.txt"
echo

# Display critical issues
if [ -f "$RESULTS_DIR/security-summary-$TIMESTAMP.txt" ]; then
    echo -e "${YELLOW}=== Summary ===${NC}"
    cat "$RESULTS_DIR/security-summary-$TIMESTAMP.txt"
fi

# Exit with error if critical issues found
if [ "$ASAN_ISSUES" -gt 0 ]; then
    echo -e "${RED}❌ Critical security issues detected!${NC}"
    exit 1
else
    echo -e "${GREEN}✅ No critical security issues detected${NC}"
    exit 0
fi