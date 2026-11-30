@echo off
setlocal
wsl.exe --list --verbose
echo This optional step installs Ubuntu 24.04 if it is not already installed.
echo It may require administrator rights and a Windows restart.
choice /C YN /M "Continue with WSL installation"
if errorlevel 2 exit /b 0
wsl.exe --install -d Ubuntu-24.04
pause
