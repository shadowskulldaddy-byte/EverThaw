"""Generate Everthaw Blueprint assets inside the official Unreal Editor.

Run this ONLY with Unreal Engine 5.9's Editor Python (see README.md and
Generate-Blueprints.bat in this folder). It is not a standalone script and
it never hand-writes .uasset/.umap binaries: every asset is created, compiled
and saved by the editor itself through documented Editor Python APIs.

Behaviour
---------
* Discovers each C++ class at runtime with ``unreal.load_class``. Nothing is
  assumed to exist.
* Every class listed below is EXPECTED and REQUIRED: the core classes, the
  five gameplay actors, and UEverthawGameDataAsset all exist in Source/Everthaw
  and are UCLASS(Blueprintable) (verified from the headers). If discovery
  misses one, that asset is reported as an error and the run fails -- nothing
  is silently skipped or invented -- because that almost always means the C++
  module did not compile, is stale, or is not loaded.
* Idempotent: an asset that already exists is left exactly as it is (your
  editor edits are never overwritten, recompiled or re-saved). For an
  existing Blueprint the parent class is checked when the editor exposes it,
  and a mismatch is reported as an error instead of being "fixed" silently.
* Empty zone levels are OFF by default (``--with-levels`` /
  EVERTHAW_BP_WITH_LEVELS=1). Creating a level switches the editor's current
  level, and Everthaw currently builds its world at runtime, so empty map
  shells are an authoring convenience, not part of the playable slice.
* No UMG widgets, materials, animation or mesh assets are generated. See
  docs/BLUEPRINTS.md for why, and for the manual editor steps.

A JSON report is written when EVERTHAW_BP_REPORT points at a file path (the
BAT sets this and fails closed if the report is missing or not ok).

Exit behaviour: on failure this raises SystemExit(1) after logging a summary.
UE 5.9's -ExecutePythonScript runner turns an uncaught exception / non-zero
sys.exit into process exit code 1.
"""

import json
import os
import sys

# --------------------------------------------------------------------------
# What to generate. Pure data, so the unit tests can check it without Unreal.
# --------------------------------------------------------------------------

MODULE = "Everthaw"
ROOT = "/Game/Everthaw"


def script_class_path(cpp_name):
    """'/Script/Everthaw.EverthawGameMode' for 'AEverthawGameMode'.

    Unreal reflection names drop the A/U/F/E prefix of the C++ class name.
    Only strip a prefix when the next letter is upper case, so a class that
    genuinely starts with e.g. 'A' followed by lowercase is left alone.
    """
    name = cpp_name
    if len(name) > 2 and name[0] in "AUFE" and name[1].isupper():
        name = name[1:]
    return "/Script/{0}.{1}".format(MODULE, name)


class BlueprintSpec(object):
    def __init__(self, cpp_name, package_path, asset_name, required, purpose):
        self.cpp_name = cpp_name
        self.package_path = package_path
        self.asset_name = asset_name
        self.required = required
        self.purpose = purpose

    @property
    def class_path(self):
        return script_class_path(self.cpp_name)

    @property
    def asset_path(self):
        return "{0}/{1}".format(self.package_path, self.asset_name)


