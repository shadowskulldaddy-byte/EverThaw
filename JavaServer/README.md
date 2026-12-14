# Everthaw Java Server

The backend foundation for **Everthaw — The City That Borrowed Summer**.
Solmere bought 300 years of eternal spring from Winter, the loan is due, and
this server keeps the Thawwardens' accounts, characters, sessions, and global
chat. It is deliberately not a complete MMO yet: no world simulation,
movement, combat, or quests live here, and the Unreal client slice in this
package plays offline until it is wired to the protocol in `PROTOCOL.md`.

Plain Java, **no external dependencies**. Needs a **JDK 17 or newer**.

## Run it (Windows)

1. **Install a JDK if you don't have one.** Free from https://adoptium.net/ —
   Windows, x64, JDK 17 or 21, the `.msi` installer, and keep the "add to
   PATH" option enabled. A JRE alone cannot compile. If a script can't find
   Java, it will tell you exactly this instead of failing cryptically.
2. **Double-click `test-client.bat` first.** It compiles everything, starts a
   throwaway server on a spare localhost port, registers test accounts,
   creates a character, chats between two clients, restarts the server, checks
   the character survived, and deletes its test data. You want to see
   `SMOKE TEST PASSED`. Your real data is never touched.
3. **Double-click `run-server.bat`.** It compiles if needed and starts the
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
  Database.java              accounts + characters, atomic-ish JSON persistence
  Passwords.java             PBKDF2-HMAC-SHA256, per-account salt
  Json.java                  small strict JSON reader/writer, no dependencies
  SmokeTest.java             the self-contained test test-client.bat runs
```

Accounts and characters live in `data/everthaw-db.json`, which ships absent —
no accounts, no secrets in this package. Passwords are stored only as salted
PBKDF2 hashes. Back that file up; it is the whole world so far.

## Honest testing note

This code was compiled and smoke-tested on Linux with OpenJDK 17.0.21.1:
all 29 checks passed — hello, ping, register, duplicate and invalid input,
wrong password, login, character creation and validation, listing, chat
broadcast between two logged-in sessions, malformed JSON, logout, quit, no
plaintext password in the data file, and persistence across a restart. The
machine it was built on blocks opening TCP connections, so that run used the
smoke test's `--in-memory` mode, which drives the identical session,
validation, and persistence code over in-memory streams. The TCP listener
itself compiles but had not yet carried a live connection when this was
packaged — which is exactly why step 2 above exists. `test-client.bat` runs
the same 29 checks over real TCP on your PC; if it passes there, the whole
path is proven. The `.bat` scripts were checked by inspection, not executed,
for the same reason: no Windows on the build machine.

## Limits, briefly

No TLS, no login rate limiting, no session tokens, one JSON file rewritten per
change, thread per client. Right for development and a few friends on a home
network; `PROTOCOL.md` spells out what changes before real players.
