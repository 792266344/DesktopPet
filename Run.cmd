@echo off
setlocal
cd /d "%~dp0"
if exist "build\ziglang\zig.exe" set "PATH=%CD%\build\ziglang;%PATH%"
where zig >nul 2>&1
if errorlevel 1 (
    echo Please install Zig 0.14.1 and add it to PATH. See README.md.
    goto failed
)
if not exist build mkdir build
zig rc /fo build/Pet.res Sources/Windows/Pet.rc
if not "%errorlevel%"=="0" goto failed
zig cc -target x86_64-windows-gnu -std=c17 -Wall -Wextra -Os -s -Wl,--subsystem,windows Sources/Windows/main.c build/Pet.res -o build/DesktopPet.exe -luser32 -lgdi32 -lole32 -lshlwapi -lwindowscodecs -luuid
if not "%errorlevel%"=="0" goto failed
if /i not "%~1"=="--build-only" start "" "build\DesktopPet.exe"
exit /b 0

:failed
if /i not "%~1"=="--build-only" pause
exit /b 1
