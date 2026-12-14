package com.everthaw.server;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.AtomicMoveNotSupportedException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/**
 * Accounts and characters, persisted to one JSON file
 * ({@code data/everthaw-db.json} by default).
 *
 * <p>Every mutation rewrites the file atomically-ish: the new content is
 * written to a temporary file in the same directory, then moved over the old
 * file ({@code ATOMIC_MOVE} where the filesystem supports it), so a crash
 * mid-save leaves either the old or the new file, never half of one. All
 * public methods are synchronized; this class is the server's single lock for
 * account state. That is plenty for a development foundation and the wrong
 * design for thousands of concurrent players — see PROTOCOL.md, "Limitations".
 *
 * <p>A corrupt data file fails startup loudly rather than being overwritten.
 */
public final class Database {

    /** The nine Thawwarden classes. Order is the order shown to clients. */
    public static final List<String> CLASSES = List.of(
            "Oathbound", "Wallbreaker", "Ragewright",
            "Riftknife", "Stormscribe", "Hexbroker",
            "Gravechaplain", "Wildcontractor", "Songsmith");

    public static final String START_ZONE = "The Meltwater Shallows";
    public static final String START_QUEST_STAGE = "prologue";
    public static final int MAX_CHARACTERS_PER_ACCOUNT = 8;

    public record Character(String name, String className, int level, long xp,
                            long thawmarks, String zone, String questStage,
                            long createdAt) {
        public Map<String, Object> toJson() {
            Map<String, Object> m = Json.obj();
            m.put("name", name);
            m.put("className", className);
            m.put("level", level);
            m.put("xp", xp);
            m.put("thawmarks", thawmarks);
            m.put("zone", zone);
            m.put("questStage", questStage);
            m.put("createdAt", createdAt);
            return m;
        }

        static Character fromJson(Map<String, Object> m) {
            return new Character(
                    requireString(m, "name"),
                    requireString(m, "className"),
                    (int) requireLong(m, "level"),
                    requireLong(m, "xp"),
                    requireLong(m, "thawmarks"),
                    requireString(m, "zone"),
                    requireString(m, "questStage"),
                    requireLong(m, "createdAt"));
        }
    }

    public static final class Account {
        public final String username; // as registered (display case)
        final Passwords.Stored password;
        final long createdAt;
        final List<Character> characters = new ArrayList<>();

        Account(String username, Passwords.Stored password, long createdAt) {
            this.username = username;
            this.password = password;
            this.createdAt = createdAt;
        }
    }

    /** A validation failure carrying the protocol error code to send back. */
    public static final class Rejected extends Exception {
        private static final long serialVersionUID = 1L;

        public final String code;

        public Rejected(String code, String message) {
            super(message);
            this.code = code;
        }
    }

    private final Path file;
    /** Keyed by lower-cased username: usernames are unique case-insensitively. */
    private final Map<String, Account> accounts = new LinkedHashMap<>();

    public Database(Path file) throws IOException {
        this.file = file.toAbsolutePath();
        if (Files.exists(this.file)) {
            load();
        }
    }

    public Path file() {
        return file;
    }

    public synchronized int accountCount() {
        return accounts.size();
    }

    // -------------------------------------------------------------- accounts

    public synchronized Account register(String username, char[] password)
            throws Rejected, IOException {
        String key = username.toLowerCase(Locale.ROOT);
        if (accounts.containsKey(key)) {
            throw new Rejected("username_taken", "That username is already registered.");
        }
        Account account = new Account(username, Passwords.hash(password),
                System.currentTimeMillis());
        accounts.put(key, account);
        try {
            save();
        } catch (IOException e) {
            accounts.remove(key); // do not keep an account we failed to persist
            throw e;
        }
        return account;
    }

    /** The account if the password matches, otherwise null (no hint which part failed). */
    public synchronized Account authenticate(String username, char[] password) {
        Account account = accounts.get(username.toLowerCase(Locale.ROOT));
        if (account == null) {
            Passwords.verifyDummy(password);
            return null;
        }
        return Passwords.verify(password, account.password) ? account : null;
    }

    // ------------------------------------------------------------ characters

