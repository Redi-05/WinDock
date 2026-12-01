@echo off
where cmake >nul 2>nul
if errorlevel 1 (
  echo CMake est requis.
  pause
  exit /b 1
)

cmake -S . -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 exit /b 1

cmake --build build --config Release
if errorlevel 1 exit /b 1

echo.
echo Executable genere :
echo build\Release\WinDock.exe
pause
