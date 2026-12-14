package com.everthaw.server;

import java.io.BufferedWriter;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.io.Reader;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Map;
import java.util.Properties;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.regex.Pattern;

/**
 * Everthaw — The City That Borrowed Summer: authoritative session service.
 *
 * <p>Solmere bought 300 years of eternal spring from Winter, and the loan is
 * due. Version 0.2 is the authoritative <em>session</em> layer for its
 * Thawwardens: accounts, characters, character selection and entering the
 * world, validated zone/position checkpoints, quest state, inventory,
 * presence, and global/zone chat over TCP, newline-delimited JSON (see
 * PROTOCOL.md). The server owns the rules and the record — XP, thawmarks,
 * health, rewards and level-ups are computed here, never accepted from a
 * client — but it is still deliberately not a complete MMO: there is no
 * world simulation, so combat, collision and quest-progress <em>claims</em>
 * remain client-side and trusted until a world server exists.
 *
 * <p>Plain Java 17+, no external dependencies. Thread per client from a
 * cached executor; all account state is guarded by {@link Database}.
 *
 * <p>Configuration, highest precedence first: command-line args
 * ({@code --port=7777 --bind=127.0.0.1 --data=data/everthaw-db.json
 * --config=server.properties}), environment ({@code EVERTHAW_PORT},
 * {@code EVERTHAW_BIND}, {@code EVERTHAW_DATA}), {@code server.properties},
 * built-in defaults (port 7777, bind 127.0.0.1, data/everthaw-db.json).
 */
public final class EverthawServer implements AutoCloseable {

    public static final String SERVER_NAME = "Everthaw";
    public static final String VERSION = "0.2.0";
    public static final int PROTOCOL_VERSION = 2;
    /** Protocol 2 is additive: every version 1 op still works unchanged. */
    public static final List<Integer> COMPATIBLE_PROTOCOL_VERSIONS = List.of(1, 2);
    public static final int DEFAULT_PORT = 7777;
    static final int MAX_LINE_CHARS = 8192;

    private static final Pattern USERNAME = Pattern.compile("[A-Za-z0-9_]{3,24}");
    private static final Pattern CHARACTER_NAME =
            Pattern.compile("[A-Za-z]+(?:[ '\\-][A-Za-z]+)*");
    private static final DateTimeFormatter LOG_TIME =
            DateTimeFormatter.ofPattern("yyyy-MM-dd HH:mm:ss");

    private final int requestedPort;
    private final String bindAddress;
    private final Database database;
    private final Set<Session> sessions = ConcurrentHashMap.newKeySet();
    private final Object loginLock = new Object();
    private final CountDownLatch stopped = new CountDownLatch(1);
    private final ExecutorService executor;
    private ServerSocket serverSocket;
    private volatile boolean running = true;

    public EverthawServer(int port, String bindAddress, Path dataFile) throws IOException {
        this.requestedPort = port;
        this.bindAddress = bindAddress;
        this.database = new Database(dataFile);
        this.executor = Executors.newCachedThreadPool(r -> {
            Thread t = new Thread(r, "everthaw-client");
            t.setDaemon(true);
            return t;
        });
    }

    public void start() throws IOException {
        serverSocket = new ServerSocket(requestedPort, 128, InetAddress.getByName(bindAddress));
        Thread acceptor = new Thread(this::acceptLoop, "everthaw-acceptor");
        acceptor.setDaemon(true);
        acceptor.start();
        log(SERVER_NAME + " " + VERSION + " listening on " + bindAddress + ":" + port()
                + " (protocol " + PROTOCOL_VERSION + ", " + database.accountCount()
                + " account(s), data " + database.file() + ")");
        if (database.loadedVersion() < Database.DATA_VERSION) {
            log("Data file is version " + database.loadedVersion() + "; it will be "
                    + "migrated to version " + Database.DATA_VERSION
                    + " on the first change (one-way - keep a backup).");
        }
        if (!"127.0.0.1".equals(bindAddress) && !"localhost".equals(bindAddress)) {
            log("WARNING: bound beyond localhost with NO TLS. Passwords cross the "
                    + "network in clear text. Trusted LAN development only.");
        }
    }

    /** The actual bound port (useful when started on port 0 for tests). */
    public int port() {
        return serverSocket.getLocalPort();
    }

    public void awaitTermination() throws InterruptedException {
        stopped.await();
    }

