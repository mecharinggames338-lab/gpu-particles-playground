@echo off
setlocal
set "ROOT=%~dp0"
set "EXE=%ROOT%build\Release\gpu_particles.exe"

if not exist "%EXE%" (
  echo [run.bat] gpu_particles.exe not found - building first...
  call "%ROOT%build.bat"
  if not exist "%EXE%" (
    echo [run.bat] Build failed, see messages above.
    pause
    exit /b 1
  )
)

cd /d "%ROOT%build\Release"
start "" gpu_particles.exe
endlocal