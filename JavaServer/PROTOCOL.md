# Everthaw Protocol — version 1

The Java server is the authoritative **session service** for Everthaw:
accounts, characters, sessions, and global chat. It is a foundation, not a
complete MMO. No world simulation, movement, combat, inventory, or quest
logic lives here yet, and the Unreal client slice in this package currently
plays offline — this document is the contract it will be wired to.

Solmere bought 300 years of eternal spring from Winter. The loan is due, and
the players are Thawwardens. That is the whole lore the server needs so far;
everything below is plumbing.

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
  unsolicited **events** (currently only chat), marked `"event":true`. A
  client must therefore dispatch on `op`/`event` rather than assuming the next
  line answers its last request. If a request carries an `"id"` (string or
  number), the response echoes it, which makes matching easy.

### Shapes

Request — always an object with an `op` string:

```json
{"op":"ping","id":7,"t":12345}
```

Success — `ok:true`, the `op`, then op-specific fields:

```json
{"ok":true,"op":"ping","pong":true,"time":1797240867121,"t":12345,"id":7}
```

Error — `ok:false`, a stable machine-readable `error` code, and a
human-readable `message` safe to show a player:

```json
{"ok":false,"op":"login","error":"invalid_credentials","message":"Username or password is incorrect."}
```

`op` is omitted from an error only when the request had no readable op
(`bad_json`, `missing_op`, `line_too_long`). Times are epoch milliseconds.

## Operations

### `hello` — no auth

```json
→ {"op":"hello"}
← {"ok":true,"op":"hello","server":"Everthaw","version":"0.1.0","protocolVersion":1,"motd":"Solmere bought 300 years of eternal spring from Winter. The loan is due, Thawwarden.","classes":["Oathbound","Wallbreaker","Ragewright","Riftknife","Stormscribe","Hexbroker","Gravechaplain","Wildcontractor","Songsmith"],"startZone":"The Meltwater Shallows"}
```

Send this first and check `protocolVersion` before doing anything else.

### `ping` — no auth

Optional `t` (string or number) is echoed back for round-trip timing.

```json
→ {"op":"ping","t":12345}
← {"ok":true,"op":"ping","pong":true,"time":1797240867121,"t":12345}
```

### `register` — no auth, must not be logged in

Username: 3–24 characters, letters/digits/underscore, unique
case-insensitively. Password: 8–128 characters. Registering does **not** log
the session in; send `login` next.

```json
→ {"op":"register","username":"warden_one","password":"your-password-here"}
← {"ok":true,"op":"register","username":"warden_one"}
```

Errors: `invalid_username`, `invalid_password`, `username_taken`,
`already_authenticated`.

### `login` — no auth, must not be logged in

```json
→ {"op":"login","username":"warden_one","password":"your-password-here"}
← {"ok":true,"op":"login","username":"warden_one","characterCount":0}
```

A wrong password and an unknown username return the same
`invalid_credentials`, and the server burns the same password-hashing work
either way, so responses do not reveal which usernames exist. An account may
be logged in on only one session at a time (`already_online`). Authentication
is per-connection: there is no token, and disconnecting ends the session.

### `create_character` — auth required

`name`: 2–24 characters — letters, with single spaces, hyphens, or apostrophes
between them (`Sera Vale`, `Bryn-Ost`, `Mael'son`). `className`: one of the
nine classes, case-insensitive, stored in canonical case; `class` is accepted
as an alias. Names must be unique **within the account** (case-insensitively);
they are not yet unique across the world. At most 8 characters per account.

The server, not the client, decides starting state. Any level, xp, or currency
fields a client sends are ignored.

```json
→ {"op":"create_character","name":"Sera Vale","className":"Stormscribe"}
← {"ok":true,"op":"create_character","character":{"name":"Sera Vale","className":"Stormscribe","level":1,"xp":0,"thawmarks":0,"zone":"The Meltwater Shallows","questStage":"prologue","createdAt":1797240867999}}
```

Errors: `not_authenticated`, `invalid_name`, `invalid_class`,
`character_name_taken`, `character_limit`.

### `list_characters` — auth required

```json
→ {"op":"list_characters"}
← {"ok":true,"op":"list_characters","characters":[{"name":"Sera Vale","className":"Stormscribe","level":1,"xp":0,"thawmarks":0,"zone":"The Meltwater Shallows","questStage":"prologue","createdAt":1797240867999}]}
```

Character fields: `name`, `className`, `level`, `xp`, `thawmarks` (the
currency Winter is owed in), `zone`, `questStage`, `createdAt`.

### `chat` — auth required

Only the `global` channel exists; `channel` may be omitted. `text` is 1–500
characters with no control characters. The message is broadcast as an event to
every **other** logged-in session; the sender receives an acknowledgement with
the delivery count instead of its own message back, so a client should render
its own line locally on ack.

