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
 * due. This is the backend <em>foundation</em> for its Thawwardens: accounts,
 * characters, sessions and global chat over TCP, newline-delimited JSON
 * (see PROTOCOL.md). It is deliberately not a complete MMO — no world
 * simulation, movement, combat or quests live here yet, and the Unreal client
 * slice in this package plays offline until it is wired to this protocol.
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
    public static final String VERSION = "0.1.0";
    public static final int PROTOCOL_VERSION = 1;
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
                case "create_character" -> createCharacter(req);
                case "list_characters" -> listCharacters();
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
            r.put("classes", new ArrayList<Object>(Database.CLASSES));
            r.put("startZone", Database.START_ZONE);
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
            r.put("characterCount", database.charactersOf(found).size());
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
            r.put("character", character.toJson());
            return r;
        }

        private Map<String, Object> listCharacters() {
            if (account == null) {
                return notAuthenticated("list_characters");
            }
            List<Object> list = new ArrayList<>();
            for (Database.Character c : database.charactersOf(account)) {
                list.add(c.toJson());
            }
            Map<String, Object> r = ok("list_characters");
            r.put("characters", list);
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
            if (!"global".equals(channel)) {
                return error("chat", "unknown_channel",
                        "Only the \"global\" channel exists so far.");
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
            event.put("from", account.username);
            event.put("text", text);
            event.put("time", System.currentTimeMillis());
            int delivered = 0;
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
            log("Logged out: " + account.username);
            account = null;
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
