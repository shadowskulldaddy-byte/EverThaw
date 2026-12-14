# Everthaw Blueprints — what is generated, what is not, and how to use them

> **Status: not yet run in a real editor.** This tooling was written on a
> machine with no Unreal Editor access. The Editor Python APIs were checked
> against the local UE 5.9 source (see "API evidence" below) and the generator
> logic is covered by mock-`unreal` unit tests, but **no Blueprint has been
> generated or verified in UE 5.9 yet**, and the C++ compile itself is also
> unverified. Treat the first run on the Windows laptop as the real test, and
> read the log/report it produces.
>
> No `.uasset` / `.umap` binaries are committed or hand-faked. Every asset is
> created, compiled and saved by the official editor on your machine. No Epic
> or Fab content is copied by this tool.

Tool: `Tools/BlueprintGenerator/` (`Generate-Blueprints.bat`,
`generate_blueprints.py`, `tests/`).

## The honest headline: these Blueprints are wrappers, and nothing uses them yet

Everthaw today is a C++ runtime-generated game:

- `Config/DefaultEngine.ini` sets `GlobalDefaultGameMode=/Script/Everthaw.EverthawGameMode`
  and the stock empty `/Engine/Maps/Entry` map.
- `AEverthawGameMode`'s constructor sets the **C++** pawn / controller / HUD
  classes, and `BeginPlay` builds the world and spawns the **C++**
  `AEverthawNPC` / `AEverthawEnemy` / `AEverthawPickup` / `AEverthawQuestActor`
  / `AEverthawCompanion` classes directly (`World->SpawnActor<AEverthawNPC>(...)`).
  There are currently no `TSubclassOf<...>` properties for the editor to point
  at a Blueprint.

So generating Blueprints changes **nothing** about how the game plays. What you
get is the editor-side starting point: real, compiling Blueprint subclasses you
can open, inspect inherited `EditAnywhere`/`BlueprintReadWrite` properties on,
add components/graphs to, and place in a level by hand. Making the running game
actually spawn them is a later C++ change (add editable class properties to the
game mode, default them to the C++ classes, spawn those instead) plus a project
-settings change — deliberately **not** done by this tool, because it would mean
editing `Source/` and `Config/` and betting the first playable build on assets
nobody has opened yet.

## What gets generated

Classes are discovered at runtime with `unreal.load_class(None, "/Script/Everthaw.<Name>")`
— never assumed loaded — but every class below is **expected**: all of them
exist in `Source/Everthaw/` and are `UCLASS(Blueprintable)`, including
`AEverthawCharacter`, `AEverthawHUD`, `UEverthawSaveGame` and
`UEverthawGameDataAsset` (verified from the headers; `AEverthawActorBase` is
`Abstract, Blueprintable`).

| Asset | Parent C++ class | If the class is missing |
|---|---|---|
| `/Game/Everthaw/Blueprints/Core/BP_EverthawGameMode` | `AEverthawGameMode` | **error, run fails** |
| `/Game/Everthaw/Blueprints/Core/BP_EverthawPlayerController` | `AEverthawPlayerController` | **error, run fails** |
| `/Game/Everthaw/Blueprints/Core/BP_EverthawHUD` | `AEverthawHUD` | **error, run fails** |
| `/Game/Everthaw/Blueprints/Characters/BP_EverthawCharacter` | `AEverthawCharacter` | **error, run fails** |
| `/Game/Everthaw/Blueprints/Characters/BP_EverthawNPC` | `AEverthawNPC` | **error, run fails** |
| `/Game/Everthaw/Blueprints/Characters/BP_EverthawEnemy` | `AEverthawEnemy` | **error, run fails** |
| `/Game/Everthaw/Blueprints/Characters/BP_EverthawCompanion` | `AEverthawCompanion` | **error, run fails** |
| `/Game/Everthaw/Blueprints/Gameplay/BP_EverthawPickup` | `AEverthawPickup` | **error, run fails** |
| `/Game/Everthaw/Blueprints/Gameplay/BP_EverthawQuestActor` | `AEverthawQuestActor` | **error, run fails** |
| `/Game/Everthaw/Data/DA_EverthawGameData` | `UEverthawGameDataAsset` (instance, not a Blueprint) | **error, run fails** |