    @Override
    public void close() {
        if (!running) {
            stopped.countDown();
            return;
        }
        running = false;
        log("Shutting down...");
        if (serverSocket != null) {
            try {
                serverSocket.close();
            } catch (IOException ignored) {
                // already closed
            }
        }
        for (Session s : sessions) {
            s.closeQuietly();
        }
        try {
            database.saveIfDirty(); // last position checkpoints survive shutdown
        } catch (IOException e) {
            log("Final save failed: " + e.getMessage());
        }
        executor.shutdownNow();
        log("Stopped. Winter keeps the ledger until next time.");
        stopped.countDown();
    }

    private void acceptLoop() {
        while (running) {
            try {
                Socket socket = serverSocket.accept();
                socket.setTcpNoDelay(true);
                attach(socket.getInputStream(), socket.getOutputStream(),
                        String.valueOf(socket.getRemoteSocketAddress()), () -> {
                            try {
                                socket.close();
                            } catch (IOException ignored) {
                                // already closed
                            }
                        });
            } catch (IOException e) {
                if (running) {
                    log("Accept failed: " + e.getMessage());
                }
            }
        }
    }

    /**
     * Run one session over a pair of streams. TCP sockets come through here,
     * and so does the smoke test's in-memory mode, so both exercise exactly
     * the same protocol, validation and persistence code.
     */
    void attach(InputStream in, OutputStream out, String peer, Runnable closer) {
        Session session = new Session(in, out, peer, closer);
        sessions.add(session);
        executor.execute(session);
    }

    static void log(String message) {
        System.out.println("[" + LocalDateTime.now().format(LOG_TIME) + "] " + message);
    }

    // ---------------------------------------------------------------- session

    private final class Session implements Runnable {
        private final InputStream rawIn;
        private final OutputStream rawOut;
        private final String peer;
        private final Runnable closer;
        private BufferedWriter out;
        private volatile Database.Account account; // null until login
        private volatile Database.Character character; // null until selected
        private volatile boolean inWorld; // present in a zone, visible to others
        private boolean quitRequested;

        Session(InputStream rawIn, OutputStream rawOut, String peer, Runnable closer) {
            this.rawIn = rawIn;
            this.rawOut = rawOut;
            this.peer = peer;
            this.closer = closer;
        }

        @Override
        public void run() {
            log("Connected: " + peer);
            try {
                Reader in = new InputStreamReader(rawIn, StandardCharsets.UTF_8);
                out = new BufferedWriter(
                        new OutputStreamWriter(rawOut, StandardCharsets.UTF_8));
                String line;
                while (!quitRequested && (line = readLineLimited(in)) != null) {
                    if (line.isBlank()) {
                        continue; // tolerate keep-alive blank lines
                    }
                    send(handle(line));
                }
            } catch (LineTooLong e) {
                try {
                    send(error(null, "line_too_long",
                            "A message may be at most " + MAX_LINE_CHARS + " characters."));
                } catch (IOException ignored) {
                    // peer already gone
                }
            } catch (IOException e) {
                if (running) {
                    log("Session " + peer + " ended: " + e.getMessage());
                }
            } finally {
                leaveWorldQuietly(); // notify the zone and persist, however we ended
                sessions.remove(this);
                closeQuietly();
                log("Disconnected: " + peer
                        + (account != null ? " (" + account.username + ")" : ""));
            }
        }

        void closeQuietly() {
            closer.run();
        }

        /** One JSON object per line; synchronized so chat events never interleave. */
        void send(Map<String, Object> message) throws IOException {
            String line = Json.stringify(message);
            synchronized (this) {
                out.write(line);
                out.write('\n');
                out.flush();
            }
        }

        private Map<String, Object> handle(String line) {
            Map<String, Object> request;
            try {
                request = Json.parseObject(line);
            } catch (Json.JsonException e) {
                return error(null, "bad_json", "Not a valid JSON object: " + e.getMessage());
            }
            String op = Json.str(request, "op");
            Map<String, Object> response;
            try {
                response = dispatch(op, request);
            } catch (Database.Rejected e) {
                response = error(op, e.code, e.getMessage());
                if (e.details != null) {
                    response.putAll(e.details); // e.g. the server's position, to snap back to
                }
            } catch (IOException e) {
                log("Persistence failure during '" + op + "': " + e.getMessage());
                response = error(op, "server_error", "The server could not save that change.");
            } catch (RuntimeException e) {
                log("Unexpected failure during '" + op + "': " + e);
                response = error(op, "server_error", "Unexpected server error.");
            }
            Object id = request.get("id");
            if (id instanceof String || id instanceof Number) {
                response.put("id", id); // let clients match replies to requests
            }
            return response;
        }

