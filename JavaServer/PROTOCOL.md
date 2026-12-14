# Everthaw Protocol — version 2

The Java server is the authoritative **session service** for Everthaw
(server 0.2.0): accounts, characters, character selection and entering the
world, character state (level, XP, thawmarks, health), zone and position
checkpoints, quest state, inventory, presence, and global/zone chat.

Authoritative has a precise meaning here, and its limits matter. The server
owns **the rules and the record**: starting state, the zone/quest/item
catalogs, prerequisites, rewards, XP and level maths, health, inventory
grants, and what is persisted. A client cannot invent a quest, choose a
reward, complete a quest twice, or set its own XP — there is no op that
accepts those numbers. But there is **no world simulation** yet: combat,
collision and quest objectives happen in the Unreal client, so a quest-progress
claim ("5 of 5") and a position checkpoint are *trusted within validated
bounds*, not verified against a simulated world. That is the right shape for
development with friends and the wrong shape for strangers; see "Security
limitations".

Solmere bought 300 years of eternal spring from Winter. The loan is due, and
the players are Thawwardens.

## Compatibility with version 1

Protocol 2 is additive. Every version 1 op works unchanged, `hello` reports
`"protocolVersion":2` plus `"compatibleProtocolVersions":[1,2]`, and character
objects still carry the v1 fields (`className` in display case, `zone` as a
display name, `questStage`) alongside the new stable IDs. Two visible
differences: chat's `from` becomes the selected character's name once one is
selected (which v1 promised), and the data file moves to version 2 — a v1 file
loads with defaults filled in and is rewritten as v2 on the first mutation.
That migration is **one-way**: a 0.1 server refuses a v2 file rather than
silently dropping the new state, so back up `data/everthaw-db.json` before
upgrading.

**IDs are the contract.** Class IDs are the nine display names lower-cased
(`oathbound`, `wallbreaker`, `ragewright`, `riftknife`, `stormscribe`,
`hexbroker`, `gravechaplain`, `wildcontractor`, `songsmith`) — no class was
renamed; `create_character` accepts `className`, `classId`, or `class`, in any
case. Zone IDs, in progression order:

| Zone ID | Display name |
|---|---|
| `solmere` | Solmere, the Purchased Summer |
| `meltwater_shallows` | The Meltwater Shallows (start zone) |
| `glasswood` | The Glasswood |
| `graveyard_paused_wars` | Graveyard of Paused Wars |
| `sunken_counting_house` | The Sunken Counting-House |
| `cinderfall_terraces` | Cinderfall Terraces |
| `howling_tollway` | The Howling Tollway |
| `upside_down_market` | The Upside-Down Market |
| `salt_cathedral` | The Salt Cathedral |
| `frostline_frontier` | The Frostline Frontier |

Zone names, level ranges and world centres, the contract and item catalogs,
the level cap, the XP curve and class health all mirror the Unreal client's
`EverthawData.json` **dataVersion 2** (the `catalog` op reports
`gameDataVersion`). What still does not match, and why, is listed under
"Alignment with the Unreal data" below.

Display names may be reworded or localised client-side. IDs must never change
once characters reference them.

## Transport

- **TCP**, default port **7777**, default bind **127.0.0.1** (this PC only).
  Both are configurable — see `server.properties`.
- **Newline-delimited JSON**: each message is one JSON object on one line,
  terminated by `\n`, encoded UTF-8. A trailing `\r` is tolerated. Blank
  lines are ignored, so a client may send them as keep-alives.
- A message may be at most **8192 characters**. A longer line gets a
  `line_too_long` error and the connection is closed.
- TCP is a byte stream, not messages: a client must buffer incoming bytes and
  split on `\n`. One read may contain half a message or three messages.
- Every request gets exactly one response. The server may also send
  unsolicited **events** (chat and presence), marked `"event":true`. A client
  must therefore dispatch on `op`/`event` rather than assuming the next line
  answers its last request. If a request carries an `"id"` (string or number),
  the response echoes it, which makes matching easy.
