@echo off
setlocal
if "%~1"=="" (
  echo Usage: verify-pe.bat path\to\RetroLaunch.exe
  exit /b 2
)
python tools\verify-pe.py "%~1"
if errorlevel 1 exit /b 1
endlocal
