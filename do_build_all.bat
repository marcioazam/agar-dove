@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
    echo ERROR: VS environment setup failed
    exit /b 1
)
cd /d "C:\Users\marci\source\repos\agar-dove\build"
nmake agar-server
nmake agar-client
echo BUILD EXIT CODE: %errorlevel%