        private Map<String, Object> dispatch(String op, Map<String, Object> req)
                throws Database.Rejected, IOException {
            if (op == null) {
                return error(null, "missing_op", "Every message needs an \"op\" string.");
            }
            return switch (op) {
                case "hello" -> hello();
                case "ping" -> ping(req);
                case "register" -> register(req);
                case "login" -> login(req);
                case "catalog" -> catalog();
                case "create_character" -> createCharacter(req);
                case "list_characters" -> listCharacters();
                case "select_character" -> selectCharacter(req);
                case "enter_world" -> enterWorld(req);
                case "leave_world" -> leaveWorld();
                case "character_state" -> characterState(req);
                case "save_character" -> saveCharacter();
                case "presence" -> presence(req);
                case "position_update" -> positionUpdate(req);
                case "change_zone" -> changeZone(req);
                case "quest_accept" -> questAccept(req);
                case "quest_progress" -> questProgress(req);
                case "quest_complete" -> questComplete(req);
                case "quest_abandon" -> questAbandon(req);
                case "item_use" -> itemUse(req);
                case "item_discard" -> itemDiscard(req);
                case "chat" -> chat(req);
                case "logout" -> logout();
                case "quit" -> quit();
                default -> error(op, "unknown_op", "Unknown op: " + op);
            };
        }

        // ---------------------------------------------------------- operations

        private Map<String, Object> hello() {
            Map<String, Object> r = ok("hello");
            r.put("server", SERVER_NAME);
            r.put("version", VERSION);
            r.put("protocolVersion", PROTOCOL_VERSION);
            r.put("motd", "Solmere bought 300 years of eternal spring from Winter. "
                    + "The loan is due, Thawwarden.");
            r.put("compatibleProtocolVersions",
                    new ArrayList<Object>(COMPATIBLE_PROTOCOL_VERSIONS));
            r.put("classes", new ArrayList<Object>(Database.CLASSES));
            r.put("classIds", new ArrayList<Object>(Database.CLASS_IDS));
            List<Object> zones = new ArrayList<>();
            for (GameData.Zone zone : GameData.ZONES) {
                Map<String, Object> z = Json.obj();
                z.put("id", zone.id());
                z.put("name", zone.name());
                zones.add(z);
            }
            r.put("zones", zones);
            r.put("startZoneId", Database.START_ZONE_ID);
            r.put("startZone", Database.START_ZONE); // v1 clients
            return r;
        }

        private Map<String, Object> ping(Map<String, Object> req) {
            Map<String, Object> r = ok("ping");
            r.put("pong", true);
            r.put("time", System.currentTimeMillis());
            Object t = req.get("t");
            if (t instanceof String || t instanceof Number) {
                r.put("t", t);
            }
            return r;
        }

        private Map<String, Object> register(Map<String, Object> req)
                throws Database.Rejected, IOException {
            if (account != null) {
                return error("register", "already_authenticated", "Log out first.");
            }
            String username = Json.str(req, "username");
            String password = Json.str(req, "password");
            if (username == null || !USERNAME.matcher(username).matches()) {
                return error("register", "invalid_username",
                        "Username must be 3-24 characters: letters, digits, underscore.");
            }
            if (password == null || password.length() < 8 || password.length() > 128) {
                return error("register", "invalid_password",
                        "Password must be 8-128 characters.");
            }
            char[] chars = password.toCharArray();
            try {
                Database.Account created = database.register(username, chars);
                log("Registered account: " + created.username);
                Map<String, Object> r = ok("register");
                r.put("username", created.username);
                return r; // note: registering does not log the session in
            } finally {
                Arrays.fill(chars, '\0');
            }
        }

