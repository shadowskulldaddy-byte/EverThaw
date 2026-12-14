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
 * ({@code data/everthaw-db.json} by default), and the server's single lock
 * for all of that state: every public method is synchronized, and a
 * {@link Character}'s fields are only ever read or written under this lock.
 *
 * <p>Version 0.2 characters carry full session state — level, XP, thawmarks,
 * health, canonical zone ID, position, quest state and inventory — and every
 * mutation of it goes through a validating method here. Clients never set
 * XP, currency, health or inventory directly; those change only as the
 * server-computed result of a quest completion or an item use (see
 * {@link GameData}).
 *
 * <p>Persistence: every mutation except position checkpoints rewrites the
 * file immediately, atomically-ish (temporary file in the same directory,
 * then {@code ATOMIC_MOVE} where supported), and is rolled back in memory if
 * the write fails. Position checkpoints are marked dirty and flushed at most
 * every {@value #POSITION_SAVE_INTERVAL_MS} ms, plus on save, leave-world,
 * logout, disconnect and shutdown — rewriting the whole world file for every
 * movement checkpoint would be silly even at this scale.
 *
 * <p>Data file version 2. A version 1 file (server 0.1) loads with defaults
 * filled in — display zone name mapped to its canonical ID, full health,
 * starting kit, spawn position — and is rewritten as version 2 on the first
 * mutation. That is one-way: a 0.1 server refuses a version 2 file rather
 * than silently dropping the new state, so back the file up before upgrading.
 * A corrupt file fails startup loudly rather than being overwritten.
 */
public final class Database {

    /** The nine Thawwarden classes, display case. Order is the order shown to clients. */
    public static final List<String> CLASSES = List.of(
            "Oathbound", "Wallbreaker", "Ragewright",
            "Riftknife", "Stormscribe", "Hexbroker",
            "Gravechaplain", "Wildcontractor", "Songsmith");

    /** The same nine as stable IDs: display name lower-cased, by construction. */
    public static final List<String> CLASS_IDS =
            CLASSES.stream().map(c -> c.toLowerCase(Locale.ROOT)).toList();

    public static final String START_ZONE_ID = "meltwater_shallows";
    /** Display name of the start zone, kept for protocol version 1 clients. */
    public static final String START_ZONE = "The Meltwater Shallows";
    public static final String START_QUEST_STAGE = "act_1";
    public static final int MAX_CHARACTERS_PER_ACCOUNT = 8;

    static final int DATA_VERSION = 2;
    static final long POSITION_SAVE_INTERVAL_MS = 10_000;

    /**
     * Movement sanity, in Unreal centimetres. A sprinting character does
     * roughly 1,000 cm/s; 3,000 plus 2,000 of slack per checkpoint leaves room
     * for mounts, falls and lag spikes while still catching a teleport across
     * the map. This is a speed bump against casual cheating, not anti-cheat:
     * only a server that simulates movement can truly own position.
     */
    static final double MAX_SPEED_CM_PER_SECOND = 3_000.0;
    static final double POSITION_SLACK_CM = 2_000.0;

    /** One character's progress on one quest. Abandoned quests are removed. */
    static final class QuestState {
        String status; // "active" or "completed"
        int progress;
        long acceptedAt;
        long updatedAt;
        long completedAt; // 0 while active

        Map<String, Object> toJson(String questId) {
            Map<String, Object> m = Json.obj();
            m.put("questId", questId);
            m.put("status", status);
            m.put("progress", progress);
            GameData.Quest quest = GameData.questById(questId);
            if (quest != null) {
                m.put("target", quest.target());
            }
            m.put("acceptedAt", acceptedAt);
            m.put("updatedAt", updatedAt);
            m.put("completedAt", completedAt);
            return m;
        }
    }

    /**
     * A character. Mutable, and only touched under the {@link Database} lock;
     * other code works with the JSON snapshots the database hands out.
     */
    public static final class Character {
        final String name;
        final String className; // display case, e.g. "Stormscribe"
        int level;
        long xp; // lifetime total, never spent
        long thawmarks;
        int health;
        String zoneId;
        double x;
        double y;
        double z;
        double yaw;
        String questStage; // coarse story summary kept from protocol v1
        final Map<String, QuestState> quests = new LinkedHashMap<>();
        final Map<String, Integer> inventory = new LinkedHashMap<>();
        final long createdAt;
        long lastPlayedAt;
        /** When the last position checkpoint was accepted; 0 = none this visit. Not persisted. */
        transient long lastPositionAt;

        Character(String name, String className, long createdAt) {
            this.name = name;
            this.className = className;
            this.createdAt = createdAt;
        }

        public String name() {
            return name;
        }

        public String className() {
            return className;
        }

        String classId() {
            return className.toLowerCase(Locale.ROOT);
        }

        int maxHealth() {
            return GameData.maxHealth(classId(), level);
        }

        GameData.Zone zone() {
            GameData.Zone zone = GameData.zoneById(zoneId);
            return zone != null ? zone : GameData.zoneById(START_ZONE_ID);
        }

        /** Full state, as sent to the owning client and written to disk. */
        Map<String, Object> toJson() {
            Map<String, Object> m = Json.obj();
            m.put("name", name);
            m.put("className", className);
            m.put("classId", classId());
            m.put("level", level);
            m.put("xp", xp);
            m.put("xpForNextLevel",
                    level >= GameData.MAX_LEVEL ? null : GameData.xpForLevel(level + 1));
            m.put("thawmarks", thawmarks);
            m.put("health", health);
            m.put("maxHealth", maxHealth());
            m.put("zoneId", zoneId);
            m.put("zone", zone().name()); // v1 clients read the display name
            m.put("position", GameData.positionJson(x, y, z, yaw));
            m.put("questStage", questStage);
            List<Object> questList = new ArrayList<>();
            quests.forEach((id, state) -> questList.add(state.toJson(id)));
            m.put("quests", questList);
            List<Object> items = new ArrayList<>();
            inventory.forEach((id, quantity) -> {
                Map<String, Object> entry = Json.obj();
                entry.put("itemId", id);
                entry.put("quantity", quantity);
                items.add(entry);
            });
            m.put("inventory", items);
            m.put("createdAt", createdAt);
            m.put("lastPlayedAt", lastPlayedAt);
            return m;
        }

        /** What other players may see: no currency, inventory, or account name. */
        Map<String, Object> toPresenceJson() {
            Map<String, Object> m = Json.obj();
            m.put("name", name);
            m.put("classId", classId());
            m.put("className", className);
            m.put("level", level);
            m.put("zoneId", zoneId);
            m.put("position", GameData.positionJson(x, y, z, yaw));
            return m;
        }

        @SuppressWarnings("unchecked")
        static Character fromJson(Map<String, Object> m) {
            Character c = new Character(requireString(m, "name"),
                    requireString(m, "className"), requireLong(m, "createdAt"));
            c.level = clamp((int) requireLong(m, "level"), 1, GameData.MAX_LEVEL);
            c.xp = Math.max(0, requireLong(m, "xp"));
            c.thawmarks = Math.max(0, requireLong(m, "thawmarks"));
            c.questStage = requireString(m, "questStage");

            // Zone: canonical ID in v2; v1 stored only the display name.
            GameData.Zone zone = GameData.zoneById(Json.str(m, "zoneId"));
            if (zone == null) {
                zone = GameData.zoneByName(Json.str(m, "zone"));
            }
            if (zone == null) {
                zone = GameData.zoneById(START_ZONE_ID);
            }
            c.zoneId = zone.id();
            c.x = zone.spawnX();
            c.y = zone.spawnY();
            c.z = zone.spawnZ();
            if (m.get("position") instanceof Map<?, ?> raw) {
                Map<String, Object> p = (Map<String, Object>) raw;
                c.x = numberOr(p.get("x"), c.x);
                c.y = numberOr(p.get("y"), c.y);
                c.z = numberOr(p.get("z"), c.z);
                c.yaw = numberOr(p.get("yaw"), 0.0);
                if (!zone.contains(c.x, c.y, c.z)) {
                    c.x = zone.spawnX();
                    c.y = zone.spawnY();
                    c.z = zone.spawnZ();
                }
            }

            c.health = m.get("health") instanceof Number n
                    ? clamp(n.intValue(), 0, c.maxHealth()) : c.maxHealth();
            c.lastPlayedAt = m.get("lastPlayedAt") instanceof Number n ? n.longValue() : 0;

            if (m.get("quests") instanceof List<?> questList) {
                for (Object item : questList) {
                    Map<String, Object> q = (Map<String, Object>) item;
                    QuestState state = new QuestState();
                    state.status = "completed".equals(Json.str(q, "status"))
                            ? "completed" : "active";
                    state.progress = Math.max(0, (int) requireLong(q, "progress"));
                    state.acceptedAt = longOr(q.get("acceptedAt"), 0);
                    state.updatedAt = longOr(q.get("updatedAt"), 0);
                    state.completedAt = longOr(q.get("completedAt"), 0);
                    // Unknown quest IDs are kept, not dropped: a catalog edit
                    // must not erase a character's history.
                    c.quests.put(requireString(q, "questId"), state);
                }
            }
            if (m.get("inventory") instanceof List<?> items) {
                for (Object item : items) {
                    Map<String, Object> entry = (Map<String, Object>) item;
                    int quantity = (int) requireLong(entry, "quantity");
                    if (quantity > 0) {
                        c.inventory.put(requireString(entry, "itemId"), quantity);
                    }
                }
            } else {
                c.inventory.putAll(GameData.STARTING_INVENTORY); // migrated v1 character
            }
            return c;
        }

        /** Put back a snapshot taken before a mutation whose save failed. */
        void restoreFrom(Character other) {
            level = other.level;
            xp = other.xp;
            thawmarks = other.thawmarks;
            health = other.health;
            zoneId = other.zoneId;
            x = other.x;
            y = other.y;
            z = other.z;
            yaw = other.yaw;
            questStage = other.questStage;
            quests.clear();
            quests.putAll(other.quests);
            inventory.clear();
            inventory.putAll(other.inventory);
            lastPlayedAt = other.lastPlayedAt;
            lastPositionAt = other.lastPositionAt;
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
        /** Extra fields for the error response (e.g. the server's position), or null. */
        public final Map<String, Object> details;

        public Rejected(String code, String message) {
            this(code, message, null);
        }

        public Rejected(String code, String message, Map<String, Object> details) {
            super(message);
            this.code = code;
            this.details = details;
        }
    }

    private final Path file;
    /** Keyed by lower-cased username: usernames are unique case-insensitively. */
    private final Map<String, Account> accounts = new LinkedHashMap<>();
    private boolean dirty; // unsaved position checkpoints
    private long lastSaveAt;
    private int loadedVersion = DATA_VERSION;

    public Database(Path file) throws IOException {
        this.file = file.toAbsolutePath();
        if (Files.exists(this.file)) {
            load();
        }
    }

    public Path file() {
        return file;
    }

    /** Data file version found on disk; below {@link #DATA_VERSION} means migrated. */
    public int loadedVersion() {
        return loadedVersion;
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
            if (c.equalsIgnoreCase(className)) { // accepts "Stormscribe" and "stormscribe"
                canonicalClass = c;
                break;
            }
        }
        if (canonicalClass == null) {
            throw new Rejected("invalid_class",
                    "Class must be one of: " + String.join(", ", CLASSES) + ".");
        }
        for (Character existing : account.characters) {
            if (existing.name.equalsIgnoreCase(name)) {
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
        Character character = new Character(name, canonicalClass, System.currentTimeMillis());
        character.level = 1;
        character.health = character.maxHealth();
        character.zoneId = START_ZONE_ID;
        GameData.Zone start = GameData.zoneById(START_ZONE_ID);
        character.x = start.spawnX();
        character.y = start.spawnY();
        character.z = start.spawnZ();
        character.questStage = START_QUEST_STAGE;
        character.inventory.putAll(GameData.STARTING_INVENTORY);
        account.characters.add(character);
        try {
            save();
        } catch (IOException e) {
            account.characters.remove(character);
            throw e;
        }
        return character;
    }

    public synchronized List<Map<String, Object>> characterSnapshots(Account account) {
        List<Map<String, Object>> list = new ArrayList<>();
        for (Character c : account.characters) {
            list.add(c.toJson());
        }
        return list;
    }

    public synchronized int characterCount(Account account) {
        return account.characters.size();
    }

    /** This account's character with that name (any case), or null. */
    public synchronized Character findCharacter(Account account, String name) {
        for (Character c : account.characters) {
            if (c.name.equalsIgnoreCase(name)) {
                return c;
            }
        }
        return null;
    }

    public synchronized Map<String, Object> snapshot(Character character) {
        return character.toJson();
    }

    public synchronized Map<String, Object> presenceJson(Character character) {
        return character.toPresenceJson();
    }

    public synchronized String zoneIdOf(Character character) {
        return character.zoneId;
    }

    /** Stamp the visit and reset movement validation; the client places the pawn. */
    public synchronized void enterWorld(Character character) throws IOException {
        character.lastPlayedAt = System.currentTimeMillis();
        character.lastPositionAt = 0;
        save();
    }

    /** Flush everything, including position checkpoints. */
    public synchronized void saveNow() throws IOException {
        save();
    }

    public synchronized void saveIfDirty() throws IOException {
        if (dirty) {
            save();
        }
    }

    // ------------------------------------------------------- zone / position

    /**
     * Accept a movement checkpoint. The first checkpoint after entering the
     * world or changing zone is taken at face value (within zone bounds),
     * because only the client knows where its PlayerStart actually put the
     * pawn; after that, distance over elapsed time is capped. A rejection
     * carries the server's position so the client can snap back.
     */
    public synchronized Map<String, Object> updatePosition(Character c, double x, double y,
                                                           double z, double yaw)
            throws Rejected, IOException {
        GameData.Zone zone = c.zone();
        if (!zone.contains(x, y, z)) {
            throw new Rejected("invalid_position",
                    "That position is outside " + zone.name() + ".", positionDetails(c));
        }
        long now = System.currentTimeMillis();
        if (c.lastPositionAt > 0) {
            double elapsedSeconds = Math.max(0, now - c.lastPositionAt) / 1000.0;
            double allowed = MAX_SPEED_CM_PER_SECOND * elapsedSeconds + POSITION_SLACK_CM;
            double distance = Math.sqrt(sq(x - c.x) + sq(y - c.y) + sq(z - c.z));
            if (distance > allowed) {
                throw new Rejected("invalid_position",
                        "Moved further than is possible since the last checkpoint.",
                        positionDetails(c));
            }
        }
        c.x = x;
        c.y = y;
        c.z = z;
        c.yaw = yaw;
        c.lastPositionAt = now;
        dirty = true;
        if (now - lastSaveAt >= POSITION_SAVE_INTERVAL_MS) {
            save();
        }
        Map<String, Object> r = Json.obj();
        r.put("zoneId", c.zoneId);
        r.put("position", GameData.positionJson(c.x, c.y, c.z, c.yaw));
        r.put("time", now);
        return r;
    }

    /**
     * Move to another zone, at the client's validated entry position or the
     * zone spawn. There is no adjacency or gate check yet — the server has no
     * level geometry, so which exits exist is client knowledge for now, and
     * PROTOCOL.md says so.
     */
    public synchronized Map<String, Object> changeZone(Character c, GameData.Zone zone,
                                                       double[] entryPosition)
            throws Rejected, IOException {
        double x = entryPosition != null ? entryPosition[0] : zone.spawnX();
        double y = entryPosition != null ? entryPosition[1] : zone.spawnY();
        double z = entryPosition != null ? entryPosition[2] : zone.spawnZ();
        double yaw = entryPosition != null ? entryPosition[3] : 0.0;
        if (!zone.contains(x, y, z)) {
            throw new Rejected("invalid_position",
                    "That entry position is outside " + zone.name() + ".", positionDetails(c));
        }
        Character before = copyOf(c);
        c.zoneId = zone.id();
        c.x = x;
        c.y = y;
        c.z = z;
        c.yaw = yaw;
        c.lastPositionAt = 0; // first checkpoint in the new zone is trusted, as on entry
        c.lastPlayedAt = System.currentTimeMillis();
        saveOrRestore(c, before);
        Map<String, Object> r = Json.obj();
        r.put("zoneId", c.zoneId);
        r.put("zone", zone.name());
        r.put("position", GameData.positionJson(c.x, c.y, c.z, c.yaw));
        return r;
    }

    private static Map<String, Object> positionDetails(Character c) {
        Map<String, Object> details = Json.obj();
        details.put("zoneId", c.zoneId);
        details.put("position", GameData.positionJson(c.x, c.y, c.z, c.yaw));
        return details;
    }

    // ---------------------------------------------------------------- quests

    public synchronized Map<String, Object> questAccept(Character c, String questId)
            throws Rejected, IOException {
        GameData.Quest quest = requireQuest(questId);
        QuestState existing = c.quests.get(questId);
        if (existing != null) {
            throw new Rejected("completed".equals(existing.status)
                    ? "quest_completed" : "quest_already_active",
                    "completed".equals(existing.status)
                            ? "That quest is already completed."
                            : "That quest is already active.");
        }
        // recommendedLevel is advisory, not a gate: contract XP alone lands
        // one level below each next recommendation (see GameData.Quest).
        if (quest.prerequisiteQuestId() != null) {
            QuestState prerequisite = c.quests.get(quest.prerequisiteQuestId());
            if (prerequisite == null || !"completed".equals(prerequisite.status)) {
                GameData.Quest needed = GameData.questById(quest.prerequisiteQuestId());
                throw new Rejected("quest_locked", "Complete "
                        + (needed != null ? needed.name() : quest.prerequisiteQuestId())
                        + " first.");
            }
        }
        Character before = copyOf(c);
        QuestState state = new QuestState();
        state.status = "active";
        state.acceptedAt = System.currentTimeMillis();
        state.updatedAt = state.acceptedAt;
        c.quests.put(questId, state);
        saveOrRestore(c, before);
        return questResult(c, questId);
    }

    /**
     * Set absolute progress. Monotonic and capped at the target: a client
     * that loses count can re-read state, but progress never goes backwards
     * and never overshoots. The claim itself is trusted — combat is simulated
     * client-side until there is a world server.
     */
    public synchronized Map<String, Object> questProgress(Character c, String questId,
                                                          int progress)
            throws Rejected, IOException {
        GameData.Quest quest = requireQuest(questId);
        QuestState state = requireActive(c, questId);
        if (progress < state.progress || progress > quest.target()) {
            throw new Rejected("invalid_progress", "Progress must be between "
                    + state.progress + " and " + quest.target() + ".");
        }
        Character before = copyOf(c);
        state.progress = progress;
        state.updatedAt = System.currentTimeMillis();
        saveOrRestore(c, before);
        return questResult(c, questId);
    }

    /**
     * Complete a quest whose target is met and grant the catalog reward,
     * exactly once. Level-ups are computed from lifetime XP and restore full
     * health. If the reward items need stacks the inventory has no room for,
     * nothing is granted and the quest stays active.
     */
    public synchronized Map<String, Object> questComplete(Character c, String questId)
            throws Rejected, IOException {
        GameData.Quest quest = requireQuest(questId);
        QuestState state = requireActive(c, questId);
        if (state.progress < quest.target()) {
            throw new Rejected("quest_incomplete", "Progress is " + state.progress
                    + " of " + quest.target() + ".");
        }
        long newStacks = quest.itemRewards().keySet().stream()
                .filter(id -> !c.inventory.containsKey(id)).count();
        if (c.inventory.size() + newStacks > GameData.MAX_INVENTORY_STACKS) {
            throw new Rejected("inventory_full",
                    "No room for the reward. Free an inventory stack first.");
        }
        Character before = copyOf(c);
        long now = System.currentTimeMillis();
        state.status = "completed";
        state.updatedAt = now;
        state.completedAt = now;
        c.xp += quest.xpReward();
        c.thawmarks += quest.thawmarkReward();
        List<Object> granted = new ArrayList<>();
        quest.itemRewards().forEach((itemId, quantity) -> {
            GameData.Item item = GameData.itemById(itemId);
            int cap = item != null ? item.maxStack() : quantity;
            int held = c.inventory.getOrDefault(itemId, 0);
            int added = Math.max(0, Math.min(quantity, cap - held));
            if (added > 0) {
                c.inventory.put(itemId, held + added);
            }
            Map<String, Object> entry = Json.obj();
            entry.put("itemId", itemId);
            entry.put("quantity", added); // what was actually granted, after stack caps
            granted.add(entry);
        });
        int oldLevel = c.level;
        while (c.level < GameData.MAX_LEVEL && c.xp >= GameData.xpForLevel(c.level + 1)) {
            c.level++;
        }
        if (c.level > oldLevel) {
            c.health = c.maxHealth();
        }
        // Coarse v1 summary follows the campaign acts. The final contract
        // leaves the ending choice (pay / renegotiate / tear up) unmade:
        // this server records no ending yet.
        c.questStage = "stand_at_the_frostline".equals(questId)
                ? "frostline_choice" : "act_" + quest.act();
        saveOrRestore(c, before);

        Map<String, Object> rewards = Json.obj();
        rewards.put("xp", quest.xpReward());
        rewards.put("thawmarks", quest.thawmarkReward());
        rewards.put("items", granted);
        rewards.put("leveledUp", c.level > oldLevel);
        Map<String, Object> r = questResult(c, questId);
        r.put("rewards", rewards);
        return r;
    }

    public synchronized Map<String, Object> questAbandon(Character c, String questId)
            throws Rejected, IOException {
        requireQuest(questId);
        requireActive(c, questId);
        Character before = copyOf(c);
        c.quests.remove(questId); // may be accepted again later
        saveOrRestore(c, before);
        Map<String, Object> r = Json.obj();
        r.put("questId", questId);
        r.put("character", c.toJson());
        return r;
    }

    private static GameData.Quest requireQuest(String questId) throws Rejected {
        GameData.Quest quest = GameData.questById(questId);
        if (quest == null) {
            throw new Rejected("unknown_quest", "No such quest: " + questId);
        }
        return quest;
    }

    private static QuestState requireActive(Character c, String questId) throws Rejected {
        QuestState state = c.quests.get(questId);
        if (state == null) {
            throw new Rejected("quest_not_active", "That quest is not active.");
        }
        if ("completed".equals(state.status)) {
            throw new Rejected("quest_completed", "That quest is already completed.");
        }
        return state;
    }

    private static Map<String, Object> questResult(Character c, String questId) {
        Map<String, Object> r = Json.obj();
        r.put("quest", c.quests.get(questId).toJson(questId));
        r.put("character", c.toJson());
        return r;
    }

    // ------------------------------------------------------------- inventory

    /** Drink the tonic: healPercent of maximum health, rounded down, capped. */
    public synchronized Map<String, Object> itemUse(Character c, String itemId)
            throws Rejected, IOException {
        GameData.Item item = GameData.itemById(itemId);
        if (item == null) {
            throw new Rejected("unknown_item", "No such item: " + itemId);
        }
        if (!c.inventory.containsKey(itemId)) {
            throw new Rejected("item_not_owned", "You do not carry that.");
        }
        if (item.healPercent() <= 0) {
            throw new Rejected("item_not_usable", item.name() + " cannot be used that way.");
        }
        if (c.health >= c.maxHealth()) {
            throw new Rejected("already_full_health", "Health is already full.");
        }
        Character before = copyOf(c);
        int healed = Math.min(Math.max(1, c.maxHealth() * item.healPercent() / 100),
                c.maxHealth() - c.health);
        c.health += healed;
        removeItems(c, itemId, 1);
        saveOrRestore(c, before);
        Map<String, Object> r = Json.obj();
        r.put("itemId", itemId);
        r.put("healed", healed);
        r.put("character", c.toJson());
        return r;
    }

    /** Discard items for good. Nothing drops into the world; there is no world yet. */
    public synchronized Map<String, Object> itemDiscard(Character c, String itemId, int quantity)
            throws Rejected, IOException {
        int held = c.inventory.getOrDefault(itemId, 0);
        if (held == 0) {
            throw new Rejected("item_not_owned", "You do not carry that.");
        }
        if (quantity < 1 || quantity > held) {
            throw new Rejected("invalid_quantity",
                    "Quantity must be between 1 and " + held + ".");
        }
        Character before = copyOf(c);
        removeItems(c, itemId, quantity);
        saveOrRestore(c, before);
        Map<String, Object> r = Json.obj();
        r.put("itemId", itemId);
        r.put("discarded", quantity);
        r.put("character", c.toJson());
        return r;
    }

    private static void removeItems(Character c, String itemId, int quantity) {
        int left = c.inventory.getOrDefault(itemId, 0) - quantity;
        if (left > 0) {
            c.inventory.put(itemId, left);
        } else {
            c.inventory.remove(itemId);
        }
    }

    // ------------------------------------------------------------ persistence

    /** Deep copy via the JSON form, plus the one field that is not persisted. */
    private static Character copyOf(Character c) {
        Character copy = Character.fromJson(c.toJson());
        copy.lastPositionAt = c.lastPositionAt;
        return copy;
    }

    private void saveOrRestore(Character c, Character before) throws IOException {
        try {
            save();
        } catch (IOException e) {
            c.restoreFrom(before); // memory must not claim what disk does not have
            throw e;
        }
    }

    private void save() throws IOException {
        Map<String, Object> root = Json.obj();
        root.put("version", DATA_VERSION);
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
        dirty = false;
        lastSaveAt = System.currentTimeMillis();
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
        if (!(version instanceof Number)
                || ((Number) version).longValue() < 1
                || ((Number) version).longValue() > DATA_VERSION) {
            throw new IOException("Data file " + file + " has unsupported version: " + version);
        }
        loadedVersion = ((Number) version).intValue();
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

    private static long longOr(Object v, long fallback) {
        return v instanceof Number n ? n.longValue() : fallback;
    }

    private static double numberOr(Object v, double fallback) {
        return v instanceof Number n && Double.isFinite(n.doubleValue())
                ? n.doubleValue() : fallback;
    }

    private static int clamp(int value, int min, int max) {
        return Math.max(min, Math.min(max, value));
    }

    private static double sq(double v) {
        return v * v;
    }
}
