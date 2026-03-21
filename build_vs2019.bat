@echo off
echo ========================================
echo Building agar-dove with VS 2019
echo ========================================

call "C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 (
    echo ERROR: Failed to setup VS 2019 environment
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
echo Building server and client...
cmake --build build --target agar-server
cmake --build build --target agar-client

echo.
echo Copying SDL2.dll...
if not exist "build\bin" mkdir "build\bin"
copy "C:\Users\marci\vcpkg\installed\x64-windows\bin\SDL2.dll" "build\" /Y 2>nul
copy "C:\Users\marci\vcpkg\installed\x64-windows\bin\SDL2.dll" "build\bin\" /Y 2>nul

echo.
echo ========================================
echo Build complete!
echo.
echo To run:
echo   Server: build\agar-server.exe --port 7777
echo   Client: build\agar-client.exe --name "YourName"
echo ========================================
pause