        private Map<String, Object> login(Map<String, Object> req) {
            if (account != null) {
                return error("login", "already_authenticated", "Log out first.");
            }
            String username = Json.str(req, "username");
            String password = Json.str(req, "password");
            if (username == null || password == null) {
                return error("login", "invalid_credentials",
                        "Username or password is incorrect.");
            }
            char[] chars = password.toCharArray();
            Database.Account found;
            try {
                found = database.authenticate(username, chars);
            } finally {
                Arrays.fill(chars, '\0');
            }
            if (found == null) {
                return error("login", "invalid_credentials",
                        "Username or password is incorrect.");
            }
            synchronized (loginLock) {
                for (Session s : sessions) {
                    if (s != this && s.account == found) {
                        return error("login", "already_online",
                                "That account is already logged in.");
                    }
                }
                account = found;
            }
            log("Logged in: " + found.username);
            Map<String, Object> r = ok("login");
            r.put("username", found.username);
            r.put("characterCount", database.characterCount(found));
            return r;
        }

        private Map<String, Object> createCharacter(Map<String, Object> req)
                throws Database.Rejected, IOException {
            if (account == null) {
                return notAuthenticated("create_character");
            }
            String name = Json.str(req, "name");
            String className = Json.str(req, "className");
            if (className == null) {
                className = Json.str(req, "classId"); // "stormscribe" works too
            }
            if (className == null) {
                className = Json.str(req, "class"); // accepted alias
            }
            if (name != null) {
                name = name.trim();
            }
            if (name == null || name.length() < 2 || name.length() > 24
                    || !CHARACTER_NAME.matcher(name).matches()) {
                return error("create_character", "invalid_name",
                        "Name must be 2-24 characters: letters, with single spaces, "
                                + "hyphens or apostrophes between them.");
            }
            if (className == null) {
                return error("create_character", "invalid_class",
                        "Class must be one of: " + String.join(", ", Database.CLASSES) + ".");
            }
            Database.Character character =
                    database.createCharacter(account, name, className.trim());
            log("Character created: " + character.name() + " the " + character.className()
                    + " (" + account.username + ")");
            Map<String, Object> r = ok("create_character");
            r.put("character", database.snapshot(character));
            return r;
        }

        private Map<String, Object> listCharacters() {
            if (account == null) {
                return notAuthenticated("list_characters");
            }
            Map<String, Object> r = ok("list_characters");
            r.put("characters", new ArrayList<Object>(database.characterSnapshots(account)));
            return r;
        }

        /** The server-defined data the client builds its UI from. No auth, like hello. */
        private Map<String, Object> catalog() {
            Map<String, Object> r = ok("catalog");
            r.put("protocolVersion", PROTOCOL_VERSION);
            List<Object> zones = new ArrayList<>();
            GameData.ZONES.forEach(z -> zones.add(z.toJson()));
            r.put("zones", zones);
            List<Object> quests = new ArrayList<>();
            GameData.QUESTS.forEach(q -> quests.add(q.toJson()));
            r.put("quests", quests);
            List<Object> items = new ArrayList<>();
            GameData.ITEMS.forEach(i -> items.add(i.toJson()));
            r.put("items", items);
            r.put("gameDataVersion", GameData.GAME_DATA_VERSION);
            r.put("maxLevel", GameData.MAX_LEVEL);
            r.put("maxInventoryStacks", GameData.MAX_INVENTORY_STACKS);
            return r;
        }

        // ------------------------------------------- session state (protocol 2)

        private Database.Account requireAccount() throws Database.Rejected {
            if (account == null) {
                throw new Database.Rejected("not_authenticated", "Log in first.");
            }
            return account;
        }

        private Database.Character requireSelected() throws Database.Rejected {
            requireAccount();
            if (character == null) {
                throw new Database.Rejected("no_character_selected",
                        "Select a character first.");
            }
            return character;
        }

        private Database.Character requireInWorld() throws Database.Rejected {
            Database.Character selected = requireSelected();
            if (!inWorld) {
                throw new Database.Rejected("not_in_world", "Enter the world first.");
            }
            return selected;
        }

        private Database.Character findOwnCharacter(String name) throws Database.Rejected {
            Database.Character found = name == null ? null
                    : database.findCharacter(requireAccount(), name.trim());
            if (found == null) {
                throw new Database.Rejected("character_not_found",
                        "This account has no character with that name.");
            }
            return found;
        }

        private Map<String, Object> selectCharacter(Map<String, Object> req)
                throws Database.Rejected {
            requireAccount();
            if (inWorld) {
                throw new Database.Rejected("already_in_world",
                        "Leave the world before selecting another character.");
            }
            character = findOwnCharacter(Json.str(req, "name"));
            Map<String, Object> r = ok("select_character");
            r.put("character", database.snapshot(character));
            return r;
        }