- This channel is for sessions, state and chat. Position is a **checkpoint**
  (send one every 1–2 seconds while moving, and on zone exit / important
  moments), not 20 Hz transform replication; other players' pawns are not
  streamed by this server.

### Shapes

Request — always an object with an `op` string:

```json
{"op":"ping","id":7,"t":12345}
```

Success — `ok:true`, the `op`, then op-specific fields. Error — `ok:false`, a
stable machine-readable `error` code, and a human-readable `message` safe to
show a player; some errors carry extra fields (a rejected position returns the
server's `zoneId` and `position` to snap back to).

```json
{"ok":false,"op":"login","error":"invalid_credentials","message":"Username or password is incorrect."}
```

`op` is omitted from an error only when the request had no readable op
(`bad_json`, `missing_op`, `line_too_long`). Times are epoch milliseconds.
Positions are Unreal world units (centimetres), Z up, `yaw` in degrees.

### The character object

Returned in full by create/list/select/enter/state/save and after every quest
or item change, so the client can simply replace its copy:

```json
{"name":"Sera Vale","className":"Stormscribe","classId":"stormscribe","level":2,"xp":120,"xpForNextLevel":360,"thawmarks":25,"health":122,"maxHealth":122,"zoneId":"meltwater_shallows","zone":"The Meltwater Shallows","position":{"x":50500.0,"y":0.0,"z":100.0,"yaw":-90.0},"questStage":"act_1","quests":[{"questId":"lantern_law","status":"completed","progress":3,"target":3,"acceptedAt":1797240868000,"updatedAt":1797240869000,"completedAt":1797240869000}],"inventory":[{"itemId":"thaw_tonic","quantity":3},{"itemId":"compact_stamp","quantity":1}],"createdAt":1797240867999,"lastPlayedAt":1797240868000}
```

`xp` is a lifetime total, never spent; `xpForNextLevel` is the cumulative XP
the next level needs (`null` at the level cap, 60). `questStage` is the coarse
v1 story summary (`act_1` … `act_5`, then `frostline_choice`); `quests` is the
real state.

## Operations

### `hello` — no auth

Send first; check `protocolVersion` / `compatibleProtocolVersions`. Also
returns `classes`, `classIds`, `zones` (id + name), `startZoneId`, `startZone`,
and the MOTD.

### `catalog` — no auth

The full server-defined data to build UI from, mirroring Unreal dataVersion 2:
`gameDataVersion`, `zones` (id, name, minLevel, maxLevel, `spawn` = the
client's `worldCenterCm`, `bounds`), `quests` (id, name, act, zoneId,
giverNpcId, objectiveKind, objective, recommendedLevel, prerequisiteQuestId,
target, xpReward, thawmarkReward, itemRewards), `items` (id, name, kind,
healPercent, powerBonus, healthBonus, maxStack), `maxLevel`,
`maxInventoryStacks`. Fetch once per connection and check `gameDataVersion`
against the client's data.

### `ping` — no auth

Optional `t` (string or number) is echoed back for round-trip timing.

### `register` / `login` / `logout` / `quit`

Unchanged from v1. Username 3–24 characters (letters/digits/underscore, unique
case-insensitively), password 8–128 characters; registering does not log in.
A wrong password and an unknown username return the same
`invalid_credentials`, with the same hashing work burned either way. One
session per account (`already_online`); authentication is per-connection, no
token. `logout`, `quit`, and a dropped socket all save the character and tell
the zone the player left, if they were in the world.

### `create_character` / `list_characters` — auth

Unchanged rules (name 2–24 letters with single spaces/hyphens/apostrophes,
unique within the account, at most 8), plus `classId` accepted. The server
sets all starting state: level 1, 0 XP, 0 thawmarks, full class health,
`meltwater_shallows` spawn, `act_1`, and 3 Thaw Tonics (the Unreal data
specifies no starting kit; this is a server choice). Any state fields a client
sends are ignored.

### `select_character` — auth, not in world

```json
→ {"op":"select_character","name":"Sera Vale"}
← {"ok":true,"op":"select_character","character":{ ...full state... }}
```

Errors: `character_not_found`, `already_in_world`.

### `enter_world` — auth

Optional `name` selects first, so character select can go straight in-world.
Returns the full `character`, `zoneId`, `players` (presence in that zone,
including you), and `time`. Everyone else in the zone receives a presence
event. Errors: `no_character_selected`, `character_not_found`,
`already_in_world`.

### `leave_world` — in world

Saves, tells the zone, returns the character. The character stays selected.

### `character_state` — auth

Full state of the selected character, or of `name` if given, plus `inWorld`.
The resync op: after any doubt, ask the server.

### `save_character` — character selected

Explicit flush to disk (before quitting, a cutscene, a boss). Everything except
position checkpoints is already saved as it happens; checkpoints flush at most
every 10 seconds and on leave/logout/disconnect/shutdown, so a crash can lose
up to ~10 seconds of *position only*.

### `presence` — auth

`scope`: `"all"` (default) or `"zone"` (needs in-world). Returns `players` and
`count`. A presence entry is only what others may see — `name`, `classId`,
`className`, `level`, `zoneId`, `position`; never account name, currency, or
inventory. Only in-world characters are present.

Presence events, sent to the rest of the zone on enter/leave/zone change/
disconnect:

```json
← {"ok":true,"op":"presence","event":true,"type":"entered","zoneId":"meltwater_shallows","player":{"name":"Bryn Ost","classId":"oathbound","className":"Oathbound","level":1,"zoneId":"meltwater_shallows","position":{"x":0.0,"y":0.0,"z":0.0,"yaw":0.0}},"time":1797240868224}
```

`type` is `entered` or `left`. Note a `left` player's position is where they
were last checkpointed, and presence positions generally are checkpoint-fresh,
not live transforms.

### `position_update` — in world

```json
→ {"op":"position_update","position":{"x":50500,"y":0,"z":100,"yaw":-90}}
← {"ok":true,"op":"position_update","zoneId":"meltwater_shallows","position":{"x":50500.0,"y":0.0,"z":100.0,"yaw":-90.0},"time":1797240869000}
```

Flat `x`/`y`/`z`/`yaw` fields are also accepted; `yaw` is optional and
normalised to (−180, 180]. An optional `zoneId` must match the server's zone
(`zone_mismatch`). Validation:

- Finite numbers, inside the zone bounds: a generous sanity box around the
  zone's Unreal `worldCenterCm` (±100,000 cm horizontally, so neighbouring
  boxes overlap; −20,000…+50,000 cm vertically). Coordinates are the client's
  absolute world coordinates — Solmere is centred at x=24,000, the Frostline
  at x=216,000 — not per-zone local ones.
