@echo off
setlocal EnableExtensions EnableDelayedExpansion
rem ============================================================================
rem  Everthaw - generate Blueprint assets with the official UE 5.9 editor.
rem
rem  Usage:
rem    Generate-Blueprints.bat [path\to\Everthaw.uproject] [/levels] [/dryrun]
rem
rem    (no project path)   uses ..\..\Unreal\Everthaw\Everthaw.uproject
rem    /levels             also create EMPTY zone level shells (off by default)
rem    /dryrun             report what would be created, write no assets
rem  All expected C++ classes (core, five gameplay actors, game data asset)
rem  are required: a missing one fails the run instead of being skipped.
rem
rem  Engine location, first hit wins:
rem    1. UE_5_9_ROOT environment variable (folder containing Engine\)
rem    2. UNREAL_ENGINE_ROOT environment variable
rem    3. Registry: HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9  InstalledDirectory
rem    4. Common Epic Games Launcher paths (UE_5.9)
rem  UE 5.3 is never used: this project is EngineAssociation 5.9.
rem
rem  BEFORE RUNNING: compile the C++ project first (see README.md). This script
rem  does not build anything, does not edit the .uproject or Config, and never
rem  overwrites an existing asset. Close the editor for this project first.
rem
rem  Fail-closed: any missing engine/project/script, a non-zero editor exit
rem  code, or a missing / not-ok JSON report makes this BAT exit non-zero.
rem ============================================================================

set "SCRIPT_DIR=%~dp0"
set "PY_SCRIPT=%SCRIPT_DIR%generate_blueprints.py"
set "PROJECT="
set "EVERTHAW_BP_WITH_LEVELS="
set "EVERTHAW_BP_DRY_RUN="

:parse_args
if "%~1"=="" goto args_done
if /I "%~1"=="/levels"          ( set "EVERTHAW_BP_WITH_LEVELS=1" & shift & goto parse_args )
if /I "%~1"=="/dryrun"          ( set "EVERTHAW_BP_DRY_RUN=1" & shift & goto parse_args )
if /I "%~1"=="/?"               ( goto usage )
if /I "%~1"=="/help"            ( goto usage )
set "ARG=%~1"
if "!ARG:~0,1!"=="/" (
  echo ERROR: unknown option %~1
  goto usage_fail
)
if defined PROJECT (
  echo ERROR: more than one project path given: "!PROJECT!" and "%~1"
  goto usage_fail
)
set "PROJECT=%~f1"
shift
goto parse_args
:args_done

if not defined PROJECT set "PROJECT=%SCRIPT_DIR%..\..\Unreal\Everthaw\Everthaw.uproject"
for %%I in ("%PROJECT%") do set "PROJECT=%%~fI"

if not exist "%PY_SCRIPT%" (
  echo ERROR: generator script not found: "%PY_SCRIPT%"
  exit /b 2
)
if not exist "%PROJECT%" (
  echo ERROR: project not found: "%PROJECT%"
  echo        Pass it explicitly, e.g.  Generate-Blueprints.bat "C:\path\to\Everthaw.uproject"
  exit /b 2
)
for %%I in ("%PROJECT%") do if /I not "%%~xI"==".uproject" (
  echo ERROR: not a .uproject file: "%PROJECT%"
  exit /b 2
)

rem ---- Find Unreal Engine 5.9 ------------------------------------------------
set "UE_ROOT="
if defined UE_5_9_ROOT set "UE_ROOT=%UE_5_9_ROOT%"
if not defined UE_ROOT if defined UNREAL_ENGINE_ROOT set "UE_ROOT=%UNREAL_ENGINE_ROOT%"
if defined UE_ROOT if not exist "!UE_ROOT!\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" (
  echo ERROR: UE_5_9_ROOT / UNREAL_ENGINE_ROOT is set to "!UE_ROOT!" but
  echo        Engine\Binaries\Win64\UnrealEditor-Cmd.exe is not there.
  echo        Point it at the UE_5.9 folder itself, or clear it to auto-detect.
  exit /b 3
)

if not defined UE_ROOT (
  for /f "tokens=2*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9" /v InstalledDirectory 2^>nul ^| find /I "InstalledDirectory"') do set "UE_ROOT=%%B"
)
if defined UE_ROOT if not exist "!UE_ROOT!\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" set "UE_ROOT="

if not defined UE_ROOT (
  for %%D in (
    "%ProgramFiles%\Epic Games\UE_5.9"
    "C:\Program Files\Epic Games\UE_5.9"
    "D:\Program Files\Epic Games\UE_5.9"
    "D:\Epic Games\UE_5.9"
    "E:\Epic Games\UE_5.9"
    "C:\UE_5.9"
    "D:\UE_5.9"
  ) do if not defined UE_ROOT if exist "%%~D\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" set "UE_ROOT=%%~D"
)

if not defined UE_ROOT (
  echo ERROR: could not find Unreal Engine 5.9 ^(UnrealEditor-Cmd.exe^).
  echo        Set it once and re-run, for example:
  echo            set UE_5_9_ROOT=C:\Program Files\Epic Games\UE_5.9
  echo        Do NOT point this at UE 5.3 - the project is 5.9.
  exit /b 3
)

