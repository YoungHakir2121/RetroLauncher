@echo off
setlocal
where makensis >nul 2>nul
if errorlevel 1 (
  echo ERROR: NSIS makensis is not installed.
  exit /b 1
)
if not exist dist mkdir dist
makensis /DVERSION=1.0.0 installer\RetroLaunch.nsi
if errorlevel 1 exit /b 1