- The **first** checkpoint after entering the world or changing zone is taken
  at face value within bounds — only the client knows where its PlayerStart
  put the pawn.
- After that, distance over elapsed time is capped at **3,000 cm/s + 2,000 cm
  slack** per checkpoint (sprinting is ~1,000 cm/s; the margin covers mounts,
  falls and lag). A rejection is `invalid_position` and carries the server's
  position: snap the pawn back to it rather than arguing.

This catches map teleports, not wall-clipping or speed-hacking within the cap.
There is no collision here.

### `change_zone` — in world

```json
→ {"op":"change_zone","zoneId":"solmere"}
→ {"op":"change_zone","zoneId":"glasswood","position":{"x":49200,"y":-3400,"z":100,"yaw":90}}
```

Without a position, the character arrives at the zone `spawn`, its Unreal
`worldCenterCm`. An entry
position must be within bounds. Old zone gets a `left` event, new zone an
`entered` event; the reply carries `zoneId`, `zone`, `position`, `players`,
and the full `character`. Errors: `unknown_zone`, `already_in_zone`,
`invalid_position`.

Honest gap: there is **no adjacency or gate check** — the server has no level
geometry, so which exits exist is client knowledge. Any in-world client can
ask for any zone. Fine for development; a gate table belongs in `GameData`
before real players.

### Quests — in world

