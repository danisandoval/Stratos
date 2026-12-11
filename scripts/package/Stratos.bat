@echo off
rem Stratos: starts the game (stratos.exe play). Settings: stratos.ini in this folder. Extra arguments go to play
rem (for example --scale 4, or --disc "D:\path\to\image.chd" for one run).
setlocal
cd /d "%~dp0"
"%~dp0stratos.exe" play %*
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" (
  echo.
  echo Stratos stopped with exit code %RC%. The lines above say why; README.txt says how to set the disc image.
  pause
)
exit /b %RC%
