@echo off
REM Build script for agar-lite-server (Windows)
REM Usage: build.bat [clean] [test] [release]

setlocal enabledelayedexpansion

set BUILD_DIR=build
set BUILD_TYPE=Debug
set RUN_TESTS=false
set CLEAN_BUILD=false

REM Parse command line arguments
:parse_args
if "%~1"=="" goto end_parse
if /i "%~1"=="clean" (
    set CLEAN_BUILD=true
    shift
    goto parse_args
)
if /i "%~1"=="test" (
    set RUN_TESTS=true
    shift
    goto parse_args
)
if /i "%~1"=="release" (
    set BUILD_TYPE=Release
    shift
    goto parse_args
)
echo Usage: %0 [clean] [test] [release]
echo   clean   - Clean build directory before building
echo   test    - Run tests after building
echo   release - Build in release mode (default: debug)
exit /b 1

:end_parse

echo === Agar-lite Server Build Script ===
echo Build type: %BUILD_TYPE%
echo Clean build: %CLEAN_BUILD%
echo Run tests: %RUN_TESTS%
echo.

REM Clean build directory if requested
if "%CLEAN_BUILD%"=="true" (
    echo Cleaning build directory...
    if exist "%BUILD_DIR%" rmdir /s /q "%BUILD_DIR%"
)

REM Create build directory
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
cd "%BUILD_DIR%"

REM Configure with CMake
echo Configuring with CMake...
cmake -DCMAKE_BUILD_TYPE=%BUILD_TYPE% -DBUILD_TESTS=ON ..
if errorlevel 1 (
    echo CMake configuration failed!
    exit /b 1
)

REM Build
echo Building...
cmake --build . --config %BUILD_TYPE% --parallel
if errorlevel 1 (
    echo Build failed!
    exit /b 1
)

echo Build completed successfully!

REM Run tests if requested
if "%RUN_TESTS%"=="true" (
    echo.
    echo Running tests...
    if exist "agar-tests.exe" (
        agar-tests.exe
    ) else if exist "Debug\agar-tests.exe" (
        Debug\agar-tests.exe
    ) else if exist "Release\agar-tests.exe" (
        Release\agar-tests.exe
    ) else (
        echo Warning: Test executable not found. Tests may not be built yet.
    )
)

echo.
echo Build artifacts:
dir agar-* /b 2>nul || echo No executables found yet (normal for initial setup)
if exist Debug dir Debug\agar-* /b 2>nul
if exist Release dir Release\agar-* /b 2>nul