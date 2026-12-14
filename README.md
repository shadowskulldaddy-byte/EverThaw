EVERTHAW — THE CITY THAT BORROWED SUMMER
v0.2 complete-game foundation + Java server + Blueprint generator (Windows)

Three hundred years ago Solmere bought eternal spring from Winter itself,
and the loan just came due. You are a Thawwarden: part hero, part debt
negotiator. Magic obeys paperwork. Resurrection has a waiting room.

IMPORTANT — READ FIRST
======================
* Use Unreal Engine 5.9 ONLY for this project. Do NOT open it with 5.3.
  The project declares 5.9 and uses 5.9 build settings; 5.3 will not
  open it correctly and converting it would break the plan.
* This is a v0.2 complete-game foundation, NOT a finished
  MMO. What plays: boot screen, title menu, character creation, loading
  screen, and the Meltwater Shallows opening — talk to Pippa, light the
  three tide lanterns for the "Lantern Law" quest, get paid, save.
  All ten zones, combat and the campaign are in as a runtime foundation;
  real multiplayer, art and authored levels are not. The Unreal slice plays fully offline; the Java server runs and
  is tested on its own, but the game does not connect to it yet.
* The Unreal project was written and checked against UE 5.9's headers on
  a computer with no Unreal editor, so it has never been compiled in
  Unreal. A small first-compile error is possible. If you hit one, copy
  the exact error text back to Muse and it will be fixed — the code is
  deliberately plain so errors should be small and local.

WHAT IS IN THE REPOSITORY
=========================
  Unreal\Everthaw\     UE 5.9 C++ project (Everthaw.uproject)
  JavaServer\          Plain-Java server, protocol docs, Windows scripts
  Tools\               Blueprint generator and Fab free-content installer
  docs\                ROADMAP.md and BLUEPRINTS.md
  README.md            This file (START-HERE.txt is the same text)

This is the private GitHub repository:
  https://github.com/shadowskulldaddy-byte/EverThaw
Clone it (Step 1 below) rather than working from an old ZIP, so fixes
Muse pushes later reach your laptop with a simple pull.

There are no binary levels, Blueprints, or Epic assets in the package.
The opening area is built at runtime from stock engine shapes, so the
editor will open looking EMPTY. That is correct — press Play.

PREREQUISITES
=============
For Unreal (this is a C++ project, so Visual Studio is required):
  * Unreal Engine 5.9 (you have it; ignore your 5.3 for this project)
  * Visual Studio 2022 version 17.14 (MSVC 14.44 build 35211 or later),
    OR Visual Studio 2026 18.0 (MSVC 14.50.35723 or later).
    These come from UE 5.9's own Windows_SDK.json; several other MSVC
    builds (14.39-14.43, 14.51, early 14.44/14.50) are banned by Epic
    for compiler bugs. If your Visual Studio is older, update it first.
  * In the Visual Studio Installer, include:
      - Game development with C++
      - Desktop development with C++
      - Windows 11 SDK 10.0.26100 (minimum 22621)
      - .NET Framework 4.8 targeting pack

For the Java server (optional, the game runs without it):
  * JDK 17 or newer (17 or 21). If you need it: adoptium.net, Windows x64
    .msi, keep the "add to PATH" option checked. The server scripts will
    tell you clearly if Java is missing.

STEP 1 — CLONE THE PRIVATE REPOSITORY
=====================================
Clone somewhere short and simple, for example  C:\Everthaw
Avoid very long paths and cloud-synced folders (OneDrive) for the Unreal
project — Unreal dislikes both.

Easiest way (GitHub Desktop):
  1. Install GitHub Desktop from desktop.github.com and sign in as
     shadowskulldaddy-byte.
  2. File -> Clone repository -> shadowskulldaddy-byte/EverThaw.
  3. Set Local path to  C:\Everthaw  and click Clone.
     (If C:\Everthaw already exists from the ZIP, rename that folder to
     C:\Everthaw-ZIP-backup first, then clone fresh.)
  4. Later, to get Muse's fixes: open GitHub Desktop and click
     "Fetch origin", then "Pull origin" if it offers one.

Or with Git in a terminal:
  git clone https://github.com/shadowskulldaddy-byte/EverThaw.git C:\Everthaw
  Later updates:  cd C:\Everthaw  then  git pull

Generated Unreal folders (Binaries, Intermediate, Saved, .vs) and Java
build output are already in .gitignore, so they will not be committed.

STEP 2 — OPEN AND BUILD THE UNREAL PROJECT
==========================================
1. Go to  Unreal\Everthaw
2. Right-click Everthaw.uproject -> "Generate Visual Studio project
   files". (If that menu item is missing, open Epic Games Launcher once
   so 5.9 registers itself, then try again.)
3. Double-click Everthaw.uproject. If Unreal asks to build the missing
   Everthaw module, say Yes. The first build takes a while.
   Alternative: open the generated Everthaw.sln in Visual Studio, set
   "Development Editor" + "Win64", and Build.
4. The editor opens on an empty stock map. Correct. Press PLAY, then
   click inside the viewport so the mouse is captured.