        /**
         * Become present in the character's saved zone. An optional
         * {@code name} selects first, so a client can go from character
         * select to in-world in one request. The reply carries the full
         * character state and who else is in the zone; the zone is told.
         */
        private Map<String, Object> enterWorld(Map<String, Object> req)
                throws Database.Rejected, IOException {
            requireAccount();
            if (inWorld) {
                throw new Database.Rejected("already_in_world", "Already in the world.");
            }
            if (Json.str(req, "name") != null) {
                character = findOwnCharacter(Json.str(req, "name"));
            }
            Database.Character selected = requireSelected();
            database.enterWorld(selected);
            inWorld = true;
            String zoneId = database.zoneIdOf(selected);
            log(selected.name() + " entered " + zoneId + " (" + account.username + ")");
            notifyZone(zoneId, presenceEvent("entered", database.presenceJson(selected)));
            Map<String, Object> r = ok("enter_world");
            r.put("character", database.snapshot(selected));
            r.put("zoneId", zoneId);
            r.put("players", playersIn(zoneId));
            r.put("time", System.currentTimeMillis());
            return r;
        }

        private Map<String, Object> leaveWorld() throws Database.Rejected, IOException {
            Database.Character selected = requireInWorld();
            String zoneId = database.zoneIdOf(selected);
            Map<String, Object> was = database.presenceJson(selected);
            inWorld = false;
            database.saveNow();
            notifyZone(zoneId, presenceEvent("left", was));
            log(selected.name() + " left " + zoneId);
            Map<String, Object> r = ok("leave_world");
            r.put("character", database.snapshot(selected));
            return r;
        }

        /** Disconnect/logout cleanup: same notify-and-persist, but never throws. */
        private void leaveWorldQuietly() {
            if (inWorld && character != null) {
                String zoneId = database.zoneIdOf(character);
                Map<String, Object> was = database.presenceJson(character);
                inWorld = false;
                notifyZone(zoneId, presenceEvent("left", was));
            }
            try {
                database.saveIfDirty();
            } catch (IOException e) {
                log("Save on disconnect failed: " + e.getMessage());
            }
        }

        private Map<String, Object> characterState(Map<String, Object> req)
                throws Database.Rejected {
            Database.Character target = Json.str(req, "name") != null
                    ? findOwnCharacter(Json.str(req, "name")) : requireSelected();
            Map<String, Object> r = ok("character_state");
            r.put("character", database.snapshot(target));
            r.put("inWorld", inWorld && target == character);
            return r;
        }

        /** Explicit flush, e.g. before the client quits or a cutscene. */
        private Map<String, Object> saveCharacter() throws Database.Rejected, IOException {
            Database.Character selected = requireSelected();
            database.saveNow();
            Map<String, Object> r = ok("save_character");
            r.put("character", database.snapshot(selected));
            r.put("time", System.currentTimeMillis());
            return r;
        }

        private Map<String, Object> presence(Map<String, Object> req)
                throws Database.Rejected {
            requireAccount();
            String scope = Json.str(req, "scope");
            if (scope == null) {
                scope = "all";
            }
            List<Object> players;
            Map<String, Object> r = ok("presence");
            if ("zone".equals(scope)) {
                String zoneId = database.zoneIdOf(requireInWorld());
                players = playersIn(zoneId);
                r.put("zoneId", zoneId);
            } else if ("all".equals(scope)) {
                players = playersIn(null);
            } else {
                throw new Database.Rejected("invalid_scope",
                        "Scope must be \"all\" or \"zone\".");
            }
            r.put("scope", scope);
            r.put("players", players);
            r.put("count", players.size());
            return r;
        }

        /** In-world characters, in one zone or everywhere. Includes the caller. */
        private List<Object> playersIn(String zoneId) {
            List<Object> players = new ArrayList<>();
            for (Session s : sessions) {
                Database.Character c = s.character;
                if (s.inWorld && c != null
                        && (zoneId == null || zoneId.equals(database.zoneIdOf(c)))) {
                    players.add(database.presenceJson(c));
                }
            }
            return players;
        }

        private static Map<String, Object> presenceEvent(String type,
                                                         Map<String, Object> player) {
            Map<String, Object> event = ok("presence");
            event.put("event", true);
            event.put("type", type); // "entered" or "left"
            event.put("zoneId", player.get("zoneId"));
            event.put("player", player);
            event.put("time", System.currentTimeMillis());
            return event;
        }

