@echo off
rem Builds a Release and packs the portable game folder into dist\BoulderBuddies-<version>.zip
setlocal

set ROOT=%~dp0
set DIST=%ROOT%dist
set STAGE=%DIST%\BoulderBuddies

call "%ROOT%build.bat"
if errorlevel 1 exit /b %errorlevel%

rem The version comes from project(... VERSION x.y.z) in CMakeLists.txt, so there is
rem only one place to bump it.
for /f %%v in ('powershell -NoProfile -Command "(Select-String -Path '%ROOT%CMakeLists.txt' -Pattern 'project\(\S+ VERSION ([0-9.]+)').Matches[0].Groups[1].Value"') do set VERSION=%%v
if "%VERSION%"=="" (
    echo Cannot read the version from CMakeLists.txt
    exit /b 1
)

rem Start from an empty folder, so files removed from the game don't linger in the zip.
if exist "%STAGE%" rmdir /s /q "%STAGE%"
cmake --install "%ROOT%build" --config Release --prefix "%STAGE%"
if errorlevel 1 exit /b %errorlevel%

set ZIP=%DIST%\BoulderBuddies-%VERSION%.zip
if exist "%ZIP%" del "%ZIP%"
rem Windows' own tar (bsdtar, called by full path because Git's GNU tar may come first on
rem PATH) writes standard zips; PowerShell 5.1's Compress-Archive
rem stores backslashes in paths, which some unzip tools get wrong.
"%SystemRoot%\System32\tar.exe" -a -c -f "%ZIP%" -C "%DIST%" BoulderBuddies
if errorlevel 1 exit /b %errorlevel%

echo.
echo Package ready: %ZIP%