The catalog is the Unreal campaign itself: the thirteen contracts in their
single prerequisite chain — `lantern_law` (Lantern Law, contract 1: three tide
lanterns), `stamp_of_solmere`, `sap_without_a_receipt`, `ceasefire_renewal`,
`missing_final_page`, `undertakers_signature`, `heart_engine_terms`,
`memories_owed`, `howling_audit`, `winter_by_the_crate`,
`what_the_sea_is_owed`, `customs_of_winter`, `stand_at_the_frostline` — with
the same acts, zones, givers, objective kinds and text, counts (3 or 4) and
rewards, unchanged. The Unreal objectives are already single counters, so
nothing is lost in this model; dialogue stays client-side. Quest IDs a catalog
edit removes are kept in character state, not erased.

- `quest_accept {"questId":...}` — checks the quest exists and its
  prerequisite is completed (`unknown_quest`, `quest_locked`,
  `quest_already_active`, `quest_completed`). `recommendedLevel` is
  **advisory, never a gate**: contract XP alone lands exactly one level below
  each next recommendation (Lantern Law ends at 2, The Stamp of Solmere
  recommends 3), because the client expects kill XP to cover the difference
  and this server awards none. Gating on it would strand every character.
- `quest_progress {"questId":...,"progress":3}` — **absolute** progress,
  monotonic and capped at the target (`invalid_progress`,
  `quest_not_active`). The claim is trusted; see the introduction.
- `quest_complete {"questId":...}` — target must be met
  (`quest_incomplete`). Grants the catalog XP, thawmarks and items exactly
  once, computes level-ups (full health on level-up), and returns `quest`,
  `rewards` (`xp`, `thawmarks`, `items` actually granted after stack caps,
  `leveledUp`), and the full `character`. If reward items need inventory
  stacks there is no room for: `inventory_full`, nothing granted, quest stays
  active.
- `quest_abandon {"questId":...}` — active quests only; may be re-accepted.

XP curve, exactly the Unreal one: cumulative `60 * (level-1) * level` — level
2 at 120, 3 at 360, 8 at 3,360, 60 at 212,400; cap 60. Max health is the
Unreal class base plus its health per level (Stormscribe 110+12/level …
Oathbound 170+19/level), gear bonuses excluded (see Alignment).

### Inventory — in world

All twenty-one Unreal items are in the catalog with their kind, healPercent,
powerBonus and healthBonus. Server-side they arrive only as starting tonics or
contract rewards (one item each, as in the data); no op grants one, so the nine
materials — enemy loot in the client — are catalogued but unobtainable here.
At most 40 stacks; `maxStack` is server-only (gear/quest unique, rest 99).

- `item_use {"itemId":"thaw_tonic"}` — the only consumable: 35% of maximum
  health, rounded down, capped at maximum; returns `healed` and the character.
  Errors: `unknown_item`,
  `item_not_owned`, `item_not_usable`, `already_full_health`.
- `item_discard {"itemId":...,"quantity":2}` — quantity defaults to 1.
  Discarded means gone; nothing drops into a world that is not simulated.
  Errors: `item_not_owned`, `invalid_quantity`.

Honest gaps: no damage source exists server-side yet, so health currently
changes only on level-up and item use; no vendors, so thawmarks accumulate but
cannot be spent; no equipment. Those arrive with combat/economy design, as new
ops with server-side tables — not as client-set numbers.

### `chat` — auth

Channels: `global` (every logged-in session; default) and `zone` (in-world
sessions in your zone; needs in-world). Text 1–500 characters, no control
characters. The sender gets an acknowledgement with the delivery count, not
its own message back — render your own line locally on ack.

```json
→ {"op":"chat","channel":"zone","text":"Cold out here."}
← {"ok":true,"op":"chat","channel":"zone","delivered":1}
← {"ok":true,"op":"chat","event":true,"channel":"zone","from":"Bryn Ost","zoneId":"meltwater_shallows","text":"Cold out here.","time":1797240868224}
```