BLUEPRINT_SPECS = [
    # --- Core. All specs here are required; see the module docstring. ---
    BlueprintSpec(
        "AEverthawGameMode", ROOT + "/Blueprints/Core", "BP_EverthawGameMode", True,
        "Game mode wrapper. NOTE: not wired in by this tool - DefaultEngine.ini "
        "still points at the C++ class, and the C++ constructor still sets the "
        "C++ pawn/controller/HUD classes."),
    BlueprintSpec(
        "AEverthawPlayerController", ROOT + "/Blueprints/Core",
        "BP_EverthawPlayerController", True,
        "Player controller wrapper (screens, quest state, input polling)."),
    BlueprintSpec(
        "AEverthawHUD", ROOT + "/Blueprints/Core", "BP_EverthawHUD", True,
        "Canvas HUD wrapper. This is AHUD, not UMG - there is no widget tree."),
    BlueprintSpec(
        "AEverthawCharacter", ROOT + "/Blueprints/Characters",
        "BP_EverthawCharacter", True,
        "Player character wrapper - the place to later attach a real mesh, "
        "animation Blueprint and camera tweaks in the editor."),
    # --- Gameplay actors (EverthawActors.h, all Blueprintable). ---
    BlueprintSpec(
        "AEverthawNPC", ROOT + "/Blueprints/Characters", "BP_EverthawNPC", True,
        "NPC base wrapper; duplicate/child it per named NPC in the editor."),
    BlueprintSpec(
        "AEverthawEnemy", ROOT + "/Blueprints/Characters", "BP_EverthawEnemy", True,
        "Enemy base wrapper; child it per enemy type."),
    BlueprintSpec(
        "AEverthawCompanion", ROOT + "/Blueprints/Characters",
        "BP_EverthawCompanion", True,
        "Companion base wrapper."),
    BlueprintSpec(
        "AEverthawPickup", ROOT + "/Blueprints/Gameplay", "BP_EverthawPickup", True,
        "Pickup base wrapper."),
    BlueprintSpec(
        "AEverthawQuestActor", ROOT + "/Blueprints/Gameplay",
        "BP_EverthawQuestActor", True,
        "Quest actor / objective base wrapper (e.g. tide lanterns)."),
]

# UEverthawSaveGame is deliberately NOT given a Blueprint: the C++ save code
# creates that exact class, so a Blueprint child would never be loaded and
# would only mislead. See docs/BLUEPRINTS.md.

DATA_ASSET_SPEC = BlueprintSpec(
    "UEverthawGameDataAsset", ROOT + "/Data", "DA_EverthawGameData", True,
    "Single data-asset instance. This tool sets no properties: the C++ "
    "constructor auto-fills Zones, Contracts, Classes, FactionNames and "
    "EndingNames from the EverthawData tables, so a freshly created asset is "
    "already populated. The runtime does NOT read it back - it is an "
    "editor-facing mirror, and an existing copy is not refreshed on re-runs.")

# Zone display names as they appear in Content/Data/EverthawData.json, paired
# with a stable, ASCII map asset name. Empty shells only, opt-in.
ZONE_LEVELS = [
    ("Solmere, the Purchased Summer", "L_Solmere"),
    ("The Meltwater Shallows", "L_MeltwaterShallows"),
    ("The Glasswood", "L_Glasswood"),
    ("Graveyard of Paused Wars", "L_GraveyardOfPausedWars"),
    ("The Sunken Counting-House", "L_SunkenCountingHouse"),
    ("Cinderfall Terraces", "L_CinderfallTerraces"),
    ("The Howling Tollway", "L_HowlingTollway"),
    ("The Upside-Down Market", "L_UpsideDownMarket"),
    ("The Salt Cathedral", "L_SaltCathedral"),
    ("The Frostline Frontier", "L_FrostlineFrontier"),
]
MAPS_PATH = ROOT + "/Maps"


# --------------------------------------------------------------------------
# Options: argv when run by hand, environment when run from the BAT (which
# avoids fragile quoting of script arguments through -ExecutePythonScript).
# --------------------------------------------------------------------------

def _env_flag(env, name):
    return str(env.get(name, "")).strip().lower() in ("1", "true", "yes", "on")


def parse_options(argv=None, env=None):
    argv = list(sys.argv[1:] if argv is None else argv)
    env = os.environ if env is None else env
    known = {"--with-levels", "--dry-run"}
    unknown = [a for a in argv if a.startswith("-") and a not in known]
    return {
        "with_levels": "--with-levels" in argv or _env_flag(env, "EVERTHAW_BP_WITH_LEVELS"),
        "dry_run": "--dry-run" in argv or _env_flag(env, "EVERTHAW_BP_DRY_RUN"),
        "report_path": env.get("EVERTHAW_BP_REPORT") or None,
        "unknown_args": unknown,
    }


# --------------------------------------------------------------------------
# Generator. `ue` is the `unreal` module (injected so tests can mock it).
# --------------------------------------------------------------------------