Failing hard on any miss is intentional: since all of these classes are in
`Source/Everthaw/`, "not found" means the module did not compile, is stale, or
is not loaded, and quietly producing half a set would hide that. Other assets
in the same run may still be created, but the report is not ok and the BAT
exits non-zero.

Notes on individual assets:

- **New Blueprints are empty subclasses.** No graph nodes, variables,
  components, meshes or default-value changes are added — the editor's own
  `BlueprintFactory` result, compiled and saved. Inherited C++ components and
  properties are whatever the C++ class defines.
- **`DA_EverthawGameData` comes out already populated, but nothing reads it.**
  `UEverthawGameDataAsset` (`UCLASS(Blueprintable)`, a `UDataAsset`) auto-fills
  `Zones`, `Contracts`, `Classes`, `FactionNames` and `EndingNames` in its C++
  constructor from the same `EverthawData` tables the runtime plays from, so
  the generator sets no properties at all. The runtime does **not** read the
  asset back — no other C++ file references the class — so editing it changes
  an editor-facing mirror, not gameplay. And because existing assets are left
  untouched, an old copy goes **stale** when the C++ tables change: delete it
  in the Content Browser and re-run to refresh it.
- **`AEverthawActorBase` gets no Blueprint** — it is `Abstract`; the five
  concrete actors are the useful bases.
- **`UEverthawSaveGame` gets no Blueprint on purpose.** The save code creates
  that exact C++ class, so a Blueprint child would never be written or loaded.
