# Everthaw Blueprint Generator

Creates Everthaw's Blueprint assets with the **official Unreal Engine 5.9
editor** (Editor Python). It does not hand-write `.uasset`/`.umap` binaries,
copy Epic/Fab content, edit `Source/`, `Config/` or the `.uproject`, or push
anything to GitHub.

**Not yet run in a real editor** — it was written without editor access, with
APIs checked against UE 5.9 source and logic covered by mock tests. The first
run on the Windows laptop is the real test. Full detail, caveats and
troubleshooting: [`../../docs/BLUEPRINTS.md`](../../docs/BLUEPRINTS.md).

## Quick start (Windows, UE 5.9 — never 5.3)

1. Close Unreal Editor for Everthaw.
2. **Compile the C++ first**: open `Unreal\Everthaw\Everthaw.uproject` in UE 5.9
   and accept the rebuild prompt, or build **Development Editor / Win64** in
   Visual Studio. Blueprints cannot subclass classes that do not exist yet.
3. Run:

   ```bat
   Generate-Blueprints.bat /dryrun
   Generate-Blueprints.bat
   ```

4. Open the project and check `Content\Everthaw\Blueprints\...` — open each
   Blueprint, confirm the parent class, Compile.

Plugins: nothing to do normally. The BAT passes
`-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities` for that run only
(both are off by default in 5.9). If the log shows the script never ran, enable
**Python Editor Script Plugin** and **Editor Scripting Utilities** in
Edit → Plugins, restart, close the editor, and re-run.

## Usage

```bat
Generate-Blueprints.bat [path\to\Everthaw.uproject] [/levels] [/dryrun]
```

- No project path → `..\..\Unreal\Everthaw\Everthaw.uproject`
- `/levels` → also create **empty** zone level shells in `/Game/Everthaw/Maps`
  (off by default; they are not default maps and the C++ game mode still builds
  the runtime world in them)
- `/dryrun` → report only, write no assets
- All expected C++ classes are required: if discovery misses any of them the
  run fails instead of skipping it (that means a stale/uncompiled module)

Engine lookup, first hit that really contains
`Engine\Binaries\Win64\UnrealEditor-Cmd.exe`: `UE_5_9_ROOT`,
`UNREAL_ENGINE_ROOT`, the launcher registry key for 5.9, then common
`Epic Games\UE_5.9` paths. If it cannot find your install:

```bat
set UE_5_9_ROOT=C:\Program Files\Epic Games\UE_5.9
Generate-Blueprints.bat
```

Output: `output\blueprint-generator.log` and
`output\blueprint-generator-report.json`. The BAT fails closed — missing
engine/project, non-zero editor exit code, or a missing/not-ok report all exit
non-zero.

## What you get

Empty, compiling Blueprint subclasses (discovered at runtime, never assumed):
`BP_EverthawGameMode`, `BP_EverthawPlayerController`, `BP_EverthawHUD`,
`BP_EverthawCharacter`, `BP_EverthawNPC`, `BP_EverthawEnemy`,
`BP_EverthawCompanion`, `BP_EverthawPickup` and `BP_EverthawQuestActor` — all
of those C++ classes exist and are `UCLASS(Blueprintable)`, and a miss fails
the run — plus `DA_EverthawGameData`, whose C++ constructor auto-fills zones,
contracts, classes, factions and endings from the `EverthawData` tables. The
runtime does not read that asset back; it is an editor-facing mirror.

Re-running is safe: existing assets are left completely untouched.

**Nothing is wired up.** The game still runs and spawns the C++ classes, so
Blueprint edits will not show in Play until the C++ gains editable class
properties and the defaults are changed deliberately. No UMG, materials,
animation, meshes, graph logic or level content is generated. See
`docs/BLUEPRINTS.md` for why, and for the manual steps.

## Files

| File | What |
|---|---|
| `Generate-Blueprints.bat` | Finds UE 5.9, runs `UnrealEditor-Cmd … -ExecutePythonScript=… -unattended -nullrhi`, logs, fail-closed |
| `generate_blueprints.py` | Editor Python generator (also runnable from the editor's Python console) |
| `tests/test_generate_blueprints.py` | Mock-`unreal` unit tests for the logic |
| `output/` | Log + JSON report per run (git-ignored) |

Why `-ExecutePythonScript` and not the `-run=PythonScript` commandlet: UE 5.9's
Python plugin warns editor subsystems may have no instance under the
commandlet and recommends the full-editor form; level creation needs
`LevelEditorSubsystem`. In 5.9 a failed script also exits the process with
code 1, which the BAT checks.

## Tests

```bat
python -m unittest discover -s tests -v
```

16 tests, no Unreal needed. They prove discovery, required-class failure rules, idempotency,
paths and reporting against a fake `unreal` module — not an editor run.
