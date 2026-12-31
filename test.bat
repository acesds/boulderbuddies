@echo off
rem Builds and runs the tests (simulation tests + levelcheck over assets\levels).
rem Usage: test.bat [debug]   (default: release)
setlocal

set ROOT=%~dp0
set CONFIG=Release
if /i "%~1"=="debug" set CONFIG=Debug

call "%ROOT%build.bat" %1
if errorlevel 1 exit /b %errorlevel%

ctest --test-dir "%ROOT%build" -C %CONFIG% --output-on-failure