set "UE_CMD=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"

rem Refuse a clearly wrong engine when Build.version is readable. Installed
rem builds ship Engine\Build\Build.version with MajorVersion/MinorVersion.
set "BUILD_VERSION=%UE_ROOT%\Engine\Build\Build.version"
if exist "%BUILD_VERSION%" (
  findstr /C:"MinorVersion" "%BUILD_VERSION%" | findstr /R /C:"9" >nul
  if errorlevel 1 (
    echo ERROR: "%UE_ROOT%" does not look like UE 5.9. Its Build.version says:
    type "%BUILD_VERSION%"
    exit /b 3
  )
)

rem ---- Log / report (fresh every run, so a stale success cannot pass) --------
set "OUT_DIR=%SCRIPT_DIR%output"
if not exist "%OUT_DIR%" mkdir "%OUT_DIR%"
set "LOG_FILE=%OUT_DIR%\blueprint-generator.log"
set "EVERTHAW_BP_REPORT=%OUT_DIR%\blueprint-generator-report.json"
if exist "%EVERTHAW_BP_REPORT%" del /q "%EVERTHAW_BP_REPORT%"

echo Everthaw Blueprint generator
echo   Engine : %UE_ROOT%
echo   Project: %PROJECT%
echo   Script : %PY_SCRIPT%
echo   Log    : %LOG_FILE%
echo   Report : %EVERTHAW_BP_REPORT%
if defined EVERTHAW_BP_DRY_RUN echo   Mode   : DRY RUN - no assets will be written
if defined EVERTHAW_BP_WITH_LEVELS echo   Levels : empty zone level shells WILL be created
echo.
echo Starting the editor headlessly. First run can take several minutes
echo ^(shader compile / asset registry^). Do not close this window.
echo.

rem Why -ExecutePythonScript and not -run=PythonScript:
rem   -run=PythonScript -Script="..." is the Python commandlet. UE 5.9's own
rem   Python plugin warns that editor subsystems may have no instance there
rem   (their module can load after the editor subsystems were created) and
rem   recommends "UnrealEditor-Cmd <project> -ExecutePythonScript=<script>
rem   -unattended -nullrhi", where the full editor starts first. Level
rem   creation needs LevelEditorSubsystem, so that is what we use.
rem   UE 5.9 also makes a failed -ExecutePythonScript exit with code 1.
rem Why -EnablePlugins:
rem   PythonScriptPlugin ("Python Editor Script Plugin") and
rem   EditorScriptingUtilities are both EnabledByDefault=false in 5.9.
rem   -EnablePlugins=A,B enables them for this run only, without editing the
rem   .uproject. If your install still refuses, enable both in
rem   Edit ^> Plugins, restart the editor, close it, and re-run this BAT.
rem Options travel by environment variable, not script arguments, so paths
rem with spaces cannot break the -ExecutePythonScript quoting.
"%UE_CMD%" "%PROJECT%" -ExecutePythonScript="%PY_SCRIPT%" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -unattended -nullrhi -nosplash -NoSound -stdout -FullStdOutLogOutput > "%LOG_FILE%" 2>&1
set "UE_EXIT=%ERRORLEVEL%"

echo ---- Generator output ^(from the editor log^) ----
findstr /C:"[EverthawBlueprints]" "%LOG_FILE%"
if errorlevel 1 echo ^(no generator lines in the log - the script probably never ran; see the log^)
echo ------------------------------------------------
echo Editor exit code: %UE_EXIT%

if not "%UE_EXIT%"=="0" (
  echo.
  echo FAILED: the editor exited with code %UE_EXIT%.
  echo Read "%LOG_FILE%" - search for Error, EverthawBlueprints, and Python.
  echo Common cause: the C++ module is not compiled yet. Build the project
  echo in Visual Studio ^(Development Editor / Win64^) first, then re-run.
  exit /b %UE_EXIT%
)
if not exist "%EVERTHAW_BP_REPORT%" (
  echo.
  echo FAILED: no report was written, so success cannot be confirmed.
  echo The script may not have run ^(plugin disabled?^). See "%LOG_FILE%".
  exit /b 4
)
findstr /C:"\"ok\": true" "%EVERTHAW_BP_REPORT%" >nul
if errorlevel 1 (
  echo.
  echo FAILED: the generator reported errors. Full report:
  type "%EVERTHAW_BP_REPORT%"
  exit /b 5
)

echo.
echo SUCCESS. Report: "%EVERTHAW_BP_REPORT%"
echo Next: open the project in UE 5.9 and look in Content\Everthaw\...
echo Remember: nothing is wired up automatically - the game still runs the
echo C++ classes until you change the defaults yourself ^(see docs\BLUEPRINTS.md^).
exit /b 0

:usage
echo Usage: Generate-Blueprints.bat [path\to\Everthaw.uproject] [/levels] [/dryrun]
echo See README.md in this folder.
exit /b 0

:usage_fail
echo Usage: Generate-Blueprints.bat [path\to\Everthaw.uproject] [/levels] [/dryrun]
exit /b 2
