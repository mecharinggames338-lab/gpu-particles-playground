@echo off
setlocal
cd /d "%~dp0"

where cmake >nul 2>nul
if errorlevel 1 (
  echo [build.bat] cmake not found in PATH.
  pause
  exit /b 1
)

cmake -S . -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 (
  echo [build.bat] VS generator failed, trying default generator...
  cmake -S . -B build
  if errorlevel 1 (
    echo [build.bat] Configure failed.
    pause
    exit /b 1
  )
)

cmake --build build --config Release --parallel
if errorlevel 1 (
  echo [build.bat] Build failed.
  pause
  exit /b 1
)

echo.
echo [build.bat] OK: build\Release\gpu_particles.exe
endlocal