5. You should get: boot screen -> title -> New Thawwarden -> pick a
   class -> loading -> the Meltwater Shallows. Follow the gold marker
   to Pippa and press E.

CONTROLS
========
  Menus .............. Up/Down or W/S, Enter to choose, B or Esc back
  Character creation . Up/Down or 1-9 class, Left/Right cloak,
                       N name, O origin, Enter to begin
  World .............. WASD move, mouse or arrow keys camera,
                       Shift sprint, Space jump
  Interact ........... E (talk to Pippa, light lanterns)
  Pause .............. P (Esc also works, but in the editor Esc may
                       just release the mouse — P is the reliable one)
  Dialogue ........... E / Enter / Space to continue

Saving: one offline character slot, saved automatically when the quest
changes and from the pause menu. Starting a new character overwrites it.

STEP 3 — TRY THE JAVA SERVER (OPTIONAL)
=======================================
1. Go to  JavaServer  and double-click  test-client.bat
   It compiles, starts a throwaway server with throwaway data, and runs
   81 checks (accounts, login, characters, chat, persistence). Expect:
       SMOKE TEST PASSED (81 checks)
   Your real server data is not touched.
2. Double-click  run-server.bat  to run the real server on
   127.0.0.1:7777. Ctrl+C stops it.
3. JavaServer\PROTOCOL.md documents every message. Accounts use salted
   PBKDF2 password hashing; no accounts ship in the repository.
   Warning: there is no TLS. Localhost or trusted home network only —
   never expose this server to the internet as-is.

Note on testing: the server's 81 checks were run and passed before
packaging, but over in-memory streams, because the packaging computer's
network policy blocks raw TCP. test-client.bat runs the same checks over
real TCP on your laptop, which closes that last gap.

TROUBLESHOOTING
===============
* "Missing modules" / module could not be compiled: Visual Studio is
  missing, too old, or missing the C++ workloads above. Update VS,
  then right-click the .uproject, regenerate project files, and build
  in Visual Studio to see the real error.
* It opened in 5.3 or asks to convert: close it without saving. Open
  Epic Games Launcher, launch 5.9, and open the project from there, or
  right-click the .uproject -> Switch Unreal Engine version -> 5.9.
* Editor is empty / grey: correct. Press Play and click the viewport.
* Mouse does not move the camera: click in the viewport first. Arrow
  keys always move the camera.
* Shapes look plain grey: the runtime tint parameter may differ in your
  5.9 build; the game still plays. Tell Muse and it can be adjusted.
* Compile error in Everthaw source: copy the first error lines exactly
  (file, line, message) back to Muse. This build has never been
  compiled in Unreal, so this is the expected first hurdle, not a
  disaster.
* Java scripts say java/javac not found: install JDK 17+ from
  adoptium.net with PATH enabled, close and reopen the folder, retry.
* Port 7777 already in use: another server copy is running, or change
  the port in JavaServer\server.properties.

WHAT IS / IS NOT IMPLEMENTED (v0.2)
====================================
Implemented (offline Unreal runtime, stock shapes, canvas UI):
  Boot/title/character creation/loading, all 10 runtime zones and
  world-map travel, 13-contract five-act campaign from Lantern Law to
  the Frostline choice (pay / renegotiate / tear up), combat with
  9 classes x 4 abilities, enemies, companion, inventory/loot/
  thawmarks, journal, character sheet, local chat, death and the
  resurrection waiting room, ending/free roam, pause, save v2.
  Controls: WASD/mouse, E interact, 1-4 abilities, H tonic, M map,
  J journal, I inventory, C character, Enter chat, P pause.
  Java server v0.2: accounts, characters, presence, zone/position,
  quest/inventory state, global/zone chat, persistence (81 checks
  passed in-memory; test-client.bat runs them over real TCP).
  Blueprint generator: Tools\BlueprintGenerator (see below).

BUILD ORDER
===========
  1. Compile the C++ project in UE 5.9 first and fix any first errors.
  2. Close the editor, run Tools\BlueprintGenerator\Generate-Blueprints.bat
     /dryrun, then without the flag. It uses the official editor to
     create Blueprint subclasses and the data asset; no .uasset files
     are shipped or hand-faked. See docs\BLUEPRINTS.md.
  3. Reopen UE 5.9 and inspect Content\Everthaw\Blueprints. Note:
     generated Blueprints are wrappers for now; the running game still
     spawns the C++ classes until TSubclassOf hooks are added.
  4. Optionally run JavaServer\test-client.bat, then run-server.bat.
  Full plan/status: docs\ROADMAP.md.

Not yet:
  Authored levels, real meshes/animation/audio/VFX, UMG, navigation,
  bosses, vendors/crafting/parties, typed networked chat, any client
  networking/multiplayer, TLS or a real MMO simulation. Unreal compile
  and Blueprint generation are NOT verified yet - your laptop build is
  the first real test. Send Muse the exact first error if one appears.

Unreal Engine is governed by Epic's EULA; depending on how you use it,
royalties, seat subscription fees, or both may apply. Everthaw's world,
names, and story are original.