    public synchronized Character createCharacter(Account account, String name,
                                                  String className)
            throws Rejected, IOException {
        String canonicalClass = null;
        for (String c : CLASSES) {
            if (c.equalsIgnoreCase(className)) {
                canonicalClass = c;
                break;
            }
        }
        if (canonicalClass == null) {
            throw new Rejected("invalid_class",
                    "Class must be one of: " + String.join(", ", CLASSES) + ".");
        }
        for (Character existing : account.characters) {
            if (existing.name().equalsIgnoreCase(name)) {
                throw new Rejected("character_name_taken",
                        "This account already has a character with that name.");
            }
        }
        if (account.characters.size() >= MAX_CHARACTERS_PER_ACCOUNT) {
            throw new Rejected("character_limit",
                    "An account may hold at most " + MAX_CHARACTERS_PER_ACCOUNT
                            + " characters.");
        }
        // The server, not the client, decides starting state.
        Character character = new Character(name, canonicalClass, 1, 0L, 0L,
                START_ZONE, START_QUEST_STAGE, System.currentTimeMillis());
        account.characters.add(character);
        try {
            save();
        } catch (IOException e) {
            account.characters.remove(character);
            throw e;
        }
        return character;
    }

    public synchronized List<Character> charactersOf(Account account) {
        return List.copyOf(account.characters);
    }

    // ------------------------------------------------------------ persistence

    private void save() throws IOException {
        Map<String, Object> root = Json.obj();
        root.put("version", 1);
        List<Object> accountList = new ArrayList<>();
        for (Account a : accounts.values()) {
            Map<String, Object> m = Json.obj();
            m.put("username", a.username);
            m.put("salt", a.password.saltBase64());
            m.put("passwordHash", a.password.hashBase64());
            m.put("pbkdf2Iterations", a.password.iterations());
            m.put("createdAt", a.createdAt);
            List<Object> chars = new ArrayList<>();
            for (Character c : a.characters) {
                chars.add(c.toJson());
            }
            m.put("characters", chars);
            accountList.add(m);
        }
        root.put("accounts", accountList);

        Files.createDirectories(file.getParent());
        Path temp = file.resolveSibling(file.getFileName() + ".tmp");
        Files.writeString(temp, Json.stringify(root) + "\n", StandardCharsets.UTF_8);
        try {
            Files.move(temp, file, StandardCopyOption.ATOMIC_MOVE,
                    StandardCopyOption.REPLACE_EXISTING);
        } catch (AtomicMoveNotSupportedException e) {
            Files.move(temp, file, StandardCopyOption.REPLACE_EXISTING);
        }
    }

    @SuppressWarnings("unchecked")
    private void load() throws IOException {
        String text = Files.readString(file, StandardCharsets.UTF_8);
        if (text.isBlank()) {
            return; // an empty file is an empty world
        }
        Map<String, Object> root;
        try {
            root = Json.parseObject(text);
        } catch (RuntimeException e) {
            throw new IOException("Data file " + file + " is not valid JSON ("
                    + e.getMessage() + "). Refusing to overwrite it; fix or move it aside.", e);
        }
        Object version = root.get("version");
        if (!(version instanceof Number) || ((Number) version).longValue() != 1L) {
            throw new IOException("Data file " + file + " has unsupported version: " + version);
        }
        Object accountList = root.get("accounts");
        if (!(accountList instanceof List)) {
            throw new IOException("Data file " + file + " has no accounts array.");
        }
        try {
            for (Object item : (List<Object>) accountList) {
                Map<String, Object> m = (Map<String, Object>) item;
                Account account = new Account(
                        requireString(m, "username"),
                        new Passwords.Stored(requireString(m, "salt"),
                                requireString(m, "passwordHash"),
                                (int) requireLong(m, "pbkdf2Iterations")),
                        requireLong(m, "createdAt"));
                Object chars = m.get("characters");
                if (chars instanceof List) {
                    for (Object c : (List<Object>) chars) {
                        account.characters.add(Character.fromJson((Map<String, Object>) c));
                    }
                }
                accounts.put(account.username.toLowerCase(Locale.ROOT), account);
            }
        } catch (RuntimeException e) {
            throw new IOException("Data file " + file + " is malformed (" + e.getMessage()
                    + "). Refusing to overwrite it; fix or move it aside.", e);
        }
    }

    private static String requireString(Map<String, Object> m, String key) {
        String v = Json.str(m, key);
        if (v == null) {
            throw new IllegalStateException("missing string field '" + key + "'");
        }
        return v;
    }

    private static long requireLong(Map<String, Object> m, String key) {
        Object v = m.get(key);
        if (!(v instanceof Number)) {
            throw new IllegalStateException("missing numeric field '" + key + "'");
        }
        return ((Number) v).longValue();
    }
}