        /** Send an event to every other in-world session in a zone. */
        private int notifyZone(String zoneId, Map<String, Object> event) {
            int delivered = 0;
            for (Session s : sessions) {
                Database.Character c = s.character;
                if (s != this && s.inWorld && c != null
                        && zoneId.equals(database.zoneIdOf(c))) {
                    try {
                        s.send(event);
                        delivered++;
                    } catch (IOException e) {
                        s.closeQuietly(); // dead peer; its own thread cleans up
                    }
                }
            }
            return delivered;
        }

        // ------------------------------------------------------ zone / position

        private Map<String, Object> positionUpdate(Map<String, Object> req)
                throws Database.Rejected, IOException {
            Database.Character selected = requireInWorld();
            String claimedZone = Json.str(req, "zoneId");
            if (claimedZone != null && !claimedZone.equals(database.zoneIdOf(selected))) {
                throw new Database.Rejected("zone_mismatch",
                        "You are in " + database.zoneIdOf(selected)
                                + "; use change_zone to move zones.");
            }
            double[] position = readPosition(req);
            if (position == null) {
                throw new Database.Rejected("invalid_position",
                        "Send position {x, y, z, yaw} in Unreal centimetres.");
            }
            Map<String, Object> r = ok("position_update");
            r.putAll(database.updatePosition(selected,
                    position[0], position[1], position[2], position[3]));
            return r;
        }

        private Map<String, Object> changeZone(Map<String, Object> req)
                throws Database.Rejected, IOException {
            Database.Character selected = requireInWorld();
            GameData.Zone zone = GameData.zoneById(Json.str(req, "zoneId"));
            if (zone == null && Json.str(req, "zone") != null) {
                zone = GameData.zoneByName(Json.str(req, "zone"));
            }
            if (zone == null) {
                throw new Database.Rejected("unknown_zone", "Zone must be one of: "
                        + String.join(", ", GameData.ZONES.stream()
                                .map(GameData.Zone::id).toList()) + ".");
            }
            String oldZoneId = database.zoneIdOf(selected);
            if (zone.id().equals(oldZoneId)) {
                throw new Database.Rejected("already_in_zone",
                        "Already in " + zone.name() + ".");
            }
            Map<String, Object> was = database.presenceJson(selected);
            // Entry position is optional; without one the zone spawn is used.
            double[] entry = req.containsKey("position") || req.containsKey("x")
                    ? readPosition(req) : null;
            if ((req.containsKey("position") || req.containsKey("x")) && entry == null) {
                throw new Database.Rejected("invalid_position",
                        "Send position {x, y, z, yaw} in Unreal centimetres, or omit it.");
            }
            Map<String, Object> r = ok("change_zone");
            r.putAll(database.changeZone(selected, zone, entry));
            notifyZone(oldZoneId, presenceEvent("left", was));
            notifyZone(zone.id(), presenceEvent("entered", database.presenceJson(selected)));
            log(selected.name() + " moved " + oldZoneId + " -> " + zone.id());
            r.put("players", playersIn(zone.id()));
            r.put("character", database.snapshot(selected));
            return r;
        }

        /**
         * {@code {"position":{"x":..,"y":..,"z":..,"yaw":..}}}, or the same
         * fields flat. Yaw is optional and normalised to (-180, 180].
         * Null if anything required is missing or not a finite number.
         */
        @SuppressWarnings("unchecked")
        private static double[] readPosition(Map<String, Object> req) {
            Map<String, Object> source = req.get("position") instanceof Map
                    ? (Map<String, Object>) req.get("position") : req;
            Double x = finiteNumber(source.get("x"));
            Double y = finiteNumber(source.get("y"));
            Double z = finiteNumber(source.get("z"));
            Double yaw = source.containsKey("yaw") ? finiteNumber(source.get("yaw")) : 0.0;
            if (x == null || y == null || z == null || yaw == null) {
                return null;
            }
            double normalisedYaw = ((yaw + 180.0) % 360.0 + 360.0) % 360.0 - 180.0;
            return new double[] {x, y, z, normalisedYaw == -180.0 ? 180.0 : normalisedYaw};
        }

        private static Double finiteNumber(Object v) {
            return v instanceof Number n && Double.isFinite(n.doubleValue())
                    ? n.doubleValue() : null;
        }

