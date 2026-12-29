@echo off
setlocal
if "%~1"=="" (
  echo Usage: verify-instruction-set.bat path\to\RetroLaunch.exe
  exit /b 2
)
python tools\verify-instruction-set.py "%~1"
if errorlevel 1 exit /b 1
endlocal
