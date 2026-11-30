@echo off
setlocal
cd /d "%~dp0"
set "DISTRO=Ubuntu-24.04"
set /p "DISTRO=WSL distribution [Ubuntu-24.04]: "
wsl.exe -d "%DISTRO%" --cd "%CD%" --exec /usr/bin/python3 gui.py
if errorlevel 1 (
  echo Could not open GUI. Run Setup_WSL.bat or Setup_GWNUM.bat and check WSLg.
  pause
  exit /b 1
)
