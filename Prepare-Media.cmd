@echo off
setlocal
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\Prepare-Media.ps1" %*
if errorlevel 1 (
  echo Setup did not finish. Run again to resume.
  pause
  exit /b 1
)
pause