        /** Integral field, or null if absent / not a whole number. */
        private static Integer intField(Map<String, Object> req, String key) {
            if (req.get(key) instanceof Number n
                    && n.doubleValue() == Math.rint(n.doubleValue())
                    && Math.abs(n.doubleValue()) <= Integer.MAX_VALUE) {
                return n.intValue();
            }
            return null;
        }

        // ------------------------------------------------------- quests / items

        private Map<String, Object> questAccept(Map<String, Object> req)
                throws Database.Rejected, IOException {
            Map<String, Object> r = ok("quest_accept");
            r.putAll(database.questAccept(requireInWorld(), Json.str(req, "questId")));
            return r;
        }

        private Map<String, Object> questProgress(Map<String, Object> req)
                throws Database.Rejected, IOException {
            Database.Character selected = requireInWorld();
            Integer progress = intField(req, "progress");
            if (progress == null) {
                throw new Database.Rejected("invalid_progress",
                        "Send progress as a whole number.");
            }
            Map<String, Object> r = ok("quest_progress");
            r.putAll(database.questProgress(selected, Json.str(req, "questId"), progress));
            return r;
        }

        private Map<String, Object> questComplete(Map<String, Object> req)
                throws Database.Rejected, IOException {
            Map<String, Object> r = ok("quest_complete");
            r.putAll(database.questComplete(requireInWorld(), Json.str(req, "questId")));
            return r;
        }

        private Map<String, Object> questAbandon(Map<String, Object> req)
                throws Database.Rejected, IOException {
            Map<String, Object> r = ok("quest_abandon");
            r.putAll(database.questAbandon(requireInWorld(), Json.str(req, "questId")));
            return r;
        }

        private Map<String, Object> itemUse(Map<String, Object> req)
                throws Database.Rejected, IOException {
            Map<String, Object> r = ok("item_use");
            r.putAll(database.itemUse(requireInWorld(), Json.str(req, "itemId")));
            return r;
        }

        private Map<String, Object> itemDiscard(Map<String, Object> req)
                throws Database.Rejected, IOException {
            Database.Character selected = requireInWorld();
            Integer quantity = req.containsKey("quantity") ? intField(req, "quantity") : 1;
            if (quantity == null) {
                throw new Database.Rejected("invalid_quantity",
                        "Send quantity as a whole number.");
            }
            Map<String, Object> r = ok("item_discard");
            r.putAll(database.itemDiscard(selected, Json.str(req, "itemId"), quantity));
            return r;
        }

        private Map<String, Object> chat(Map<String, Object> req) {
            if (account == null) {
                return notAuthenticated("chat");
            }
            String channel = Json.str(req, "channel");
            if (channel == null) {
                channel = "global";
            }
            if (!"global".equals(channel) && !"zone".equals(channel)) {
                return error("chat", "unknown_channel",
                        "Channels are \"global\" and \"zone\".");
            }
            if ("zone".equals(channel) && (!inWorld || character == null)) {
                return error("chat", "not_in_world",
                        "Zone chat needs a character in the world.");
            }
            String text = Json.str(req, "text");
            if (text == null || text.isBlank() || text.length() > 500
                    || text.chars().anyMatch(c -> c < 0x20)) {
                return error("chat", "invalid_text",
                        "Chat text must be 1-500 characters with no control characters.");
            }
            Map<String, Object> event = ok("chat");
            event.put("event", true);
            event.put("channel", channel);
            // The character speaks once one is selected, as protocol v1 promised;
            // before that (character select screen) it is the account name.
            event.put("from", character != null ? character.name() : account.username);
            if ("zone".equals(channel)) {
                event.put("zoneId", database.zoneIdOf(character));
            }
            event.put("text", text);
            event.put("time", System.currentTimeMillis());
            int delivered;
            if ("zone".equals(channel)) {
                delivered = notifyZone(database.zoneIdOf(character), event);
            } else {
                delivered = 0;
                for (Session s : sessions) {
                    if (s != this && s.account != null) {
                        try {
                            s.send(event);
                            delivered++;
                        } catch (IOException e) {
                            s.closeQuietly(); // dead peer; its own thread cleans up
                        }
                    }
                }
            }
            // The sender gets this acknowledgement, not its own event back.
            Map<String, Object> r = ok("chat");
            r.put("channel", channel);
            r.put("delivered", delivered);
            return r;
        }

