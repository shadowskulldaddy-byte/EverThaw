"""Mock-unreal unit tests for generate_blueprints.py.

These prove the generator's LOGIC (discovery, idempotency, skip/fail rules,
paths, report) against a fake `unreal` module. They do NOT prove anything
about a real Unreal Editor run - no editor was available where this tool was
written, and generation in UE 5.9 remains unverified until run on the laptop.

Run:  python -m unittest discover -s tests -v      (from BlueprintGenerator)
"""

import json
import os
import sys
import tempfile
import types
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import generate_blueprints as gen  # noqa: E402


class FakeClass(object):
    def __init__(self, path):
        self._path = path

    def get_path_name(self):
        return self._path

    def get_name(self):
        return self._path.rsplit(".", 1)[-1]


class FakeAsset(object):
    def __init__(self, path, parent=None, cls=None):
        self.path, self.parent, self.cls = path, parent, cls


def make_unreal(classes=(), existing=None, fail_create=(), fail_compile=(),
                fail_new_level=(), level_subsystem=True):
    """Build a fake `unreal` module recording every editor call."""
    ue = types.ModuleType("unreal")
    ue.calls = []
    ue.logs = []
    ue.assets = dict(existing or {})          # asset_path -> FakeAsset
    known = {p: FakeClass(p) for p in classes}

    ue.log = lambda m: ue.logs.append(m)
    ue.log_warning = lambda m: ue.logs.append("WARN " + m)

    def load_class(outer, name):
        ue.calls.append(("load_class", outer, name))
        return known.get(name)
    ue.load_class = load_class

    class EditorAssetLibrary(object):
        @staticmethod
        def does_asset_exist(path):
            ue.calls.append(("does_asset_exist", path))
            return path in ue.assets

        @staticmethod
        def load_asset(path):
            ue.calls.append(("load_asset", path))
            return ue.assets.get(path)

        @staticmethod
        def save_asset(path, only_if_is_dirty=True):
            ue.calls.append(("save_asset", path, only_if_is_dirty))
            return path in ue.assets
    ue.EditorAssetLibrary = EditorAssetLibrary

    class BlueprintFactory(object):
        def __init__(self):
            self.props = {}

        def set_editor_property(self, name, value):
            self.props[name] = value
    ue.BlueprintFactory = BlueprintFactory

    class _Tools(object):
        def create_asset(self, name, package_path, asset_class, factory):
            path = package_path + "/" + name
            ue.calls.append(("create_asset", name, package_path, asset_class, factory))
            if path in fail_create or path in ue.assets:
                return None
            parent = factory.props.get("parent_class") if factory else None
            ue.assets[path] = FakeAsset(path, parent=parent, cls=asset_class)
            return ue.assets[path]

    class AssetToolsHelpers(object):
        @staticmethod
        def get_asset_tools():
            return _Tools()
    ue.AssetToolsHelpers = AssetToolsHelpers

    class BlueprintEditorLibrary(object):
        @staticmethod
        def compile_blueprint(blueprint):
            ue.calls.append(("compile_blueprint", blueprint.path))
            return blueprint.path not in fail_compile

        @staticmethod
        def generated_class(blueprint):
            return FakeClass(blueprint.path + "_C")

        @staticmethod
        def get_blueprint_parent_class(blueprint):
            return blueprint.parent
    ue.BlueprintEditorLibrary = BlueprintEditorLibrary

    class LevelEditorSubsystem(object):
        pass
    ue.LevelEditorSubsystem = LevelEditorSubsystem

    class _Levels(object):
        def __init__(self):
            self.current = None

        def new_level(self, path, partitioned=False):
            ue.calls.append(("new_level", path, partitioned))
            if path in fail_new_level:
                return False
            self.current = path
            ue.assets[path] = FakeAsset(path)
            return True

        def save_current_level(self):
            ue.calls.append(("save_current_level", self.current))
            return self.current is not None

    levels = _Levels()
    ue.get_editor_subsystem = lambda cls: levels if level_subsystem else None
    return ue


ALL_CLASS_PATHS = [s.class_path for s in gen.BLUEPRINT_SPECS] + [gen.DATA_ASSET_SPEC.class_path]
CORE_PATHS = [s.class_path for s in gen.BLUEPRINT_SPECS[:4]]  # game mode/controller/HUD/character


def options(**over):
    base = gen.parse_options([], {})
    base.update(over)
    return base


def statuses(report):
    return {r["asset_path"]: r["status"] for r in report["results"]}


