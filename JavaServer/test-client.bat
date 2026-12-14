@echo off
setlocal
cd /d "%~dp0"
where java >nul 2>nul
if errorlevel 1 goto nojava
call build.bat
if errorlevel 1 exit /b 1
echo Running the Everthaw smoke test.
echo It starts its own throwaway server on a spare localhost port and runs
echo 81 checks: accounts, characters, entering the world, presence, zone
echo chat, movement validation, quests, inventory, restart, abrupt
echo disconnect, and old-save migration. Your real data is untouched.
echo.
java -cp out com.everthaw.server.SmokeTest %*
echo.
pause
exit /b 0

:nojava
echo.
echo ERROR: java was not found on your PATH.
echo Everthaw's server needs a JDK, version 17 or newer.
echo.
echo   1. Download a free JDK 17 or 21 from https://adoptium.net/
echo      Choose Windows, x64, JDK, and the .msi installer.
echo   2. During setup, keep the option that adds Java to PATH enabled.
echo   3. Close this window, then run test-client.bat again.
echo.
pause
exit /b 1