class Generator(object):
    def __init__(self, ue, options=None):
        self.ue = ue
        self.options = options or parse_options([], {})
        self.results = []   # dicts: kind, name, asset_path, status, detail
        self.errors = []

    # -- logging / bookkeeping --------------------------------------------
    def log(self, message):
        self.ue.log("[EverthawBlueprints] " + message)

    def warn(self, message):
        getattr(self.ue, "log_warning", self.ue.log)("[EverthawBlueprints] " + message)

    def record(self, kind, name, asset_path, status, detail=""):
        entry = {"kind": kind, "name": name, "asset_path": asset_path,
                 "status": status, "detail": detail}
        self.results.append(entry)
        line = "{0} {1} -> {2}{3}".format(
            status.upper(), name, asset_path, (" (" + detail + ")") if detail else "")
        (self.warn if status in ("skipped", "error") else self.log)(line)
        if status == "error":
            self.errors.append(line)
        return entry

    # -- editor primitives -------------------------------------------------
    def asset_tools(self):
        tools = self.ue.AssetToolsHelpers.get_asset_tools()
        if tools is None:
            raise RuntimeError("unreal.AssetToolsHelpers.get_asset_tools() returned None")
        return tools

    def exists(self, asset_path):
        return bool(self.ue.EditorAssetLibrary.does_asset_exist(asset_path))

    def discover_class(self, spec):
        """Return the UClass, or None. Never raises for a simply-missing class."""
        try:
            cls = self.ue.load_class(None, spec.class_path)
        except Exception as exc:  # editor may raise instead of returning None
            self.warn("load_class({0}) raised: {1}".format(spec.class_path, exc))
            return None
        return cls

    def _class_label(self, cls):
        if cls is None:
            return "None"
        for attr in ("get_path_name", "get_name"):
            fn = getattr(cls, attr, None)
            if callable(fn):
                try:
                    return str(fn())
                except Exception:
                    pass
        return str(cls)

    def _same_class(self, a, b):
        if a is b:
            return True
        la, lb = self._class_label(a), self._class_label(b)
        return bool(la) and la == lb

    def save(self, asset_path):
        # only_if_is_dirty=False: a just-created asset must reach disk even if
        # the editor does not consider the package dirty.
        ok = self.ue.EditorAssetLibrary.save_asset(asset_path, only_if_is_dirty=False)
        if not ok:
            raise RuntimeError("EditorAssetLibrary.save_asset({0}) returned False"
                               .format(asset_path))

    # -- one Blueprint ------------------------------------------------------
    def ensure_blueprint(self, spec):
        cls = self.discover_class(spec)
        if cls is None:
            missing = ("C++ class {0} ({1}) not found - is the Everthaw module "
                       "compiled and loaded?".format(spec.cpp_name, spec.class_path))
            if spec.required:
                return self.record("blueprint", spec.cpp_name, spec.asset_path,
                                   "error", missing)
            return self.record("blueprint", spec.cpp_name, spec.asset_path,
                               "skipped", missing + " Optional, so skipped.")

        if self.exists(spec.asset_path):
            return self._check_existing_blueprint(spec, cls)

        if self.options["dry_run"]:
            return self.record("blueprint", spec.cpp_name, spec.asset_path,
                               "would-create", "dry run, nothing written")

        factory = self.ue.BlueprintFactory()
        factory.set_editor_property("parent_class", cls)
        # Synchronous AssetTools.create_asset does not call the factory's
        # ConfigureProperties(), so no class-picker dialog appears and the
        # parent_class set above is the one used.
        blueprint = self.asset_tools().create_asset(
            spec.asset_name, spec.package_path, None, factory)
        if blueprint is None:
            return self.record(
                "blueprint", spec.cpp_name, spec.asset_path, "error",
                "AssetTools.create_asset returned None. Usual causes: the class "
                "is not Blueprintable, the path is not writable, or an asset of "
                "that name exists but is not in the asset registry yet.")

        library = self.ue.BlueprintEditorLibrary
        compiled = library.compile_blueprint(blueprint)
        if compiled is False:
            return self.record("blueprint", spec.cpp_name, spec.asset_path, "error",
                               "BlueprintEditorLibrary.compile_blueprint returned "
                               "False - open it in the editor and read the compiler "
                               "results. The unsaved asset was left in memory only.")
        generated = library.generated_class(blueprint)
        if generated is None:
            return self.record("blueprint", spec.cpp_name, spec.asset_path, "error",
                               "no generated class after compile")
        self.save(spec.asset_path)
        return self.record("blueprint", spec.cpp_name, spec.asset_path, "created",
                           "generated class " + self._class_label(generated))

    def _check_existing_blueprint(self, spec, cls):
        """Leave existing work alone; only verify the parent if we can."""
        library = getattr(self.ue, "BlueprintEditorLibrary", None)
        getter = getattr(library, "get_blueprint_parent_class", None) if library else None
        if getter is None:
            return self.record("blueprint", spec.cpp_name, spec.asset_path, "existing",
                               "left untouched; parent check unavailable in this editor")
        try:
            asset = self.ue.EditorAssetLibrary.load_asset(spec.asset_path)
            parent = getter(asset) if asset is not None else None
        except Exception as exc:
            return self.record("blueprint", spec.cpp_name, spec.asset_path, "existing",
                               "left untouched; parent check failed: {0}".format(exc))
        if parent is not None and not self._same_class(parent, cls):
            return self.record(
                "blueprint", spec.cpp_name, spec.asset_path, "error",
                "already exists but its parent is {0}, expected {1}. Nothing was "
                "changed - rename or reparent it in the editor yourself if that "
                "is really what you want.".format(self._class_label(parent),
                                                  spec.class_path))
        return self.record("blueprint", spec.cpp_name, spec.asset_path, "existing",
                           "left untouched")

    # -- data asset ---------------------------------------------------------
    def ensure_data_asset(self, spec=DATA_ASSET_SPEC):
        cls = self.discover_class(spec)
        if cls is None:
            missing = ("C++ class {0} ({1}) not found".format(spec.cpp_name,
                                                               spec.class_path))
            status = "error" if spec.required else "skipped"
            return self.record("data-asset", spec.cpp_name, spec.asset_path, status,
                               missing + ("; no data asset created." if status == "skipped"
                                          else "."))
        if self.exists(spec.asset_path):
            return self.record("data-asset", spec.cpp_name, spec.asset_path, "existing",
                               "left untouched; may be stale if the C++ tables changed - "
                               "delete it in the editor and re-run to refresh)")
        if self.options["dry_run"]:
            return self.record("data-asset", spec.cpp_name, spec.asset_path,
                               "would-create", "dry run, nothing written")
        # No factory: AssetTools creates a plain instance of the class.
        asset = self.asset_tools().create_asset(
            spec.asset_name, spec.package_path, cls, None)
        if asset is None:
            return self.record("data-asset", spec.cpp_name, spec.asset_path, "error",
                               "AssetTools.create_asset returned None (abstract class?)")
        self.save(spec.asset_path)
        return self.record("data-asset", spec.cpp_name, spec.asset_path, "created",
                           "constructor-filled mirror of the C++ EverthawData tables; "
                           "the runtime does not read it back")

    # -- empty zone levels (opt-in, last: this switches the current level) --
    def ensure_levels(self):
        subsystem = self.ue.get_editor_subsystem(self.ue.LevelEditorSubsystem)
        if subsystem is None:
            self.record("level", "LevelEditorSubsystem", MAPS_PATH, "error",
                        "no LevelEditorSubsystem. This happens under "
                        "-run=PythonScript, where editor subsystems may not exist; "
                        "use Generate-Blueprints.bat, which starts the full editor "
                        "with -ExecutePythonScript.")
            return
        for zone_name, asset_name in ZONE_LEVELS:
            asset_path = "{0}/{1}".format(MAPS_PATH, asset_name)
            if self.exists(asset_path):
                self.record("level", zone_name, asset_path, "existing", "left untouched")
                continue
            if self.options["dry_run"]:
                self.record("level", zone_name, asset_path, "would-create",
                            "dry run, nothing written")
                continue
            # Positional False = not a World Partition (partitioned) world:
            # plain empty level, matching a runtime-generated project.
            if not subsystem.new_level(asset_path, False):
                self.record("level", zone_name, asset_path, "error",
                            "LevelEditorSubsystem.new_level returned False")
                continue
            if not subsystem.save_current_level():
                self.record("level", zone_name, asset_path, "error",
                            "save_current_level returned False after new_level")
                continue
            self.record("level", zone_name, asset_path, "created",
                        "EMPTY level - no actors, lighting, PlayerStart or game-mode "
                        "override; not set as a default map")

    # -- whole run ----------------------------------------------------------
    def run(self):
        if self.options.get("unknown_args"):
            self.errors.append("unknown arguments: {0}"
                               .format(", ".join(self.options["unknown_args"])))
            self.warn(self.errors[-1])
        for name in ("AssetToolsHelpers", "EditorAssetLibrary", "BlueprintFactory",
                     "BlueprintEditorLibrary"):
            if not hasattr(self.ue, name):
                self.errors.append(
                    "unreal.{0} is missing - enable the Python Editor Script Plugin "
                    "and Editor Scripting Utilities, restart the editor, and run "
                    "this in the editor (not a commandlet).".format(name))
        if self.errors:
            return self.report()

        for spec in BLUEPRINT_SPECS:
            try:
                self.ensure_blueprint(spec)
            except Exception as exc:
                self.record("blueprint", spec.cpp_name, spec.asset_path, "error",
                            "{0}: {1}".format(type(exc).__name__, exc))
        try:
            self.ensure_data_asset()
        except Exception as exc:
            self.record("data-asset", DATA_ASSET_SPEC.cpp_name,
                        DATA_ASSET_SPEC.asset_path, "error",
                        "{0}: {1}".format(type(exc).__name__, exc))
        if self.options["with_levels"]:
            try:
                self.ensure_levels()
            except Exception as exc:
                self.record("level", "zone levels", MAPS_PATH, "error",
                            "{0}: {1}".format(type(exc).__name__, exc))
        else:
            self.log("Zone levels not requested (--with-levels to create empty shells).")
        return self.report()

    def report(self):
        counts = {}
        for entry in self.results:
            counts[entry["status"]] = counts.get(entry["status"], 0) + 1
        report = {
            "tool": "Everthaw BlueprintGenerator",
            "ok": not self.errors,
            "dry_run": bool(self.options["dry_run"]),
            "with_levels": bool(self.options["with_levels"]),
            "counts": counts,
            "results": self.results,
            "errors": self.errors,
            "not_generated": [
                "UMG widgets", "materials", "animation Blueprints", "meshes",
                "Blueprint graphs/logic", "project settings or default maps",
                "UEverthawSaveGame Blueprint (C++ creates the C++ class directly)",
            ],
        }
        self.log("Summary: {0} | ok={1}".format(
            ", ".join("{0}={1}".format(k, counts[k]) for k in sorted(counts)) or "nothing",
            report["ok"]))
        path = self.options.get("report_path")
        if path:
            try:
                folder = os.path.dirname(os.path.abspath(path))
                if folder and not os.path.isdir(folder):
                    os.makedirs(folder)
                with open(path, "w") as handle:
                    json.dump(report, handle, indent=2, sort_keys=True)
                    handle.write("\n")
                self.log("Report written to " + path)
            except Exception as exc:
                # Fail closed: the BAT treats a missing/stale report as failure.
                report["ok"] = False
                report["errors"].append("could not write report {0}: {1}".format(path, exc))
                self.warn(report["errors"][-1])
        return report


def main(argv=None, env=None):
    try:
        import unreal  # only exists inside the editor
    except ImportError:
        sys.stderr.write(
            "This script must run inside Unreal Engine 5.9 Editor Python.\n"
            "Use Generate-Blueprints.bat in this folder - see README.md.\n")
        return 2
    report = Generator(unreal, parse_options(argv, env)).run()
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    _code = main()
    if _code:
        raise SystemExit(_code)