        private Map<String, Object> logout() {
            if (account == null) {
                return notAuthenticated("logout");
            }
            leaveWorldQuietly(); // saves the character and tells the zone
            log("Logged out: " + account.username);
            account = null;
            character = null;
            return ok("logout");
        }

        private Map<String, Object> quit() {
            quitRequested = true;
            Map<String, Object> r = ok("quit");
            r.put("message", "Farewell, Thawwarden.");
            return r;
        }
    }

    // ---------------------------------------------------------------- helpers

    private static Map<String, Object> ok(String op) {
        Map<String, Object> r = Json.obj();
        r.put("ok", true);
        r.put("op", op);
        return r;
    }

    private static Map<String, Object> error(String op, String code, String message) {
        Map<String, Object> r = Json.obj();
        r.put("ok", false);
        if (op != null) {
            r.put("op", op);
        }
        r.put("error", code);
        r.put("message", message);
        return r;
    }

    private static Map<String, Object> notAuthenticated(String op) {
        return error(op, "not_authenticated", "Log in first.");
    }

    private static final class LineTooLong extends IOException {
        private static final long serialVersionUID = 1L;
    }

    /** Read one '\n'-terminated line (a trailing '\r' is stripped), with a hard cap. */
    private static String readLineLimited(Reader in) throws IOException {
        StringBuilder line = new StringBuilder();
        int c;
        while ((c = in.read()) != -1) {
            if (c == '\n') {
                break;
            }
            if (line.length() >= MAX_LINE_CHARS) {
                throw new LineTooLong();
            }
            line.append((char) c);
        }
        if (c == -1 && line.length() == 0) {
            return null;
        }
        String result = line.toString();
        return result.endsWith("\r") ? result.substring(0, result.length() - 1) : result;
    }

    // -------------------------------------------------------------------- main

    public static void main(String[] args) {
        try {
            Map<String, String> cli = new java.util.LinkedHashMap<>();
            for (String arg : args) {
                if (arg.equals("--help") || arg.equals("-h")) {
                    System.out.println("Usage: EverthawServer [--port=7777] "
                            + "[--bind=127.0.0.1] [--data=data/everthaw-db.json] "
                            + "[--config=server.properties]");
                    return;
                }
                int eq = arg.indexOf('=');
                if (!arg.startsWith("--") || eq < 0) {
                    System.err.println("Unrecognized argument: " + arg + " (try --help)");
                    System.exit(2);
                }
                cli.put(arg.substring(2, eq), arg.substring(eq + 1));
            }

            Properties props = new Properties();
            Path configPath = Path.of(cli.getOrDefault("config", "server.properties"));
            if (Files.exists(configPath)) {
                try (Reader r = Files.newBufferedReader(configPath, StandardCharsets.UTF_8)) {
                    props.load(r);
                }
            } else if (cli.containsKey("config")) {
                System.err.println("Config file not found: " + configPath);
                System.exit(2);
            }

            String portText = firstNonNull(cli.get("port"), System.getenv("EVERTHAW_PORT"),
                    props.getProperty("port"), String.valueOf(DEFAULT_PORT));
            int port;
            try {
                port = Integer.parseInt(portText.trim());
                if (port < 0 || port > 65535) {
                    throw new NumberFormatException("out of range");
                }
            } catch (NumberFormatException e) {
                System.err.println("Invalid port: " + portText);
                System.exit(2);
                return;
            }
            String bind = firstNonNull(cli.get("bind"), System.getenv("EVERTHAW_BIND"),
                    props.getProperty("bind"), "127.0.0.1").trim();
            String data = firstNonNull(cli.get("data"), System.getenv("EVERTHAW_DATA"),
                    props.getProperty("dataFile"), "data/everthaw-db.json").trim();

            EverthawServer server = new EverthawServer(port, bind, Path.of(data));
            Runtime.getRuntime().addShutdownHook(new Thread(server::close, "everthaw-shutdown"));
            server.start();
            log("Press Ctrl+C to stop.");
            server.awaitTermination();
        } catch (IOException e) {
            System.err.println("Everthaw server failed to start: " + e.getMessage());
            System.err.println("Is another server already using that port?");
            System.exit(1);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
    }

    private static String firstNonNull(String... values) {
        for (String v : values) {
            if (v != null && !v.isBlank()) {
                return v;
            }
        }
        return null;
    }
}
