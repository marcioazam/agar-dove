@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
cd /d "C:\Users\marci\source\repos\agar-dove"
rmdir /s /q build 2>nul
cmake -B build -G "Visual Studio 18 2026" -A x64 -DCMAKE_TOOLCHAIN_FILE="C:/Users/marci/vcpkg/scripts/buildsystems/vcpkg.cmake"
cmake --build build --target agar-client --config Debug
copy "C:\Users\marci\vcpkg\installed\x64-windows\bin\SDL2.dll" "build\bin\Debug\" /Y
echo Done!
pause
