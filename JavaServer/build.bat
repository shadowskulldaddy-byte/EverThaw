@echo off
setlocal
cd /d "%~dp0"
where javac >nul 2>nul
if errorlevel 1 goto nojava
if not exist out mkdir out
echo Compiling Everthaw Java server...
javac -encoding UTF-8 -d out src\com\everthaw\server\*.java
if errorlevel 1 goto failed
echo Build OK. Classes are in the out folder.
exit /b 0

:nojava
echo.
echo ERROR: javac was not found, so no Java Development Kit is on your PATH.
echo Everthaw's server needs a JDK, version 17 or newer. A JRE alone is not
echo enough, because it cannot compile.
echo.
echo   1. Download a free JDK 17 or 21 from https://adoptium.net/
echo      Choose Windows, x64, JDK, and the .msi installer.
echo   2. During setup, keep the option that adds Java to PATH enabled.
echo   3. Close this window, then run build.bat again.
echo.
pause
exit /b 1

:failed
echo.
echo ERROR: compilation failed. The most common cause is a JDK older than 17.
echo Check yours by opening a command prompt and running:  javac -version
echo.
pause
exit /b 1
