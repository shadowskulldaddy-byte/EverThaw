@echo off
setlocal
cd /d "%~dp0"
where java >nul 2>nul
if errorlevel 1 goto nojava
if not exist out\com\everthaw\server\SmokeTest.class call build.bat
if errorlevel 1 exit /b 1
echo Running the Everthaw smoke test.
echo It starts its own throwaway server on a spare localhost port, registers
echo test accounts, creates a character, chats between two clients, restarts
echo the server, and checks everything survived. Your real data is untouched.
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
