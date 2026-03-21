@echo off
echo ========================================
echo Building agar-dove with VS 2026
echo ========================================

call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 (
    echo ERROR: Failed to setup VS 2026 environment
    pause
    exit /b 1
)

cd /d "C:\Users\marci\source\repos\agar-dove"

echo.
echo Cleaning build directory...
if exist build rmdir /s /q build

echo.
echo Configuring with CMake (NMake)...
cmake -B build -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Debug -DCMAKE_TOOLCHAIN_FILE="C:/Users/marci/vcpkg/scripts/buildsystems/vcpkg.cmake"
if errorlevel 1 (
    echo ERROR: CMake configuration failed
    pause
    exit /b 1
)

echo.
echo Building server...
cmake --build build --target agar-server
if errorlevel 1 (
    echo ERROR: Server build failed
    pause
    exit /b 1
)

echo.
echo Building client...
cmake --build build --target agar-client
if errorlevel 1 (
    echo ERROR: Client build failed
    pause
    exit /b 1
)

echo.
echo Copying DLLs...
copy "C:\Users\marci\vcpkg\installed\x64-windows\bin\SDL2.dll" "build\" /Y
copy "C:\Users\marci\vcpkg\installed\x64-windows\bin\libcrypto-3-x64.dll" "build\" /Y
copy "C:\Users\marci\vcpkg\installed\x64-windows\bin\libssl-3-x64.dll" "build\" /Y

echo.
echo ========================================
echo BUILD COMPLETE!
echo.
echo To play:
echo   1. Open Terminal 1: build\agar-server.exe --port 7777
echo   2. Open Terminal 2: build\agar-client.exe --name "YourName"
echo ========================================
pause
