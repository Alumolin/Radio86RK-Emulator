@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "RK_BIN=tests"
if not exist "%RK_BIN%\keyboard_tests.exe" set "RK_BIN=build\Release"
if not exist "%RK_BIN%\keyboard_tests.exe" (
  echo Extract the portable ZIP or build the x64 Release configuration first.
  goto failed
)
for %%T in (contacts ownership layouts profiles direct) do (
  "%RK_BIN%\keyboard_tests.exe" %%T
  if errorlevel 1 goto failed
)
for %%T in (monitor16 monitor32 KLAD.RK DIVERSE.GAM XONIX.GAM) do (
  "%RK_BIN%\keyboard_tests.exe" %%T .
  if errorlevel 78 goto failed
  if errorlevel 77 (
    echo Skipped %%T because its external media are missing.
  ) else if errorlevel 1 goto failed
)
"%RK_BIN%\keyboard_ui_tests.exe"
if errorlevel 1 goto failed
"%RK_BIN%\keyboard_ui_tests.exe" .
if errorlevel 78 goto failed
if errorlevel 77 (
  echo Skipped the Win32 alphabet check because its ROMs are missing.
) else if errorlevel 1 goto failed
echo Completed keyboard checks. See any media skips above.
popd
pause
exit /b 0
:failed
echo A keyboard check failed.
popd
pause
exit /b 1
