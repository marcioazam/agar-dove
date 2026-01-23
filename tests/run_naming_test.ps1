# Simple PowerShell script to run naming convention analysis
Write-Host "Running Naming Convention Analysis..."
Write-Host "======================================"

# Count camelCase violations in source files
$violations = 0
$totalFiles = 0

Get-ChildItem -Path "../src" -Recurse -Include "*.cpp", "*.hpp" | ForEach-Object {
    $totalFiles++
    $content = Get-Content $_.FullName -Raw
    
    # Simple regex to find camelCase patterns
    $camelCaseMatches = [regex]::Matches($content, '\b[a-z]+[A-Z][a-zA-Z]*\b')
    
    if ($camelCaseMatches.Count -gt 0) {
        Write-Host "File: $($_.Name) - Found $($camelCaseMatches.Count) camelCase violations"
        $violations += $camelCaseMatches.Count
        
        # Show first few violations
        $camelCaseMatches | Select-Object -First 5 | ForEach-Object {
            Write-Host "  - $($_.Value)"
        }
    }
}

Write-Host ""
Write-Host "Summary:"
Write-Host "  Total files analyzed: $totalFiles"
Write-Host "  Total camelCase violations: $violations"

if ($violations -gt 0) {
    Write-Host "  RESULT: VIOLATIONS FOUND - Property test would FAIL"
    exit 1
} else {
    Write-Host "  RESULT: No violations - Property test would PASS"
    exit 0
}