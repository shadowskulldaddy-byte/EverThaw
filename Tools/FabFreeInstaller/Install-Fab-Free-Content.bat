@echo off
setlocal EnableExtensions EnableDelayedExpansion
title Everthaw - Free Fab Content for Unreal Engine 5.9

rem =====================================================================
rem  Everthaw free Fab content installer - Unreal Engine 5.9 only
rem
rem  Uses ONLY Epic's official Unreal MCP server in your local editor
rem  (http://127.0.0.1:8000/mcp) and Epic's official FabToolset tools.
rem  No fab.com scraping, no private endpoints, no credentials, no
rem  checkout or claiming, no paid items, no licence acceptance,
rem  no administrator rights, nothing deleted or moved.
rem
rem  Usage:
rem    - Drag your .uproject onto this file, or
rem    - Double-click it and paste the .uproject path, or
rem    - Install-Fab-Free-Content.bat "C:\path\Everthaw.uproject" [options]
rem      Options are passed to fab_free_installer.py, for example:
rem        --inventory-only   --max-items 25   --min-free-gb 150
rem  Set UE_5_9_DIR first if you want to force an engine folder.
rem =====================================================================

set "SCRIPT_DIR=%~dp0"
set "HELPER=%SCRIPT_DIR%fab_free_installer.py"
set "PROJECT="
set "EXTRA="

if not exist "%HELPER%" (
    echo ERROR: fab_free_installer.py is not next to this .bat file.
    echo Unzip the whole package into one folder and run it from there.
    goto :fail
)

rem ---- project: first argument, everything after it is passed through ----
if not "%~1"=="" (
    set "PROJECT=%~1"
    shift
)
:collect_extra
if "%~1"=="" goto :extra_done
set "EXTRA=!EXTRA! %1"
shift
goto :collect_extra
:extra_done

echo.
echo   Everthaw - free Fab content for Unreal Engine 5.9
echo   =================================================
echo   BACK UP YOUR PROJECT FIRST. This adds third-party content to it.
echo   A backup copy of the project folder is your undo button.
echo.

if not defined PROJECT (
    echo   Paste the full path to your UE 5.9 .uproject and press Enter.
    echo   Example: C:\Everthaw\Unreal\Everthaw\Everthaw.uproject
    echo   ^(You can also drag the .uproject file onto this .bat next time.^)
    echo.
    set /p "PROJECT=Project .uproject path: "
)
rem strip any quotes the user pasted
set "PROJECT=!PROJECT:"=!"
if not defined PROJECT (
    echo ERROR: no project given.
    goto :fail
)
if not exist "!PROJECT!" (
    echo ERROR: project file not found:
    echo   !PROJECT!
    goto :fail
)
for %%F in ("!PROJECT!") do set "PROJECT_EXT=%%~xF"
if /i not "!PROJECT_EXT!"==".uproject" (
    echo ERROR: that is not a .uproject file: !PROJECT!
    goto :fail
)
echo Project : !PROJECT!
rem The helper reads the .uproject JSON and stops unless EngineAssociation is 5.9.

rem ---- find Unreal Engine 5.9 -------------------------------------------
set "UE_DIR="
if defined UE_5_9_DIR set "UE_DIR=%UE_5_9_DIR%"
if defined UE_DIR if not exist "!UE_DIR!\Engine\Binaries\Win64\UnrealEditor.exe" (
    echo UE_5_9_DIR was set but has no Engine\Binaries\Win64\UnrealEditor.exe:
    echo   !UE_DIR!
    set "UE_DIR="
)

if not defined UE_DIR call :from_registry "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9"
if not defined UE_DIR call :from_registry "HKLM\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine\5.9"
if not defined UE_DIR call :from_registry "HKCU\SOFTWARE\EpicGames\Unreal Engine\5.9"

if not defined UE_DIR (
    for %%D in (
        "C:\Program Files\Epic Games\UE_5.9"
        "D:\Program Files\Epic Games\UE_5.9"
        "E:\Program Files\Epic Games\UE_5.9"
        "C:\Epic Games\UE_5.9"
        "D:\Epic Games\UE_5.9"
        "C:\UE_5.9"
        "D:\UE_5.9"
        "C:\UnrealEngine"
        "D:\UnrealEngine"
    ) do (
        if not defined UE_DIR if exist "%%~D\Engine\Binaries\Win64\UnrealEditor.exe" set "UE_DIR=%%~D"
    )
)

if not defined UE_DIR (
    echo.
    echo   Could not find Unreal Engine 5.9 automatically.
    echo   Paste its folder ^(the one containing Engine\Binaries\Win64^),
    echo   for example: C:\Program Files\Epic Games\UE_5.9
    echo.
    set /p "UE_DIR=UE 5.9 folder: "
    set "UE_DIR=!UE_DIR:"=!"
)
if not defined UE_DIR (
    echo ERROR: no Unreal Engine 5.9 folder given.
    goto :fail
)
set "EDITOR=!UE_DIR!\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "!EDITOR!" (
    echo ERROR: UnrealEditor.exe not found:
    echo   !EDITOR!
    echo Check the folder is really UE 5.9 ^(not 5.3^) and try again.
    goto :fail
)
echo Engine  : !UE_DIR!
echo Editor  : !EDITOR!

