# Everthaw - Unreal Engine 5.9 C++ project

**Unreal Engine 5.9 only.** `Everthaw.uproject` declares
`"EngineAssociation": "5.9"` and the targets use 5.9 build settings
(`BuildSettingsVersion.V8`, `EngineIncludeOrderVersion.Unreal5_9`). Do not
open or convert this project with 5.3.

v0.2 is a complete-game foundation, not a complete MMO and not art: boot,
title, character creation, all ten zones, a 13-contract five-act campaign
from "Lantern Law" to the Frostline choice (pay / renegotiate / tear up),
combat, a companion, inventory, journal, world map, local chat, a
resurrection waiting room, pause, and versioned save/load - all in stock
basic shapes with canvas UI. It plays fully offline; the optional Java
server is not connected (see `Source/Everthaw/EverthawServerLink.h`).
**Unreal compile is still unverified** (no editor/laptop access); see
"Verification" below.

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
   correct: there is no `.umap` in this project, and all ten zones are
   built at runtime by `AEverthawGameMode` (islands 240 m apart on one map;
   travel is a teleport behind the loading screen). Press **Play**, then click in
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
| World | E talk / collect / caches, 1-4 abilities (left mouse = basic), H tonic |
| World | M world map (Up/Down, Enter travel), J journal, I inventory, C character |
| World | Enter chat (1-4 quick chat), B/Esc close panel, P or Esc pause |

In Play In Editor, Esc may also release the mouse; P is the reliable pause.

## How it is put together

- `EverthawGameMode` - pawn/controller/HUD classes, spawn transform, the
  authored Meltwater Shallows, nine data-driven themed zone islands (stock
  `/Engine/BasicShapes/*` by path; nothing Epic is copied in), and the
  registry of spawned NPCs/enemies/pickups/objective actors/companion.
- `EverthawPlayerController` - screen/overlay state machine, polled input,
  campaign (13 contracts: talk -> defeat/collect/attune -> return, Lantern
  Law keeps its original scene as contract 1), stats/leveling (cap 60,
  cumulative XP `60*(L-1)*L`, contract XP tuned so no grind is required),
  abilities/cooldowns/resource/shield/crits, loot/currency/tonics, travel
  unlocks, death and the waiting room, the final choice, local chat log,
  save/load. Menus and panels freeze the world (`IsWorldActive`).
- `EverthawActors` - Blueprintable `AEverthawNPC`, `AEverthawEnemy`
  (aggro/leash/respawn, manual flat movement - no navmesh or behaviour
  tree), `AEverthawCompanion` (Tally the ledger-moth: follows, zaps engaged
  foes), `AEverthawPickup`, `AEverthawQuestActor`, over an abstract
  `AEverthawActorBase`. No collision on placeholder bodies, on purpose.
- `EverthawHUD` - every screen and panel with AHUD Canvas and engine fonts:
  boot/title/creation/loading, health/resource/ability bar/chat feed,
  journal, inventory, world map, character, chat, waiting room, final
  choice, ending.
- `EverthawCharacter` - stock `ACharacter`, spring-arm camera, basic-shape
  cloaked figure.
- `EverthawSaveGame` - one offline slot, SaveVersion 2 (contract, zone,
  health, shield, inventory map, ending). A v0.1 slot migrates: finished
  Lantern Law resumes at contract 2, unfinished resumes in place.
- `EverthawData` / `Content/Data/EverthawData.json` (dataVersion 2) - ten
  zones, five factions, nine classes with stats and four abilities each,
  13 contracts, 14 NPCs, 20 enemy types, 21 items, three endings, the
  companion. The runtime mirrors what it needs in C++ (no JSON/cooking
  dependency); `Content/Data/validate_everthaw_data.py` checks the JSON's
  counts, references, campaign chain, and XP tuning. Keep the two in sync.
- `EverthawGameDataAsset` - `UEverthawGameDataAsset`, a Blueprint-facing
  summary auto-filled from the C++ tables. The runtime does **not** read it
  back, so a missing or half-edited asset can never stop the game starting.
- Blueprint exposure: `AEverthawGameMode`, `AEverthawCharacter`,
  `AEverthawPlayerController`, `AEverthawHUD`, `UEverthawSaveGame`, the five
  actor classes above, and `UEverthawGameDataAsset` are all Blueprintable,
  with BlueprintCallable/ReadWrite where it is safe - ready for an editor
  Blueprint generator.
- `EverthawServerLink` - documented offline stub for the Java server
  (TCP 7777, newline-delimited JSON). No sockets are opened.

## Verification (and its limits)

Done without an editor: the JSON validator passes; `EverthawData.cpp`
compiles under g++ against stub UE types (proves the data tables' shapes
and syntax, not UE); UCLASS/GENERATED_BODY/generated-header, brace/paren
balance, declared-vs-defined, JSON-to-C++ mirror, and no-binary-asset/secret
checks pass; new UE calls were checked against the UE 5.9 headers
(`UWorld::SpawnActor<T>`/`GetAuthGameMode`/`GetFirstPlayerController`,
`AActor::SetRootComponent`/`SetActorHiddenInGame`,
`USceneComponent::SetupAttachment`, `UDataAsset`, `AController::GetPawn`
returning `TObjectPtr` plus its implicit `T*` conversion,
`FMath::FRand`, `FVector::Dist2D`/`Rotation`, `TMap::FindOrAdd`,
`TArray::RemoveAt`/`Append`, `FString::ParseIntoArray`, polled-input keys).
**Not done: a real UE 5.9 compile, UHT, Play In Editor, or balance
playtesting.** First-compile errors are possible and should be small and
local; balance numbers are arithmetic, not experience.

## Gaps, honestly

No authored levels, real meshes/animation/audio/VFX, navigation, boss
fights, vendor/economy beyond caches-loot-fees, equipment slots (best gear
counts automatically), crafting, parties, typed chat (local log + quick
chat until the Java link exists), settings, or any networking/multiplayer.
Zones are flat themed islands, foes are cones that walk at you, objectives
are defeat/collect/attune, and the data asset is documentation, not a
runtime source. That is the foundation; art and the server are next.