```json
→ {"op":"chat","channel":"global","text":"The ice is singing again."}
← {"ok":true,"op":"chat","channel":"global","delivered":1}
```

What the other players receive, unprompted:

```json
← {"ok":true,"op":"chat","event":true,"channel":"global","from":"warden_one","text":"The ice is singing again.","time":1797240868224}
```

`from` is the account username for now; it becomes the selected character's
name when character selection exists. Errors: `not_authenticated`,
`unknown_channel`, `invalid_text`.

### `logout` — auth required

```json
→ {"op":"logout"}
← {"ok":true,"op":"logout"}
```

The connection stays open and may log in again, as anyone.

### `quit` — no auth

```json
→ {"op":"quit"}
← {"ok":true,"op":"quit","message":"Farewell, Thawwarden."}
```

The server then closes the connection. Just closing the socket also works.

## Error codes

| Code | Meaning |
|---|---|
| `bad_json` | Line was not a valid JSON object. Connection stays open. |
| `missing_op` | No `op` string. |
| `unknown_op` | `op` is not one of the above. |
| `line_too_long` | Over 8192 characters; connection closes. |
| `not_authenticated` | That op needs a logged-in session. |
| `already_authenticated` | Log out before registering/logging in again. |
| `invalid_username` / `invalid_password` | Registration rules above. |
| `username_taken` | Username exists, in some casing. |
| `invalid_credentials` | Username or password wrong — deliberately vague. |
| `already_online` | Account is logged in on another session. |
| `invalid_name` / `invalid_class` | Character rules above. |
| `character_name_taken` | This account already has that name. |
| `character_limit` | 8 characters already. |
| `unknown_channel` / `invalid_text` | Chat rules above. |
| `server_error` | Server-side failure, e.g. the data file could not be saved. |

## Storage

One JSON file, `data/everthaw-db.json` by default, created on first
registration and shipped empty — the package contains no accounts and no
secrets. Passwords are never stored or logged in plaintext: each account keeps
a 16-byte random salt, a **PBKDF2-HMAC-SHA256** hash (210,000 iterations,
256-bit), and the iteration count used. Every change is written to a temporary
file in the same directory and moved over the old one, atomically where the
filesystem allows, so a crash mid-save leaves the old file or the new one,
never half of one. A corrupt data file stops startup with an explanation
rather than being overwritten. Back this file up; it is the whole world.

## Security limitations — read this

- **No TLS.** Passwords and chat cross the network in clear text. On the
  default `127.0.0.1` bind that never leaves your PC. Binding `0.0.0.0` is for
  a trusted home LAN during development. **Do not expose this port to the
  internet**, and do not reuse a real password on it.
- No rate limiting or lockout on login attempts, no session tokens, no
  anti-cheat, no input quotas beyond the line-length cap. PBKDF2 makes each
  guess slow, which is a speed bump, not a wall.
- Anyone who can read `data/everthaw-db.json` can attack the hashes offline.
  Treat it like a password file.
- The hand-rolled JSON parser is small and strict by design: nesting capped at
  32 levels, duplicate keys keep the last value, numbers must fit in a `long`
  or finite `double`, trailing characters are an error.

## Scaling limitations

Thread per client, one lock around all account state, and the entire data file
rewritten on every mutation. That is comfortable for development and a handful
of friends, and the wrong shape for thousands of concurrent players. The
natural next steps, in order: a real database, TLS, session tokens, then
splitting session service from world simulation. None of that changes this
protocol's shape much, which is the point of writing it down now.

## How Unreal will integrate later

The UE 5.9 client slice plays offline today. Wiring it up is a client-side job
with no protocol changes needed for login/characters/chat:

1. **Socket**: Unreal's `Sockets` module (`ISocketSubsystem`, `FSocket`) in a
   small C++ `UEverthawClient` subsystem, non-blocking, polled per tick or on a
   worker thread with results marshalled back to the game thread. Never block
   the game thread on a read.
2. **Framing**: append received bytes to a buffer, split complete lines on
   `\n`, parse each with the `Json` module (`FJsonSerializer`). Send by
   serializing an object and appending `\n`, UTF-8.
3. **State machine**: Disconnected → `hello` (check `protocolVersion`) →
   `login`/`register` → `list_characters` → character select/create screen →
   in-world, with chat events feeding the chat widget throughout. Use the `id`
   echo to pair responses with requests, and surface `message` from errors
   directly in the UI.
4. **Failure**: a closed socket means logged out; show a reconnect prompt
   rather than silently retrying a login.
5. **Then the real MMO work**: character selection, zone presence, and
   server-authoritative movement/combat are new ops (and probably a binary or
   delta-encoded channel for high-frequency state — newline JSON is right for
   sessions and chat, wrong for 20 Hz transforms). Unreal's built-in
   replication is a separate path entirely; this Java service stays the
   account/character/chat authority either way.