- **Blueprintability should not be the blocker.** Every generated parent is
  explicitly `UCLASS(Blueprintable)` in the headers, so if `create_asset`
  still returns `None`, suspect a stale/uncompiled module, a read-only
  `Content\`, or a same-named asset on disk that the asset registry has not
  picked up — and read the log.

### Optional: empty zone levels (`/levels`, off by default)

`/Game/Everthaw/Maps/L_Solmere`, `L_MeltwaterShallows`, `L_Glasswood`,
`L_GraveyardOfPausedWars`, `L_SunkenCountingHouse`, `L_CinderfallTerraces`,
`L_HowlingTollway`, `L_UpsideDownMarket`, `L_SaltCathedral`,
`L_FrostlineFrontier` — the ten zones in `Content/Data/EverthawData.json`.

These are **completely empty** plain (non-World-Partition) levels: no actors,
lighting, floor, `PlayerStart`, or game-mode override, and they are **not** set
as default/startup maps. Be aware that if you press Play in one, the C++ game
mode will still build the whole runtime world in it, because `BeginPlay` does
that unconditionally. They are authoring shells for later, which is why they
are opt-in. Creating a level also switches the editor's current level, so this
runs last and only makes sense in the headless BAT run.

### Idempotency / safety

- An asset that already exists is **left exactly as it is** — not overwritten,
  recompiled, re-saved or deleted. Your editor edits survive re-runs.
- For an existing Blueprint the parent class is checked
  (`BlueprintEditorLibrary.get_blueprint_parent_class`) when available; a
  mismatch is an **error**, never an automatic reparent.
- A Blueprint that fails to compile is reported and **not saved**.
- Nothing edits the `.uproject`, `Config/`, `Source/`, project settings or
  default maps. Plugins are enabled for the single headless run only.
- Every run writes `Tools/BlueprintGenerator/output/blueprint-generator.log`
  and `...-report.json`; the BAT deletes the old report first and fails if the
  new one is missing or not `"ok": true`.

## What is NOT generated, and the manual editor steps

| Thing | Why not scripted | Do it by hand |
|---|---|---|
| UMG widgets (menus, health bar, inventory) | The HUD is `AHUD`/Canvas C++, and `Everthaw.Build.cs` does not even depend on UMG. UE 5.9 has a `WidgetBlueprintFactory`, but that only makes an empty shell; building a real widget tree, anchors, bindings and fonts from Editor Python is not reliable, and an empty `WBP_` that nothing displays would just look like progress. | Decide first whether menus move to UMG at all (that is a C++ + `Build.cs` change). Then: Content Browser → right-click → User Interface → Widget Blueprint, design it, and have C++/the controller create and add it to the viewport. |
| Materials / material instances | Runtime visuals use stock basic shapes tinted in C++. Scripted material graphs would be guesswork about art direction. | Content Browser → Material, build the graph, then assign it on the Blueprint's mesh component (once Blueprints are actually spawned) or in C++. |
| Animation Blueprints, skeletons, meshes | There are no skeletal meshes in the project to animate. | Import/author a mesh first, then right-click it → Create → Anim Blueprint; set it on `BP_EverthawCharacter`'s mesh. |
| Blueprint graph logic | Gameplay lives in C++; auto-generated nodes would be a second, divergent implementation. | Open a Blueprint and add event-graph logic against the `BlueprintCallable` C++ functions (e.g. in `EverthawActors.h`). Remember it only runs for actors of that Blueprint class. |
| Level content, lighting, landscape, navmesh, `PlayerStart` | Zones are built in C++ at runtime; scripting authored level dressing is a design task, not a generator task. | Open an `L_...` shell, place actors/lighting, and only then talk about shrinking the C++ builder. |
| Wiring Blueprints into the game | Needs `Source/` + `Config/` changes (see headline above). | See "Making the game use them" below. |
| Input actions / Enhanced Input | Input is polled key state in C++; no Enhanced Input dependency. | A deliberate C++ migration, not an asset drop. |

## Build order — exact laptop steps

Windows, Unreal Engine **5.9** (never 5.3 for this project).

1. **Close Unreal Editor** for Everthaw if it is open. Two editors on one
   project will fight over assets and locks.
2. **Compile the C++ first.** Blueprints cannot subclass classes that do not
   exist yet. Either open `Unreal\Everthaw\Everthaw.uproject` in UE 5.9 and
   accept the "missing modules, rebuild?" prompt, or right-click the
   `.uproject` → *Generate Visual Studio project files*, open the `.sln`, and
   build **Development Editor / Win64**. Fix compile errors before going
   further — this step is itself unverified, so expect it to be where the real
   work is.
3. **Plugins:** you should not need to do anything. `PythonScriptPlugin`
   ("Python Editor Script Plugin") and `EditorScriptingUtilities` are both
   `EnabledByDefault: false` in 5.9, and the BAT passes
   `-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities` for that run
   only, without touching the `.uproject`. If the log says the script never ran
   or a plugin/module could not be loaded, do it the manual way instead: open
   the project → **Edit → Plugins** → enable **Python Editor Script Plugin**
   and **Editor Scripting Utilities** → restart the editor → close it → re-run
   the BAT. (That edits the `.uproject`; that is your call to commit or not.)
4. **Dry run first** (optional but cheap):
   `Tools\BlueprintGenerator\Generate-Blueprints.bat /dryrun`
5. **Real run:** `Tools\BlueprintGenerator\Generate-Blueprints.bat`
   Add `/levels` only if you want the empty zone shells. Pass a project path if
   the repo layout differs:
   `Generate-Blueprints.bat "C:\path\to\Everthaw.uproject"`.
   First run can take several minutes (shader compile, asset registry).
6. **Read the result.** The BAT prints the `[EverthawBlueprints]` lines and
   exits non-zero on any failure. Full detail:
   `Tools\BlueprintGenerator\output\blueprint-generator-report.json` and
   `blueprint-generator.log`.
7. **Open the project in UE 5.9** and look in `Content\Everthaw\Blueprints\...`.
   Open each Blueprint, check the parent class in the top-right, hit
   **Compile**, and confirm no errors. That visual check is the verification
   this tool could not do.
8. **Decide about source control.** Generated `.uasset`/`.umap` files are
   binary; commit them deliberately (ideally with Git LFS) or regenerate them
   per machine. This tool does not push anything.

Re-running is safe: existing assets are reported as `existing` and untouched,
so re-run after new C++ classes land to pick up just the new ones.

### Running the script by hand inside the editor

With both plugins enabled: **Tools → Execute Python Script…**, or in the
Python console:

```python
exec(open(r"C:\path\to\Tools\BlueprintGenerator\generate_blueprints.py").read())
```

Prefer the BAT: it gives you the log, the report, and a real exit code. Do not
use `--with-levels` interactively unless you are happy for your current level
to be switched ten times.

## Making the game use them (later, not this tool)

In rough order, each step testable on its own:

1. C++: add `EditAnywhere` `TSubclassOf<AEverthawNPC>` (etc.) properties to
   `AEverthawGameMode`, defaulted in the constructor to the C++ classes, and
   spawn those properties instead of the hard-coded classes. Null-check and
   fall back to the C++ class so a missing asset can never break the game.
2. Open `BP_EverthawGameMode` and set those properties to the `BP_` actors, and
   set Default Pawn / Player Controller / HUD class to the `BP_` versions.
   Note the C++ constructor assignments are defaults the Blueprint can override.
3. Only then point the project at it: **Edit → Project Settings → Maps &
   Modes → Default GameMode = `BP_EverthawGameMode`** (this rewrites
   `Config/DefaultEngine.ini`), play-test, and keep the C++ path one setting
   away if something looks wrong.
4. Levels last: authored zone levels mean teaching the C++ builder not to
   rebuild the world in them, plus travel/streaming. That is a design change,
   not a settings flip.

## Troubleshooting

| Symptom | Likely cause / fix |
|---|---|
| `could not find Unreal Engine 5.9` | Non-standard install path. `set UE_5_9_ROOT=C:\Program Files\Epic Games\UE_5.9` (the folder containing `Engine\`) and re-run. |
| `does not look like UE 5.9` | `UE_5_9_ROOT`/`UNREAL_ENGINE_ROOT` points at 5.3 or another install. Fix it; do not generate 5.9 project assets with 5.3. |
| Any expected class `not found` | C++ not compiled, compile failed, the build is stale (e.g. built before `EverthawActors.h` / `EverthawGameDataAsset.h`), or the module failed to load. All of these classes exist in `Source\Everthaw\` and are required, so rebuild Development Editor and read the log for module errors. |
| `DA_EverthawGameData` looks out of date | Existing assets are never refreshed. Delete it in the Content Browser and re-run; the C++ constructor will refill it from the current tables. Gameplay is unaffected either way — the runtime never reads it. |
| `create_asset returned None` | All parents are `UCLASS(Blueprintable)`, so suspect a stale module, read-only `Content\`, or a same-named asset on disk but not in the asset registry. Check the folder on disk and the log. |
| `compile_blueprint returned False` | Open the Blueprint and read Compiler Results. The asset was not saved, so fix the C++ and re-run. |
| No `[EverthawBlueprints]` lines / no report | Script never ran: plugin not enabled or failed to load, or the editor died during startup. Enable both plugins manually (step 3) and check the top of the log. |
| `unreal.EditorAssetLibrary is missing` | Editor Scripting Utilities not loaded. Same fix. |
| `no LevelEditorSubsystem` | You ran it as a commandlet (`-run=PythonScript`) instead of the BAT. Use the BAT. |
| Editor asks to rebuild modules / hangs on first run | Compile in Visual Studio first (step 2); `-unattended` will not answer dialogs for you. Shader compiling on a first run is normal. |
| Assets exist but the game ignores my Blueprint edits | Expected today — see the headline. The runtime spawns C++ classes. |
| Something looks wrong and you want a clean slate | Delete the generated assets in the Content Browser (or `Content\Everthaw\Blueprints` etc. with the editor closed) and re-run. The generator never deletes anything itself. |

## API evidence (UE 5.9 local source, inspected read-only)

Checked in the partial UE 5.9 source tree (`Engine/Build/Build.version`:
5.9.0). No Epic code or assets were copied into this repo; these are the API
names/signatures relied on.

- `unreal.load_class(outer, name, type=...)` — Python plugin `PyCore.cpp`
  method table (`load_class`, alongside `load_object` / `find_object`).
- `unreal.AssetToolsHelpers.get_asset_tools()` — `UAssetToolsHelpers::GetAssetTools`,
  `BlueprintCallable`, in `AssetTools/Public/IAssetTools.h`.
- `AssetTools.create_asset(asset_name, package_path, asset_class, factory, ...)`
  — `IAssetTools::CreateAsset(FString, FString, UClass*, UFactory*, FName, bool)`,
  `BlueprintCallable`. Its implementation calls `Factory->FactoryCreateNew`
  directly and does **not** call `ConfigureProperties()` (so no class-picker
  dialog, and a preset `parent_class` is honoured); with no factory it creates
  a plain instance of `asset_class` (the data-asset path).
- `unreal.BlueprintFactory()` + `set_editor_property("parent_class", cls)` —
  `UBlueprintFactory::ParentClass` (`EditAnywhere`); `FactoryCreateNew`
  returns `nullptr` if the parent is null or `CanCreateBlueprintOfClass`
  fails. UE 5.9's own Python regression test uses exactly this sequence, then
  `BlueprintEditorLibrary.compile_blueprint` / `generated_class`, then
  `EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)`.
- `BlueprintEditorLibrary.compile_blueprint` (returns `bool` in 5.9),
  `generated_class`, `get_blueprint_parent_class` — `BlueprintEditorLibrary.h`.
- `EditorAssetLibrary.does_asset_exist / load_asset / save_asset` —
  `EditorScriptingUtilities/Public/EditorAssetLibrary.h`.
- `unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)`,
  `new_level(asset_path, bIsPartitionedWorld=false)`, `save_current_level()` —
  `LevelEditor/Public/LevelEditorSubsystem.h`, and exercised by that same
  5.9 Python regression test.
- Invocation: `UPythonScriptCommandlet` is `-run=PythonScript -Script="..."`,
  but the Python plugin itself warns editor subsystems may have no instance
  under `-run=pythonscript` and recommends
  `UnrealEditor-Cmd <project> -ExecutePythonScript=<script> -unattended -nullrhi`.
  `-ExecutePythonScript=` is parsed by the editor Python executer (quoted paths
  with spaces supported; it refuses to run inside a commandlet), and in 5.9 a
  failed script — uncaught exception or non-zero `sys.exit` — exits the process
  with code 1. The BAT relies on that, plus the JSON report.
- Plugins: `PythonScriptPlugin.uplugin` ("Python Editor Script Plugin") and
  `EditorScriptingUtilities.uplugin` are both `EnabledByDefault: false`;
  `-EnablePlugins=` takes a comma-separated list (`PluginManager.cpp`).
- Blueprintability: `FKismetEditorUtilities::CanCreateBlueprintOfClass` uses
  hierarchical `IsBlueprintBase` metadata; `AActor`, `AGameModeBase`, `AHUD`
  and `USaveGame` are `Blueprintable`.

Not verified from source: the Epic Games Launcher registry key
(`HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9` / `InstalledDirectory`) and the
common install paths in the BAT are launcher conventions, which is why the BAT
also accepts `UE_5_9_ROOT` and checks that `UnrealEditor-Cmd.exe` really exists
before using any candidate. Whether `-EnablePlugins` is sufficient on an
installed (precompiled) 5.9 build, versus needing the plugins enabled in the
`.uproject`, is also unproven — hence the manual fallback in step 3.

## Tests

`Tools/BlueprintGenerator/tests/test_generate_blueprints.py` — 16 mock-`unreal`
unit tests: class-path/asset-path rules, all-expected-classes-required
failure (gameplay actors and the data asset included), constructor-filled
data-asset reporting, idempotent second run touching nothing, wrong-parent
detection, create/compile failures not being saved, dry run writing nothing,
levels opt-in/last/non-partitioned, missing subsystem/API errors, report file,
unknown arguments, and `load_class` raising. Run with
`python -m unittest discover -s tests -v` from `Tools/BlueprintGenerator`.
They prove the logic, **not** an editor run.
