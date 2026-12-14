@echo off
setlocal
cd /d "%~dp0"
where java >nul 2>nul
if errorlevel 1 goto nojava
if not exist out\com\everthaw\server\EverthawServer.class call build.bat
if errorlevel 1 exit /b 1
echo Starting Everthaw server. Settings are in server.properties.
echo Default address: 127.0.0.1 port 7777. Press Ctrl+C to stop.
echo.
java -cp out com.everthaw.server.EverthawServer %*
echo.
echo Server stopped.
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
echo   3. Close this window, then run run-server.bat again.
echo.
pause
exit /b 1
