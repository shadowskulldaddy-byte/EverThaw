# Everthaw - Unreal Engine 5.9 C++ project

**Unreal Engine 5.9 only.** `Everthaw.uproject` declares
`"EngineAssociation": "5.9"` and the targets use 5.9 build settings
(`BuildSettingsVersion.V8`, `EngineIncludeOrderVersion.Unreal5_9`). Do not
open or convert this project with 5.3.

This is a first playable slice, not a complete MMO: boot, title, character
creation, loading, and the Meltwater Shallows opening with Pippa, the
"Lantern Law" quest, pause, and save/load. It plays fully offline; the
optional Java server is not connected (see
`Source/Everthaw/EverthawServerLink.h`).

## Open it

1. Install Visual Studio 2022 17.14 (MSVC 14.44, build 35211 or later) or
   Visual Studio 2026 18.0 (MSVC 14.50.35723 or later), with Game
   development with C++, Desktop development with C++, the Windows 11 SDK
   (10.0.26100), and the .NET Framework 4.8 targeting pack. Those versions
   come from UE 5.9's own `Engine/Config/Windows/Windows_SDK.json`; several
   other MSVC builds are explicitly banned there for compiler bugs.
2. Right-click `Everthaw.uproject` and choose "Generate Visual Studio
   project files", or just double-click it and let Unreal offer to build
   the missing module. Build the `EverthawEditor` target, Development
   Editor, Win64.
3. The editor opens on an empty stock map (`/Engine/Maps/Entry`). That is
   correct: there is no `.umap` in this project, and the whole opening is
   built at runtime by `AEverthawGameMode`. Press **Play**, then click in
   the viewport so the mouse is captured.

This project was authored and API-checked against the UE 5.9 headers
without an editor available, so a first-compile error is possible. If one
appears, it should be small and local - the code is deliberately plain
(no UMG, Enhanced Input, sockets, or binary assets).

## Controls

| Where | Keys |
| --- | --- |
| Menus | Up/Down (or W/S), Enter; B or Esc goes back |
| Character creation | Up/Down or 1-9 class, Left/Right cloak, N name, O origin, Enter begin |
| World | WASD move, mouse or arrow keys camera, Shift sprint, Space jump |
| World | E talk / light lantern, P or Esc pause |

In Play In Editor, Esc may also release the mouse; P is the reliable pause.

## How it is put together

- `EverthawGameMode` - pawn/controller/HUD classes, spawn transform (the
  stock map has no PlayerStart), and the runtime-built Shallows from stock
  `/Engine/BasicShapes/*` meshes referenced by path. Nothing Epic is copied
  into this project.
- `EverthawPlayerController` - the whole screen/quest state machine, polled
  keyboard and mouse input (no input assets), interaction, save/load.
- `EverthawHUD` - every screen drawn with AHUD Canvas and engine fonts.
- `EverthawCharacter` - stock `ACharacter`, spring-arm camera, basic-shape
  cloaked figure.
- `EverthawSaveGame` - one offline character slot (`EverthawCharacter`),
  saved on quest changes and from the pause menu.
- `EverthawData` / `Content/Data/EverthawData.json` - classes, zones,
  factions, acts, and the opening quest. The JSON is design data for
  expansion; the slice mirrors what it needs in C++ so the first build does
  not depend on JSON loading or cooking.
- `EverthawServerLink` - documented offline stub for the Java server
  (TCP 7777, newline-delimited JSON). No sockets are opened.

## Not implemented yet

Combat, enemies, abilities, inventory, authored levels, real character
meshes or animation, audio, the other nine zones, and any networking or
multiplayer. Health is displayed but nothing can hurt you in the Shallows.