rem ---- find Python: Unreal's bundled copy first, then PATH --------------
set "PYTHON="
set "PYTHON_ARGS="
for %%P in (
    "!UE_DIR!\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
    "!UE_DIR!\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
    "!UE_DIR!\Engine\Binaries\ThirdParty\Python3\3.11\Win64\python.exe"
    "!UE_DIR!\Engine\Binaries\ThirdParty\Python3\3.9\Win64\python.exe"
) do (
    if not defined PYTHON if exist "%%~P" set "PYTHON=%%~P"
)
if not defined PYTHON (
    for /d %%D in ("!UE_DIR!\Engine\Binaries\ThirdParty\Python3\*") do (
        if not defined PYTHON if exist "%%~D\Win64\python.exe" set "PYTHON=%%~D\Win64\python.exe"
    )
)
if not defined PYTHON (
    where py >nul 2>nul
    if not errorlevel 1 (
        set "PYTHON=py"
        set "PYTHON_ARGS=-3"
    )
)
if not defined PYTHON (
    where python >nul 2>nul
    if not errorlevel 1 set "PYTHON=python"
)
if not defined PYTHON (
    echo.
    echo ERROR: no Python found. Unreal usually ships one at
    echo   Engine\Binaries\ThirdParty\Python3\...\Win64\python.exe
    echo but this install does not have a console python.exe there, and
    echo neither "py" nor "python" is on PATH.
    echo Install Python 3 from python.org ^(tick "Add python.exe to PATH"^),
    echo then run this again. No extra packages are needed.
    goto :fail
)
echo Python  : !PYTHON! !PYTHON_ARGS!
echo.

rem ---- menu, unless options were given on the command line --------------
if defined EXTRA goto :run
echo   What do you want to do?
echo     1  Inventory only - list everything free, download NOTHING ^(do this first^)
echo     2  Install up to 25 free asset packs, then stop ^(good first test^)
echo     3  Install all pending free asset packs ^(resumable, may take many hours^)
echo     4  Quit
echo.
set "CHOICE="
set /p "CHOICE=Type 1, 2, 3 or 4 and press Enter: "
if "!CHOICE!"=="1" set "EXTRA=--inventory-only"
if "!CHOICE!"=="2" set "EXTRA=--max-items 25"
if "!CHOICE!"=="3" set "EXTRA="
if "!CHOICE!"=="4" goto :quit
if not "!CHOICE!"=="1" if not "!CHOICE!"=="2" if not "!CHOICE!"=="3" (
    echo Nothing chosen. Nothing was downloaded.
    goto :quit
)

:run
echo.
echo   The editor must stay open for the whole run. If Unreal MCP is not
echo   answering, the editor is launched minimised and this window waits
echo   for it. Enable Fab, Unreal MCP and the toolsets, turn on
echo   Auto Start Server, and sign in to Fab in the editor if asked.
echo   Editor prompts can block downloads until you answer them.
echo.
"!PYTHON!" !PYTHON_ARGS! "%HELPER%" --project "!PROJECT!" --editor "!EDITOR!" !EXTRA!
set "RC=%ERRORLEVEL%"
echo.
if "!RC!"=="0" (
    echo Done. Reports are in your project folder:
    echo   FabFreeSummary.txt  FabFreeInventory.csv  FabFreeInstallReport.txt
) else (
    echo Stopped with code !RC!. Read the message above - state is saved,
    echo so running this again resumes instead of starting over.
)
echo.
pause
exit /b !RC!

:from_registry
rem %~1 = registry key; sets UE_DIR only if the editor really exists there
for /f "tokens=2*" %%A in ('reg query "%~1" /v InstalledDirectory 2^>nul ^| find "InstalledDirectory"') do (
    if exist "%%B\Engine\Binaries\Win64\UnrealEditor.exe" set "UE_DIR=%%B"
)
exit /b 0

:quit
echo.
pause
exit /b 0

:fail
echo.
pause
exit /b 1
