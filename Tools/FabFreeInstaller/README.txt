EVERTHAW - FREE FAB CONTENT INSTALLER FOR UNREAL ENGINE 5.9 (Windows)
=====================================================================

What this is
------------
A .bat file plus a standard-library Python helper that inventories every
currently free Fab listing that offers Unreal Engine content, shows you the
full scope, and - only after you type two confirmations - installs the
eligible free asset packs into your UE 5.9 project, one at a time,
resumably.

It talks ONLY to Epic's official Unreal MCP server running inside your local
editor (http://127.0.0.1:8000/mcp by default) and ONLY calls Epic's official
FabToolset tools that it discovers live from that server. It does not contact
fab.com, scrape anything, use private endpoints, handle your credentials,
buy, claim or check out anything, install paid items, or accept any licence
for you. No administrator rights. Nothing is deleted or moved.

Unreal Engine itself is governed by Epic's EULA; Fab content is governed by
the Fab EULA (https://www.fab.com/eula) and, where it applies, the Epic
Content License Agreement. Read them yourself before installing.

Files
-----
  Install-Fab-Free-Content.bat   double-click this (or drag a .uproject on it)
  fab_free_installer.py          the helper; keep it next to the .bat
  README.txt                     this file

BEFORE YOU START
----------------
1. BACK UP THE PROJECT. Copy the whole project folder somewhere safe. This
   adds a lot of third-party content; the backup is your undo button.
2. Use Unreal Engine 5.9, not 5.3. The helper reads your .uproject and stops
   unless EngineAssociation is exactly 5.9.
3. In the editor, Edit > Plugins: enable Fab, Unreal MCP, and the toolsets
   (All Toolsets / the Fab toolset). Restart the editor if it asks.
4. Edit > Editor Preferences > Model Context Protocol (MCP Server): turn on
   Auto Start Server. Default port 8000. Keep it on localhost - never expose
   Unreal MCP to your network or the internet.
5. Open the Fab tab in the editor once and sign in to Fab yourself. Listing
   details and installs need that signed-in session.
6. Check your disk. Download sizes are UNKNOWN - Epic's FabToolset does not
   expose them - and "all free Fab content" is thousands of listings. The
   installer stops before free space falls below 100 GB by default.
7. Keep the laptop awake and plugged in during installs.

FIRST RUN (recommended)
-----------------------
1. Unzip this package into one folder (not inside the project Content folder).
2. Open Everthaw in UE 5.9 and leave it open. (If MCP is not answering, the
   installer will launch the editor minimised for you and wait, but a first
   run is easier with the editor already open so you can see prompts.)
3. Drag your .uproject onto Install-Fab-Free-Content.bat, or double-click it
   and paste the path, e.g. C:\Everthaw\Unreal\Everthaw\Everthaw.uproject
4. Choose 1 - Inventory only. Nothing is downloaded. This pages through free
   unreal-engine listings (24 at a time, with a short polite delay) and your
   Fab library, so it can take a while.
5. Read FabFreeSummary.txt and FabFreeInventory.csv in your project folder.
   Look at the counts and the first eligible titles.
6. Run it again and choose 2 - up to 25 packs - as a real test. Watch the
   editor. Confirm the content appears and the project still opens.
7. Only then consider 3 - all pending. It is resumable, so you can stop and
   continue across days; there is no need to do it in one sitting.

To install you must type exactly:
  I HAVE READ THE FAB EULA
  INSTALL FREE FAB
Anything else cancels with nothing downloaded.

What gets installed, and what never does
----------------------------------------
Eligible = all of: Fab reports it free; it has an unreal-engine install
option in this editor; that option is an asset_pack; the engine version the
editor offers for it is 5.9 or older (assets commonly support older engines
and still work - the offered version is the newest this editor can load, and
it is recorded in the inventory); and, re-checked immediately before each
install, at least one licence in the full listing details is exactly free.

Never installed by this version (listed in the inventory instead):
  code_plugin        editor plugins - they need an editor restart and your judgement
  complete_project   whole projects, not project content
  other_distribution anything else Fab reports
  non_ue             no unreal-engine install option (glb/fbx/Megascans/etc.)
  incompatible       offered engine version newer than 5.9
  mature             18+ content, skipped unless you pass --allow-mature
  not_free           search did not report it free
  ambiguous          missing/unclear data - never guessed

Limited-time free items you do not own are skipped: Fab requires you to add
those to your library yourself first. The inventory keeps their Fab links.

Note on scope: the search is free + unreal-engine format, because that is
what can go into a UE project as ready-made content. Free glb/fbx/texture
listings with no Unreal format are not in this inventory at all.

How a run behaves
-----------------
* Tool and argument names are discovered from the live MCP schemas (tool-search
  mode via list_toolsets / describe_toolsets / describe_tools / call_tool, or
  direct tools/list) and matched by normalised name, so snake_case and
  PascalCase both work. If anything is missing or ambiguous it writes
  FabMcpDiagnostic.json in the project folder and stops rather than guessing.
* Exact free licence is checked per item just before installing it, not for
  the whole inventory (that would be thousands of extra calls, and prices can
  change in between anyway).
* One download at a time. Epic's install tool is fire-and-forget, so the next
  item starts only after the editor log in Saved\Logs shows the Fab workflow
  completed for that listing. If that line does not appear within the timeout
  (default 60 minutes) the item is marked "unknown" and the run STOPS, so
  downloads never stack up. Check the editor before using --retry-unknown.
* It stops on: free disk below the floor, sign-in problems, an unaccepted
  EULA, payment/price problems, rate limits, project/plugin corruption
  wording, or 3 consecutive failures.
* "Background" honestly means a minimised editor plus this console window.
  The editor must stay open, and any prompt it shows (enable plugins, sign
  in, restart) can block a download until you answer it. Asset packs can ask
  the editor to enable plugins they depend on - that prompt is yours to answer.
* Resumable: completed items are skipped next time. Unknown/in-progress,
  failed and skipped items are held back unless you pass --retry-unknown,
  --retry-failed or --retry-skipped.

Files written in your project folder
------------------------------------
  FabFreeInventory.csv / .json   every listing, category, reason, Fab link
  FabFreeSummary.txt             counts, free disk, first 25 eligible titles
  FabFreeInstallState.json       resumable state (do not edit while running)
  FabFreeInstallReport.txt       what completed / skipped / failed / unknown
  FabMcpDiagnostic.json          only if tool discovery fails

Options (pass after the .uproject path)
---------------------------------------
  Install-Fab-Free-Content.bat "C:\path\Everthaw.uproject" --max-items 10

  --inventory-only          download nothing
  --max-items N             at most N installs this run (0 = all pending)
  --min-free-gb N           disk safety floor (default 100)
  --item-timeout SECONDS    per-download wait (default 3600)
  --max-pages N             search page cap, 24 per page (default 2000).
                            Hitting it is an error, never a silent truncation.
  --delay SECONDS           polite delay between pages/items (default 0.5)
  --allow-mature            include 18+ listings
  --retry-unknown / --retry-failed / --retry-skipped
  --no-launch               never launch the editor; MCP must already be up
  --mcp-url URL             localhost only, if you changed the MCP port
  --editor-wait SECONDS     wait for MCP after launching the editor

Set UE_5_9_DIR before running to force an engine folder. Otherwise the .bat
checks the registry (HKLM/HKCU EpicGames Unreal Engine 5.9, including
WOW6432Node), then common install folders, then asks you.

Python: the .bat prefers Unreal's bundled python.exe under
Engine\Binaries\ThirdParty\Python3, then the "py" or "python" launcher on
PATH. No packages need installing. If your engine install only has
pythonw.exe there and you have no Python, install Python 3 from python.org
and tick "Add python.exe to PATH".

Troubleshooting
---------------
"Unreal MCP is not answering"  Plugins not enabled, Auto Start Server off,
                               different port, or the editor is still loading
                               or waiting on a prompt. Open the editor, check
                               the steps above, leave it open, re-run.
"Nobody is signed in to Fab"   Open the Fab tab in the editor and sign in.
EULA refusal                   Read the EULA, then accept it yourself in the
                               Fab plugin (Add to library or Download on any
                               item). This script cannot and will not do it.
Item "unknown"                 The download may still be running, may have
                               finished without the expected log line, or the
                               editor may be waiting on a prompt. Look in the
                               editor and Saved\Logs before retrying.
EngineAssociation is not 5.9   You pointed it at a 5.3 (or source-GUID)
                               project. Use the 5.9 project.
FabMcpDiagnostic.json written  The live MCP schemas did not match what this
                               version expects. Send that file back for a fix;
                               nothing was downloaded.

Honest limitations
------------------
* This was built and unit-tested on Linux against a mock MCP server and the
  UE 5.9 source interfaces. It has NOT been run on Windows or against a real
  editor, Fab account or project. Treat the inventory run and a 25-item run
  as the real test, with a backup in hand.
* Download sizes and total scope in gigabytes are unknown.
* Completion depends on the editor's LogFab workflow line naming the listing
  id. If a build logs a different id, items will time out as "unknown" and
  the run will stop safely rather than pile up downloads.
* Imported packs can conflict with each other, add huge numbers of assets,
  slow the editor, and carry licences that restrict use (including AI-training
  restrictions on some listings). Installing everything is possible; whether
  it is wise for Everthaw is your call - the inventory is there so you can
  decide with the numbers in front of you.
* Ctrl+C stops the console, but a download already handed to the editor may
  keep running there. Check the editor before re-running.
