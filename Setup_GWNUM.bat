@echo off
setlocal
cd /d "%~dp0"
set "DISTRO=Ubuntu-24.04"
set /p "DISTRO=WSL distribution [Ubuntu-24.04]: "
set "GWROOT=C:\Prime95"
set /p "GWROOT=Prime95 source directory [C:\Prime95]: "
wsl.exe -d "%DISTRO%" --cd "%CD%" --exec bash setup_wsl.sh gwnum "%GWROOT%"
if errorlevel 1 (
  echo GWNUM setup or validation failed. Read the error above and README.md.
  pause
  exit /b 1
)
echo GWNUM setup and validation finished. Open the GUI and select gwnum.
pause
