@echo off
setlocal
pushd "%~dp0"
set "RK_TEST_RUNNER=tests\chip_tests.exe"
if not exist "%RK_TEST_RUNNER%" set "RK_TEST_RUNNER=build\Release\chip_tests.exe"
if not exist "%RK_TEST_RUNNER%" (
  echo Use the portable ZIP, or run scripts\Build-x64.cmd in the source project.
  pause
  exit /b 1
)
for %%T in (cpu bus i8255 keyboard i8257 i8275 formats snapshot debug video assembler) do (
  "%RK_TEST_RUNNER%" %%T
  if errorlevel 1 goto failed
)
echo All independent component checks passed.
popd
pause
exit /b 0
:failed
echo A component check failed.
popd
pause
exit /b 1