`from` is the selected character's name, or the account username before
selection. Errors: `unknown_channel`, `not_in_world`, `invalid_text`.

## Alignment with the Unreal data

Mirrored exactly from `EverthawData.json` dataVersion 2, in `GameData.java`
(kept in sync by hand — no build step does it, and the client likewise mirrors
its JSON in C++): zone IDs, names, level ranges and `worldCenterCm` spawns;
class IDs, base health and health per level; level cap 60 and the
`60*(L-1)*L` cumulative XP curve; all 13 contracts (ID, name, act, zone, giver,
objective kind/text/count, recommended level, prerequisite, XP/thawmark/item
rewards); all 21 items (ID, name, kind, healPercent, powerBonus, healthBonus).

Remaining mismatches, explicit:

1. **No kill XP, loot or kill thawmarks.** Enemies are client-simulated and
   there is no server op for a kill, so a server-only character earns contract
   XP only: 198,360 total, **level 58 of 60**, one level below each contract's
   recommendation along the way (hence recommendedLevel is advisory), and
   never sees the nine loot materials or looted tonics. Wiring the client to
   this server without a kill/loot op would change its pacing and economy.
2. **Gear bonuses not applied.** `powerBonus`/`healthBonus` are in the catalog,
   but the server has no equipment slots or combat, so its `maxHealth` is
   class-and-level only and will read lower than a geared client's. Power,
   armor, resources and abilities are not server state at all.
3. **No ending choice.** `stand_at_the_frostline` completes and grants
   `spring_itself` like any contract, setting `questStage` to
   `frostline_choice`; pay / renegotiate / tear up is not recorded.
4. **No death, waiting room or resurrection fee; no thawmark decay**
   ("melt if hoarded" is not simulated); no vendors. Health changes only on
   level-up and tonic use.
5. **No NPCs, enemies, factions, companion (Tally), dialogue or acts beyond
   the number on each contract.** Zone level ranges and campaign travel unlocks
   are not enforced — `change_zone` has no gates.
6. **Server-only inventions:** 3 starting Thaw Tonics (the data specifies no
   kit), 40-stack inventory and per-item `maxStack`, zone sanity bounds around
   each centre, the movement speed cap, tonic healing rounded down, and
   full health on level-up. The Unreal runtime may round or heal differently;
   the JSON does not say.
7. **The client's own `server` block is stale** (it lists seven v1 ops and says
   the build does not connect). True about not connecting; this document is the
   current op list.
8. Characters created under the pre-alignment Java catalog keep any removed
   quest/item IDs in their state (never erased), but those quests can no
   longer be progressed and their XP was earned on the old curve. No such
   characters ship with the package.

## Error codes

| Code | Meaning |
|---|---|
| `bad_json` / `missing_op` / `unknown_op` / `line_too_long` | Framing; only the last closes the connection. |
| `not_authenticated` / `already_authenticated` | Login state wrong for that op. |
| `invalid_username` / `invalid_password` / `username_taken` | Registration rules. |
| `invalid_credentials` / `already_online` | Login; the first is deliberately vague. |
| `invalid_name` / `invalid_class` / `character_name_taken` / `character_limit` | Character creation. |
| `character_not_found` / `no_character_selected` | Selection. |
| `already_in_world` / `not_in_world` | World presence wrong for that op. |
| `unknown_zone` / `already_in_zone` / `zone_mismatch` / `invalid_position` | Zone and movement; `invalid_position` carries the server's position. |
| `invalid_scope` | Presence scope is not `all` or `zone`. |
| `unknown_quest` / `quest_locked` / `quest_already_active` / `quest_not_active` / `quest_completed` / `quest_incomplete` / `invalid_progress` | Quest state machine. |
| `unknown_item` / `item_not_owned` / `item_not_usable` / `already_full_health` / `invalid_quantity` / `inventory_full` | Inventory. |
| `unknown_channel` / `invalid_text` | Chat. |
| `server_error` | Server-side failure, e.g. the data file could not be saved (the change was rolled back). |

## Storage