class SpecTests(unittest.TestCase):
    def test_script_class_paths_drop_prefix(self):
        self.assertEqual(gen.script_class_path("AEverthawGameMode"),
                         "/Script/Everthaw.EverthawGameMode")
        self.assertEqual(gen.script_class_path("UEverthawGameDataAsset"),
                         "/Script/Everthaw.EverthawGameDataAsset")
        self.assertEqual(gen.script_class_path("Actor"), "/Script/Everthaw.Actor")

    def test_specs_are_unique_and_under_game_everthaw(self):
        specs = gen.BLUEPRINT_SPECS + [gen.DATA_ASSET_SPEC]
        self.assertEqual(len({s.asset_path for s in specs}), len(specs))
        self.assertEqual(len({s.cpp_name for s in specs}), len(specs))
        for spec in specs:
            self.assertTrue(spec.asset_path.startswith("/Game/Everthaw/"), spec.asset_path)
            self.assertNotIn(" ", spec.asset_path)
        # Every expected class exists in Source/Everthaw and is Blueprintable,
        # so all specs (data asset included) are required, none optional.
        self.assertTrue(all(s.required for s in specs))
        self.assertEqual([s.cpp_name for s in specs],
                         ["AEverthawGameMode", "AEverthawPlayerController",
                          "AEverthawHUD", "AEverthawCharacter", "AEverthawNPC",
                          "AEverthawEnemy", "AEverthawCompanion", "AEverthawPickup",
                          "AEverthawQuestActor", "UEverthawGameDataAsset"])
        self.assertNotIn("UEverthawSaveGame", [s.cpp_name for s in specs])

    def test_zone_levels_unique_ascii(self):
        names = [n for _, n in gen.ZONE_LEVELS]
        self.assertEqual(len(set(names)), len(names))
        for name in names:
            self.assertRegex(name, r"^L_[A-Za-z0-9]+$")

    def test_options_from_argv_and_env(self):
        self.assertTrue(gen.parse_options(["--with-levels"], {})["with_levels"])
        self.assertTrue(gen.parse_options([], {"EVERTHAW_BP_DRY_RUN": "1"})["dry_run"])
        self.assertFalse(gen.parse_options([], {"EVERTHAW_BP_DRY_RUN": "0"})["dry_run"])
        self.assertEqual(gen.parse_options(["--nope"], {})["unknown_args"], ["--nope"])


