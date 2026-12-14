# Everthaw production plan and status

Original UE 5.9 game: Everthaw — The City That Borrowed Summer.
Status: **v0.2 complete-game foundation. Not a finished MMO, not art,
and Unreal compilation / Blueprint generation are not yet verified**
(no editor access where this was written; first laptop build is the test).

## Implemented in v0.2

- Data v2 (`Unreal/Everthaw/Content/Data/EverthawData.json`, validated):
  10 zones, 5 factions, 9 classes x stats + 4 abilities, 13-contract
  five-act campaign ending in the Frostline choice (pay / renegotiate /
  tear up), 14 NPCs, 20 enemy types, 21 items, 3 endings, companion.
- Unreal C++ runtime (offline, stock shapes, canvas UI): boot/title/
  character creation/loading, all 10 runtime zone islands + world-map
  travel, campaign talk -> defeat/collect/attune -> return, combat
  (stats, cap 60, cooldowns/resource/shield/crits, enemies with
  aggro/leash/respawn), companion, inventory/loot/thawmarks/tonics,
  journal, character sheet, local chat/quick chat, death + resurrection
  waiting room, final choice/ending/free roam, pause, save v2 with
  v0.1 migration.
- Java server v0.2 / protocol 2: accounts, characters, enter/leave
  world, presence, zone/position validation, quest/inventory state
  aligned to data v2 (13 contracts, 21 items, cap 60), global/zone
  chat, persistence. 81 smoke checks passed in-memory; real TCP still
  needs the laptop run. No TLS: localhost/trusted LAN only.
- Blueprint generation (`Tools/BlueprintGenerator/`, `docs/BLUEPRINTS.md`):
  official-editor Python + BAT generating Blueprint subclasses for game
  mode/controller/HUD/character/NPC/enemy/companion/pickup/quest actor,
  the game data asset, optional empty zone level shells. Mock-tested
  only. Generated Blueprints are wrappers; runtime still spawns C++
  classes until TSubclassOf hooks are added.

## Milestones

1. **First laptop build (next):** compile UE 5.9 C++, fix first errors,
   Play In Editor, run Blueprint generator dry-run then real, run Java
   test-client.bat over real TCP.
2. **Blueprint wiring:** editable TSubclassOf properties on game mode,
   default C++ classes, spawn Blueprints when set; project settings.
3. **Client networking:** Unreal socket layer for Java protocol 2
   (login, characters, checkpoints, chat, quest/inventory sync),
   offline mode intact. Presence is checkpoints, not replication.
4. **Authored content/art:** levels, meshes, materials, animation,
   VFX, audio, UMG UI, navigation, bosses, vendors/economy, equipment
   slots, crafting, parties, typed chat, settings.
5. **Real MMO:** authoritative simulation, replication, TLS, accounts
   hardening, hosting, anti-cheat, persistence at scale. Separate,
   large build — not claimed by v0.2.

## Risks / gaps

First UE compile errors possible (plain APIs, header-checked). Balance
is arithmetic, unplaytested. Flat themed islands, simple enemy movement,
no navmesh. Blueprint BAT unrun on Windows; -EnablePlugins on installed
5.9 unproven (manual plugin fallback documented). Fab assets must never
be redistributed in this repo; binary assets/Git LFS decision is the
owner's.
