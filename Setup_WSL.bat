@echo off
setlocal
cd /d "%~dp0"
set "DISTRO=Ubuntu-24.04"
set /p "DISTRO=WSL distribution [Ubuntu-24.04]: "
wsl.exe -d "%DISTRO%" --cd "%CD%" --exec bash setup_wsl.sh standard
if errorlevel 1 (
  echo Setup failed. See the error above. Check wsl --list --verbose and README.md.
  pause
  exit /b 1
)
echo Setup finished. Double-click Open_Mersenne66.bat.
pause
