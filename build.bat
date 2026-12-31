@echo off
rem Builds Boulder Buddies. Usage: build.bat [debug]   (default: release)
setlocal

set ROOT=%~dp0
set CONFIG=Release
if /i "%~1"=="debug" set CONFIG=Debug

cmake --preset clang -S "%ROOT%."
if errorlevel 1 exit /b %errorlevel%

cmake --build "%ROOT%build" --config %CONFIG%
if errorlevel 1 exit /b %errorlevel%

echo.
echo Build complete: %ROOT%build\bin\%CONFIG%\BoulderBuddies.exe
