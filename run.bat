@echo off
rem Builds (if needed) and starts Boulder Buddies. Usage: run.bat [debug] [--nocracktro] [--edit]   (default: release)
rem The options can be combined, in any order.
rem --nocracktro: skip the fake Amiga cracktro and start in the main menu.
rem --edit: play and edit the levels in this repository's assets\levels, not the build's copy.
setlocal

set "ROOT=%~dp0"
set CONFIG=Release
set ARGS=

:nextoption
if "%~1"=="" goto run
if /i "%~1"=="debug" (
    set CONFIG=Debug
) else if /i "%~1"=="--nocracktro" (
    set ARGS=%ARGS% --nocracktro
) else if /i "%~1"=="--edit" (
    set ARGS=%ARGS% --levels "%ROOT%assets\levels"
) else (
    echo Unknown option "%~1". Usage: run.bat [debug] [--nocracktro] [--edit]
    exit /b 1
)
shift
goto nextoption

:run
call "%ROOT%build.bat" %CONFIG%
if errorlevel 1 exit /b %errorlevel%

start "" /d "%ROOT%build\bin\%CONFIG%" "%ROOT%build\bin\%CONFIG%\BoulderBuddies.exe" %ARGS%
