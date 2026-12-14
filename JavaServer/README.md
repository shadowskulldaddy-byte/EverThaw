# Everthaw Java Server

The backend foundation for **Everthaw — The City That Borrowed Summer**.
Solmere bought 300 years of eternal spring from Winter, the loan is due, and
this server is the authoritative **session layer** for its Thawwardens
(version 0.2.0, protocol 2): accounts, characters, character selection and
entering the world, character state (level, XP, thawmarks, health), the ten
canonical zones with validated position checkpoints, quest state with
server-defined rewards, inventory, presence, and global/zone chat. The server
owns the rules and the record — a client cannot set its own XP, mint items, or
complete a quest twice. It is still deliberately not a complete MMO: there is
no world simulation, so combat, collision, and quest-progress claims remain
client-side and trusted within validated bounds. The catalog mirrors the
Unreal `EverthawData.json` dataVersion 2 — 13 campaign contracts from Lantern
Law to Stand at the Frostline, 21 items, level cap 60, `60*(L-1)*L` XP curve,
class health, zone centres — and `PROTOCOL.md` lists every remaining mismatch
(no kill XP/loot, gear bonuses not applied, no ending choice) under "Alignment
with the Unreal data".

Upgrading from 0.1? Protocol 2 is additive and a version 1 data file migrates
automatically (zone IDs, full health, starting kit), but the rewrite to data
version 2 is one-way — **back up `data/everthaw-db.json` first**.

Plain Java, **no external dependencies**. Needs a **JDK 17 or newer**.

## Run it (Windows)

1. **Install a JDK if you don't have one.** Free from https://adoptium.net/ —
   Windows, x64, JDK 17 or 21, the `.msi` installer, and keep the "add to
   PATH" option enabled. A JRE alone cannot compile. If a script can't find
   Java, it will tell you exactly this instead of failing cryptically.
2. **Double-click `test-client.bat` first.** It compiles everything, starts a
   throwaway server on a spare localhost port, and runs 81 checks: accounts,
   characters, entering the world, presence, zone chat, movement validation
   (including a rejected teleport), quests and rewards, inventory, a restart,
   an abrupt disconnect, and migration of a 0.1 data file. You want to see
   `SMOKE TEST PASSED (81 checks)`. Your real data is never touched.
3. **Double-click `run-server.bat`.** It compiles and starts the
   server on `127.0.0.1:7777`. Press **Ctrl+C** to stop it cleanly.

`build.bat` just compiles, if you want that step on its own. All three scripts
work from their own folder, wherever you unpacked the package, spaces in the
path included.

To let another PC on your home network connect, change `bind` in
`server.properties` to `0.0.0.0` and allow Java through Windows Firewall when
prompted. Read the warning in that file first: there is no TLS yet, so this is
trusted-LAN development only, never the open internet.

## Settings

`server.properties` holds `port` (7777), `bind` (127.0.0.1), and `dataFile`
(`data/everthaw-db.json`). Overrides, highest precedence first:
`run-server.bat --port=7778 --bind=127.0.0.1 --data=data/other.json`, then the
`EVERTHAW_PORT` / `EVERTHAW_BIND` / `EVERTHAW_DATA` environment variables, then
the properties file, then the built-in defaults.

## What's in here

```
build.bat  run-server.bat  test-client.bat
server.properties
PROTOCOL.md                  every message, error, limit, and the Unreal plan
data/                        everthaw-db.json appears here on first registration
src/com/everthaw/server/
  EverthawServer.java        TCP server, sessions, ops, config, shutdown
  Database.java              accounts + full character state, validation,
                             atomic-ish JSON persistence, v1 migration
  GameData.java              Unreal data v2 mirror: zones, 13 contracts,
                             21 items, XP curve, class health
  Passwords.java             PBKDF2-HMAC-SHA256, per-account salt
  Json.java                  small strict JSON reader/writer, no dependencies
  SmokeTest.java             the self-contained test test-client.bat runs
```

Accounts and characters live in `data/everthaw-db.json`, which ships absent —
no accounts, no secrets in this package. Passwords are stored only as salted
PBKDF2 hashes. Back that file up; it is the whole world so far.

## Honest testing note

This code was compiled with `-Xlint:all` (no warnings) and smoke-tested on
Linux with OpenJDK 17.0.21.1: all 81 checks passed — the original 0.1 surface
(hello, ping, register, invalid input, wrong password, login, characters,
global chat, malformed JSON, logout, quit, no plaintext password) plus the
protocol 2 session layer (catalog and canonical zone IDs, select/enter/leave,
presence events, zone chat isolation, movement bounds and teleport rejection,
zone change, Lantern Law and The Stamp of Solmere with exact Unreal rewards,
advisory recommended levels, one-time payout, the 60*(L-1)*L curve, inventory
use and discard, explicit save), persistence of the full character across a
restart and an abrupt disconnect, and migration of a hand-written version 1
data file. The machine it was built on blocks opening TCP connections (the
listener binds; connections are refused by its sandbox), so that run used the
smoke test's `--in-memory` mode, which drives the identical session,
validation, and persistence code over in-memory streams — which is exactly why
step 2 above exists. `test-client.bat` runs the same 81 checks over real TCP
on your PC; if it passes there, the whole path is proven. The `.bat` scripts
were checked by inspection, not executed: no Windows on the build machine.

## Limits, briefly

No TLS (localhost / trusted LAN only, never the internet), no login rate
limiting, no session tokens, no world simulation — so quest-progress claims,
zone gates, and movement within the speed cap are trusted — no damage source,
vendors, or equipment yet, one JSON file rewritten per change (position
checkpoints throttled), thread per client. Right for development and a few
friends on a home network; `PROTOCOL.md` spells out what changes before real
players.