One JSON file, `data/everthaw-db.json` by default, created on first
registration and shipped absent — no accounts, no secrets. Passwords are never
stored or logged in plaintext: 16-byte random salt, **PBKDF2-HMAC-SHA256**
(210,000 iterations, 256-bit), iteration count kept per account. Every mutation
except throttled position checkpoints is written before the reply, via a
temporary file moved over the old one (atomically where the filesystem allows),
and rolled back in memory if the write fails. A corrupt or newer-version data
file stops startup with an explanation rather than being overwritten. Back this
file up; it is the whole world.

## Security limitations — read this

- **No TLS.** Passwords and chat cross the network in clear text. On the
  default `127.0.0.1` bind that never leaves your PC. Binding `0.0.0.0` is for
  a trusted home LAN during development. **Do not expose this port to the
  internet**, and do not reuse a real password on it.
- **Trusted claims.** Quest progress, the first position checkpoint per zone
  visit, zone changes (no gates), and movement within the speed cap are taken
  on the client's word. A modified client on your LAN can finish quests it did
  not do — once each, for the catalog reward — and stand anywhere in bounds.
  It cannot touch another account, mint items or currency, or exceed the
  catalog. Real authority over claims needs the world simulation.
- No rate limiting or lockout on login attempts, no session tokens, no input
  quotas beyond the line-length cap. PBKDF2 makes each guess slow, which is a
  speed bump, not a wall.
- Anyone who can read `data/everthaw-db.json` can attack the hashes offline.
  Treat it like a password file.
- The hand-rolled JSON parser is small and strict by design: nesting capped at
  32 levels, duplicate keys keep the last value, numbers must fit in a `long`
  or finite `double`, trailing characters are an error.

## Scaling limitations

Thread per client, one lock around all account state, and the entire data file
rewritten on every mutation (position checkpoints throttled to one write per
10 seconds server-wide, plus flushes). Comfortable for development and a
handful of friends; the wrong shape for thousands of concurrent players. Next
steps, in order: a real database, TLS, session tokens, login rate limiting,
then splitting session service from world simulation. None of that changes this
protocol's shape much, which is the point of writing it down now.

## How Unreal integrates

1. **Socket**: Unreal's `Sockets` module (`ISocketSubsystem`, `FSocket`) in a
   small C++ `UEverthawClient` subsystem, non-blocking, polled per tick or on a
   worker thread with results marshalled back to the game thread. Never block
   the game thread on a read.
2. **Framing**: append received bytes to a buffer, split complete lines on
   `\n`, parse each with the `Json` module (`FJsonSerializer`). Send by
   serializing an object and appending `\n`, UTF-8. Dispatch `event:true`
   lines (chat, presence) separately from responses; pair responses to requests
   with the `id` echo.
3. **Flow**: `hello` (check versions) → `catalog` (cache zones/quests/items;
   map zone IDs to level assets in a data table) → `login`/`register` →
   `list_characters` → `enter_world` with the chosen name → load that zone's
   level and place the pawn at `character.position`. Then: `position_update`
   every 1–2 s while moving (and before zone exits), `change_zone` at gates
   (send the destination entry transform; spawns are the zones'
   `worldCenterCm`), quest ops from the quest UI,
   `item_use`/`item_discard` from inventory, `save_character` before quit,
   `leave_world` back to character select. Replace the local character copy
   wholesale from every response that carries one; surface error `message`
   text directly in the UI.
4. **Snap-back**: on `invalid_position`, teleport the pawn to the returned
   server position. On `zone_mismatch`, trust the server's zone and reload.
5. **Presence is not replication**: `players` and presence events tell you who
   is in the zone and where they last checkpointed — enough for a player list,
   nameplates at spawn, and chat. Smooth remote pawns need either Unreal
   replication against a dedicated server or a future high-frequency channel;
   this Java service stays the account/character/quest/chat authority either
   way.
6. **Failure**: a closed socket means logged out and out of the world (the
   server has already saved). Show a reconnect prompt rather than silently
   retrying a login; on reconnect, `enter_world` returns exactly where the
   character stands.