class GeneratorTests(unittest.TestCase):
    def test_creates_everything_when_all_classes_exist(self):
        ue = make_unreal(ALL_CLASS_PATHS)
        report = gen.Generator(ue, options()).run()
        self.assertTrue(report["ok"], report["errors"])
        self.assertEqual(set(statuses(report).values()), {"created"})
        self.assertEqual(len(report["results"]), len(gen.BLUEPRINT_SPECS) + 1)
        # Blueprints: factory with parent_class, no asset class; data asset: class, no factory.
        creates = [c for c in ue.calls if c[0] == "create_asset"]
        bp = [c for c in creates if c[4] is not None]
        data = [c for c in creates if c[4] is None]
        self.assertEqual(len(bp), len(gen.BLUEPRINT_SPECS))
        self.assertTrue(all(c[3] is None and c[4].props["parent_class"] for c in bp))
        self.assertEqual(len(data), 1)
        self.assertEqual(data[0][1], "DA_EverthawGameData")
        # Every created asset saved unconditionally, and Blueprints compiled first.
        self.assertTrue(all(c[2] is False for c in ue.calls if c[0] == "save_asset"))
        self.assertEqual(len([c for c in ue.calls if c[0] == "compile_blueprint"]),
                         len(gen.BLUEPRINT_SPECS))
        self.assertFalse([c for c in ue.calls if c[0] == "new_level"])  # levels opt-in
        # The data asset is not empty/default: its C++ constructor fills it, and
        # the report must say the runtime does not read it back.
        detail = [r["detail"] for r in report["results"] if r["kind"] == "data-asset"][0]
        self.assertIn("constructor-filled", detail)
        self.assertIn("does not read it back", detail)

    def test_missing_expected_classes_fail_not_skip(self):
        ue = make_unreal(CORE_PATHS)  # stale build: gameplay actors + data asset absent
        report = gen.Generator(ue, options()).run()
        self.assertFalse(report["ok"])
        self.assertEqual(report["counts"].get("error"), 6)  # 5 actors + data asset
        self.assertNotIn("skipped", report["counts"])
        self.assertEqual(report["counts"].get("created"), 4)

        ue = make_unreal(ALL_CLASS_PATHS[1:])  # no game mode: module not compiled
        report = gen.Generator(ue, options()).run()
        self.assertFalse(report["ok"])
        self.assertIn("AEverthawGameMode", " ".join(report["errors"]))

    def test_missing_data_asset_class_alone_fails(self):
        ue = make_unreal([s.class_path for s in gen.BLUEPRINT_SPECS])
        report = gen.Generator(ue, options()).run()
        self.assertFalse(report["ok"])
        self.assertEqual(report["counts"].get("error"), 1)
        self.assertIn("UEverthawGameDataAsset", " ".join(report["errors"]))
        self.assertNotIn(gen.DATA_ASSET_SPEC.asset_path, ue.assets)

    def test_idempotent_second_run_touches_nothing(self):
        ue = make_unreal(ALL_CLASS_PATHS)
        self.assertTrue(gen.Generator(ue, options(with_levels=True)).run()["ok"])
        ue.calls = []
        report = gen.Generator(ue, options(with_levels=True)).run()
        self.assertTrue(report["ok"], report["errors"])
        self.assertEqual(set(statuses(report).values()), {"existing"})
        self.assertFalse([c for c in ue.calls
                          if c[0] in ("create_asset", "save_asset", "compile_blueprint",
                                      "new_level", "save_current_level")])
        detail = [r["detail"] for r in report["results"] if r["kind"] == "data-asset"][0]
        self.assertIn("stale", detail)  # existing mirror is never refreshed

    def test_existing_blueprint_with_wrong_parent_is_an_error_not_overwritten(self):
        spec = gen.BLUEPRINT_SPECS[0]
        ue = make_unreal(ALL_CLASS_PATHS,
                         existing={spec.asset_path: FakeAsset(
                             spec.asset_path, parent=FakeClass("/Script/Engine.Actor"))})
        report = gen.Generator(ue, options()).run()
        self.assertFalse(report["ok"])
        self.assertEqual(statuses(report)[spec.asset_path], "error")
        self.assertFalse([c for c in ue.calls if c[0] == "create_asset"
                          and c[1] == spec.asset_name])

    def test_create_and_compile_failures_are_errors(self):
        a, b = gen.BLUEPRINT_SPECS[0], gen.BLUEPRINT_SPECS[1]
        ue = make_unreal(ALL_CLASS_PATHS, fail_create={a.asset_path},
                         fail_compile={b.asset_path})
        report = gen.Generator(ue, options()).run()
        self.assertFalse(report["ok"])
        self.assertEqual(statuses(report)[a.asset_path], "error")
        self.assertEqual(statuses(report)[b.asset_path], "error")
        # A blueprint that failed to compile is not saved.
        self.assertNotIn(b.asset_path, [c[1] for c in ue.calls if c[0] == "save_asset"])

    def test_dry_run_writes_nothing(self):
        ue = make_unreal(ALL_CLASS_PATHS)
        report = gen.Generator(ue, options(dry_run=True, with_levels=True)).run()
        self.assertTrue(report["ok"])
        self.assertEqual(set(statuses(report).values()), {"would-create"})
        self.assertEqual(ue.assets, {})
        self.assertFalse([c for c in ue.calls if c[0] in ("create_asset", "new_level")])

    def test_levels_opt_in_empty_and_not_partitioned(self):
        ue = make_unreal(ALL_CLASS_PATHS)
        report = gen.Generator(ue, options(with_levels=True)).run()
        self.assertTrue(report["ok"], report["errors"])
        new = [c for c in ue.calls if c[0] == "new_level"]
        self.assertEqual(len(new), len(gen.ZONE_LEVELS))
        self.assertTrue(all(c[2] is False and c[1].startswith("/Game/Everthaw/Maps/L_")
                            for c in new))
        # Levels last, because new_level switches the editor's current level.
        kinds = [c[0] for c in ue.calls if c[0] in ("create_asset", "new_level")]
        self.assertEqual(kinds, sorted(kinds, key=lambda k: k == "new_level"))

    def test_missing_level_subsystem_fails_clearly(self):
        ue = make_unreal(ALL_CLASS_PATHS, level_subsystem=False)
        report = gen.Generator(ue, options(with_levels=True)).run()
        self.assertFalse(report["ok"])
        self.assertIn("ExecutePythonScript", " ".join(report["errors"]))

    def test_missing_editor_api_fails_before_creating(self):
        ue = make_unreal(ALL_CLASS_PATHS)
        del ue.EditorAssetLibrary
        report = gen.Generator(ue, options()).run()
        self.assertFalse(report["ok"])
        self.assertEqual(ue.assets, {})
        self.assertIn("Editor Scripting Utilities", " ".join(report["errors"]))

    def test_report_file_written_and_unknown_args_fail(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "sub", "report.json")
            ue = make_unreal(ALL_CLASS_PATHS)
            report = gen.Generator(ue, options(report_path=path)).run()
            with open(path) as handle:
                on_disk = json.load(handle)
            self.assertEqual(on_disk["ok"], report["ok"])
            self.assertIn("UMG widgets", on_disk["not_generated"])
        ue = make_unreal(ALL_CLASS_PATHS)
        self.assertFalse(gen.Generator(ue, gen.parse_options(["--bogus"], {})).run()["ok"])
        self.assertEqual(ue.assets, {})

    def test_load_class_raising_is_treated_as_missing(self):
        ue = make_unreal(ALL_CLASS_PATHS)
        real = ue.load_class

        def flaky(outer, name):
            if name.endswith("EverthawNPC"):
                raise RuntimeError("boom")
            return real(outer, name)
        ue.load_class = flaky
        report = gen.Generator(ue, options()).run()
        self.assertFalse(report["ok"])  # required class, so a raise is an error
        self.assertEqual(report["counts"].get("error"), 1)


if __name__ == "__main__":
    unittest.main()
