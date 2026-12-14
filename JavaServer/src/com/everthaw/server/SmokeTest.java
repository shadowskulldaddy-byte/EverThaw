package com.everthaw.server;

import java.io.BufferedReader;
import java.io.BufferedWriter;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.OutputStreamWriter;
import java.io.PipedInputStream;
import java.io.PipedOutputStream;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Comparator;
import java.util.List;
import java.util.Map;
import java.util.stream.Stream;

/**
 * Self-contained smoke test: starts the real server in-process on an ephemeral
 * localhost port with a throwaway data file in a temp directory, then drives it
 * over real TCP sockets — hello, ping, register, login, character creation and
 * listing, chat broadcast between two logged-in clients, the protocol 2
 * session layer (catalog, select/enter/leave, presence, zone chat, movement
 * validation, zone change, quests and rewards, inventory), error cases,
 * logout, quit, persistence across a restart and an abrupt disconnect, and
 * migration of a version 1 data file. Nothing it creates is kept.
 *
 * <p>Run with test-client.bat, or:
 * {@code java -cp out com.everthaw.server.SmokeTest}
 * Exits 0 and prints SMOKE TEST PASSED on success, 1 on any failure.
 * {@code --in-memory} runs the identical checks over in-memory streams
 * instead of TCP, for environments where opening sockets is not allowed;
 * the default (and what test-client.bat runs) is real TCP on localhost.
 */
public final class SmokeTest {

    private static int checks;
    private static boolean inMemory;

    private SmokeTest() {
    }

    private static final class Client implements AutoCloseable {
        private final BufferedReader in;
        private final BufferedWriter out;
        private final AutoCloseable closer;

        private Client(InputStream in, OutputStream out, AutoCloseable closer) {
            this.in = new BufferedReader(new InputStreamReader(in, StandardCharsets.UTF_8));
            this.out = new BufferedWriter(new OutputStreamWriter(out, StandardCharsets.UTF_8));
            this.closer = closer;
        }

        static Client connect(EverthawServer server) throws IOException {
            if (inMemory) {
                PipedOutputStream toServer = new PipedOutputStream();
                PipedInputStream serverIn = new PipedInputStream(toServer, 65_536);
                PipedOutputStream toClient = new PipedOutputStream();
                PipedInputStream clientIn = new PipedInputStream(toClient, 65_536);
                server.attach(serverIn, toClient, "in-memory", () -> {
                    closeQuietly(serverIn);
                    closeQuietly(toClient);
                });
                return new Client(clientIn, toServer, () -> {
                    closeQuietly(toServer);
                    closeQuietly(clientIn);
                });
            }
            Socket socket = new Socket("127.0.0.1", server.port());
            socket.setSoTimeout(10_000); // a hung server must fail, not hang the test
            return new Client(socket.getInputStream(), socket.getOutputStream(), socket);
        }

        private static void closeQuietly(AutoCloseable c) {
            try {
                c.close();
            } catch (Exception ignored) {
                // already closed
            }
        }

        Map<String, Object> request(String json) throws IOException {
            out.write(json);
            out.write('\n');
            out.flush();
            return read();
        }

        Map<String, Object> read() throws IOException {
            String line = in.readLine();
            if (line == null) {
                throw new IOException("server closed the connection unexpectedly");
            }
            System.out.println("    <- " + line);
            return Json.parseObject(line);
        }

        /** Vanish mid-session, as a crashed client would. */
        void disconnectAbruptly() {
            close();
        }

        @Override
        public void close() {
            closeQuietly(closer);
        }
    }

    private static void check(boolean condition, String what) {
        checks++;
        if (!condition) {
            throw new AssertionError("FAILED: " + what);
        }
        System.out.println("  ok " + checks + " - " + what);
    }

    private static boolean ok(Map<String, Object> r) {
        return Boolean.TRUE.equals(r.get("ok"));
    }

    private static boolean isError(Map<String, Object> r, String code) {
        return Boolean.FALSE.equals(r.get("ok")) && code.equals(r.get("error"));
    }

    @SuppressWarnings("unchecked")
    private static List<Object> list(Map<String, Object> r, String key) {
        return (List<Object>) r.get(key);
    }

    @SuppressWarnings("unchecked")
    private static Map<String, Object> map(Object o) {
        return (Map<String, Object>) o;
    }

    private static double number(Map<String, Object> r, String key) {
        return ((Number) r.get(key)).doubleValue();
    }

    private static long inventoryQuantity(Map<String, Object> character, String itemId) {
        for (Object entry : list(character, "inventory")) {
            if (itemId.equals(map(entry).get("itemId"))) {
                return ((Number) map(entry).get("quantity")).longValue();
            }
        }
        return 0;
    }

    public static void main(String[] args) {
        inMemory = args.length > 0 && "--in-memory".equals(args[0]);
        Thread watchdog = new Thread(() -> {
            try {
                Thread.sleep(60_000);
            } catch (InterruptedException ignored) {
                return;
            }
            System.out.println("SMOKE TEST FAILED: timed out after 60 seconds");
            System.exit(1);
        });
        watchdog.setDaemon(true);
        watchdog.start();
        Path dir = null;
        try {
            dir = Files.createTempDirectory("everthaw-smoke-");
            run(dir.resolve("everthaw-db.json"));
            System.out.println();
            System.out.println("SMOKE TEST PASSED (" + checks + " checks)");
        } catch (Throwable e) {
            System.out.println();
            System.out.println("SMOKE TEST FAILED after " + checks + " checks: " + e);
            e.printStackTrace(System.out);
            System.exit(1);
        } finally {
            deleteQuietly(dir);
        }
    }

    private static void run(Path dataFile) throws Exception {
        String password = "smoke-test-password-1"; // throwaway; temp dir is deleted
        EverthawServer server = new EverthawServer(0, "127.0.0.1", dataFile);
        if (!inMemory) {
            server.start();
        }
        try {
            System.out.println(inMemory
                    ? "Smoke test over in-memory streams, data file " + dataFile
                    : "Smoke test server on 127.0.0.1:" + server.port()
                            + ", data file " + dataFile);

            try (Client a = Client.connect(server); Client b = Client.connect(server)) {
                Map<String, Object> r = a.request("{\"op\":\"hello\",\"id\":1}");
                check(ok(r) && "Everthaw".equals(r.get("server")), "hello names the server");
                check(list(r, "classes").size() == 9
                        && list(r, "classes").contains("Stormscribe"),
                        "hello lists all 9 classes");
                check(Long.valueOf(1).equals(r.get("id")), "request id is echoed");

                r = a.request("{\"op\":\"ping\",\"t\":12345}");
                check(ok(r) && Boolean.TRUE.equals(r.get("pong"))
                        && Long.valueOf(12345).equals(r.get("t")), "ping returns pong and t");

                r = a.request("{\"op\":\"list_characters\"}");
                check(isError(r, "not_authenticated"), "list_characters requires login");

                r = a.request("{\"op\":\"register\",\"username\":\"smoke_warden\","
                        + "\"password\":\"" + password + "\"}");
                check(ok(r), "register smoke_warden");

                r = a.request("{\"op\":\"register\",\"username\":\"SMOKE_WARDEN\","
                        + "\"password\":\"" + password + "\"}");
                check(isError(r, "username_taken"), "duplicate username rejected (any case)");

                r = a.request("{\"op\":\"register\",\"username\":\"x\",\"password\":\""
                        + password + "\"}");
                check(isError(r, "invalid_username"), "too-short username rejected");

                r = a.request("{\"op\":\"login\",\"username\":\"smoke_warden\","
                        + "\"password\":\"wrong-password\"}");
                check(isError(r, "invalid_credentials"), "wrong password rejected");

                r = a.request("{\"op\":\"login\",\"username\":\"smoke_warden\","
                        + "\"password\":\"" + password + "\"}");
                check(ok(r) && Long.valueOf(0).equals(r.get("characterCount")),
                        "login with no characters yet");

                r = a.request("{\"op\":\"create_character\",\"name\":\"Sera\","
                        + "\"className\":\"Paladin\"}");
                check(isError(r, "invalid_class"), "non-Everthaw class rejected");

                r = a.request("{\"op\":\"create_character\",\"name\":\"Sera Vale\","
                        + "\"className\":\"stormscribe\"}");
                check(ok(r), "create_character Sera Vale");
                Map<String, Object> c = map(r.get("character"));
                check("Stormscribe".equals(c.get("className")),
                        "class name stored in canonical case");
                check(Long.valueOf(1).equals(c.get("level"))
                        && Long.valueOf(0).equals(c.get("xp"))
                        && Long.valueOf(0).equals(c.get("thawmarks"))
                        && "The Meltwater Shallows".equals(c.get("zone"))
                        && "act_1".equals(c.get("questStage")),
                        "server sets starting level/xp/thawmarks/zone/quest stage");

                r = a.request("{\"op\":\"create_character\",\"name\":\"sera vale\","
                        + "\"className\":\"Oathbound\"}");
                check(isError(r, "character_name_taken"),
                        "duplicate character on the account rejected");

                r = a.request("{\"op\":\"list_characters\"}");
                check(ok(r) && list(r, "characters").size() == 1,
                        "list_characters returns the one character");

                // Second player, so chat broadcast has somewhere to go.
                check(ok(b.request("{\"op\":\"register\",\"username\":\"smoke_second\","
                        + "\"password\":\"" + password + "\"}")), "register second account");
                check(ok(b.request("{\"op\":\"login\",\"username\":\"smoke_second\","
                        + "\"password\":\"" + password + "\"}")), "login second account");

                r = b.request("{\"op\":\"chat\",\"channel\":\"global\","
                        + "\"text\":\"The ice is singing. \\\"Again.\\\"\"}");
                check(ok(r) && Long.valueOf(1).equals(r.get("delivered")),
                        "chat acknowledged, delivered to 1 other session");
                Map<String, Object> event = a.read();
                check(Boolean.TRUE.equals(event.get("event"))
                        && "smoke_second".equals(event.get("from"))
                        && "The ice is singing. \"Again.\"".equals(event.get("text")),
                        "first client receives the chat event, quotes intact");

                r = a.request("this is not json");
                check(isError(r, "bad_json"), "malformed JSON gets bad_json, connection survives");

                r = a.request("{\"op\":\"cast_fireball\"}");
                check(isError(r, "unknown_op"), "unknown op rejected");

                // ---------------- protocol 2: session layer ----------------
                r = a.request("{\"op\":\"catalog\"}");
                check(ok(r) && list(r, "zones").size() == 10
                        && list(r, "quests").size() == 13
                        && list(r, "items").size() == 21
                        && Long.valueOf(60).equals(r.get("maxLevel"))
                        && Long.valueOf(2).equals(r.get("gameDataVersion"))
                        && "lantern_law".equals(map(list(r, "quests").get(0)).get("id")),
                        "catalog mirrors Unreal data v2: 10 zones, 13 contracts, "
                                + "21 items, cap 60, Lantern Law first");
                check(list(r, "zones").stream().map(z -> map(z).get("id")).toList()
                        .containsAll(List.of("solmere", "meltwater_shallows", "glasswood",
                                "graveyard_paused_wars", "sunken_counting_house",
                                "cinderfall_terraces", "howling_tollway",
                                "upside_down_market", "salt_cathedral",
                                "frostline_frontier")),
                        "catalog zone IDs are the canonical ten");

                r = a.request("{\"op\":\"position_update\",\"position\":"
                        + "{\"x\":0,\"y\":0,\"z\":0}}");
                check(isError(r, "no_character_selected"),
                        "position_update needs a selected character");
                r = a.request("{\"op\":\"select_character\",\"name\":\"Nobody Here\"}");
                check(isError(r, "character_not_found"), "selecting a stranger rejected");

                r = a.request("{\"op\":\"select_character\",\"name\":\"sera vale\"}");
                c = map(r.get("character"));
                check(ok(r) && "stormscribe".equals(c.get("classId"))
                        && "meltwater_shallows".equals(c.get("zoneId"))
                        && Long.valueOf(110).equals(c.get("health"))
                        && Long.valueOf(110).equals(c.get("maxHealth"))
                        && Long.valueOf(120).equals(c.get("xpForNextLevel"))
                        && inventoryQuantity(c, "thaw_tonic") == 3,
                        "selected state: classId, zoneId, full health, starting kit");

                r = a.request("{\"op\":\"quest_accept\",\"questId\":\"lantern_law\"}");
                check(isError(r, "not_in_world"), "quests need a character in the world");

                r = a.request("{\"op\":\"enter_world\"}");
                check(ok(r) && "meltwater_shallows".equals(r.get("zoneId"))
                        && list(r, "players").size() == 1,
                        "enter_world returns state and zone presence");
                r = a.request("{\"op\":\"enter_world\"}");
                check(isError(r, "already_in_world"), "entering twice rejected");

                check(ok(b.request("{\"op\":\"create_character\",\"name\":\"Bryn Ost\","
                        + "\"classId\":\"oathbound\"}")),
                        "create_character accepts a classId");
                r = b.request("{\"op\":\"enter_world\",\"name\":\"Bryn Ost\"}");
                check(ok(r) && list(r, "players").size() == 2,
                        "second player enters the same zone");
                event = a.read();
                check(Boolean.TRUE.equals(event.get("event"))
                        && "presence".equals(event.get("op"))
                        && "entered".equals(event.get("type"))
                        && "Bryn Ost".equals(map(event.get("player")).get("name")),
                        "zone is told who entered");

                r = a.request("{\"op\":\"presence\",\"scope\":\"zone\"}");
                check(ok(r) && Long.valueOf(2).equals(r.get("count")),
                        "zone presence lists both players");

                r = b.request("{\"op\":\"chat\",\"channel\":\"zone\","
                        + "\"text\":\"Cold out here.\"}");
                check(ok(r) && Long.valueOf(1).equals(r.get("delivered")),
                        "zone chat delivered within the zone");
                event = a.read();
                check("zone".equals(event.get("channel"))
                        && "Bryn Ost".equals(event.get("from")),
                        "chat now speaks as the character, not the account");

                // Movement: first checkpoint trusted (client spawn), then capped.
                r = a.request("{\"op\":\"position_update\",\"position\":"
                        + "{\"x\":50000,\"y\":0,\"z\":100,\"yaw\":270}}");
                check(ok(r) && number(map(r.get("position")), "yaw") == -90.0,
                        "first checkpoint accepted, yaw normalised");
                r = a.request("{\"op\":\"position_update\",\"position\":"
                        + "{\"x\":-50000,\"y\":0,\"z\":100}}");
                check(isError(r, "invalid_position")
                        && number(map(r.get("position")), "x") == 50000.0,
                        "teleport rejected, server position returned to snap back to");
                r = a.request("{\"op\":\"position_update\",\"position\":"
                        + "{\"x\":50500,\"y\":0,\"z\":100,\"yaw\":-90}}");
                check(ok(r), "plausible movement accepted");
                r = a.request("{\"op\":\"position_update\",\"position\":"
                        + "{\"x\":999999,\"y\":0,\"z\":100}}");
                check(isError(r, "invalid_position"), "position outside zone bounds rejected");
                r = a.request("{\"op\":\"position_update\",\"zoneId\":\"solmere\","
                        + "\"position\":{\"x\":50500,\"y\":0,\"z\":100}}");
                check(isError(r, "zone_mismatch"), "checkpoint for the wrong zone rejected");

                r = b.request("{\"op\":\"change_zone\",\"zoneId\":\"atlantis\"}");
                check(isError(r, "unknown_zone"), "non-canonical zone rejected");
                r = b.request("{\"op\":\"change_zone\",\"zoneId\":\"solmere\"}");
                check(ok(r) && "solmere".equals(r.get("zoneId")),
                        "change_zone to Solmere at its spawn");
                event = a.read();
                check("presence".equals(event.get("op")) && "left".equals(event.get("type")),
                        "old zone is told who left");
                r = b.request("{\"op\":\"chat\",\"channel\":\"zone\",\"text\":\"Anyone?\"}");
                check(ok(r) && Long.valueOf(0).equals(r.get("delivered")),
                        "zone chat does not leak into other zones");

                // Quests: server catalog, prerequisites, one reward, server maths.
                r = a.request("{\"op\":\"quest_accept\",\"questId\":\"slay_the_dragon\"}");
                check(isError(r, "unknown_quest"), "invented quest rejected");
                r = a.request("{\"op\":\"quest_accept\",\"questId\":\"stamp_of_solmere\"}");
                check(isError(r, "quest_locked"), "prerequisite enforced");
                check(ok(a.request("{\"op\":\"quest_accept\","
                        + "\"questId\":\"lantern_law\"}")), "accept Lantern Law, contract 1");
                r = a.request("{\"op\":\"quest_progress\",\"questId\":\"lantern_law\","
                        + "\"progress\":4}");
                check(isError(r, "invalid_progress"), "progress past the target rejected");
                r = a.request("{\"op\":\"quest_complete\",\"questId\":\"lantern_law\"}");
                check(isError(r, "quest_incomplete"), "unfinished quest cannot complete");
                check(ok(a.request("{\"op\":\"quest_progress\","
                        + "\"questId\":\"lantern_law\",\"progress\":3}")),
                        "quest progress recorded");
                r = a.request("{\"op\":\"quest_complete\",\"questId\":\"lantern_law\"}");
                c = map(r.get("character"));
                check(ok(r) && Long.valueOf(120).equals(c.get("xp"))
                        && Long.valueOf(2).equals(c.get("level"))
                        && Long.valueOf(122).equals(c.get("health"))
                        && Long.valueOf(25).equals(c.get("thawmarks"))
                        && inventoryQuantity(c, "compact_stamp") == 1
                        && "act_1".equals(c.get("questStage")),
                        "Lantern Law reward exact: 120 xp (level 2), 25 thawmarks, Compact Stamp");
                r = a.request("{\"op\":\"quest_complete\",\"questId\":\"lantern_law\"}");
                check(isError(r, "quest_completed"), "a quest pays out exactly once");

                check(ok(a.request("{\"op\":\"quest_accept\","
                        + "\"questId\":\"stamp_of_solmere\"}")),
                        "next contract accepts at 2 though 3 is recommended (advisory, not a gate)");
                check(ok(a.request("{\"op\":\"quest_progress\","
                        + "\"questId\":\"stamp_of_solmere\",\"progress\":4}")),
                        "second quest progress");
                r = a.request("{\"op\":\"quest_complete\",\"questId\":\"stamp_of_solmere\"}");
                c = map(r.get("character"));
                check(ok(r) && Boolean.TRUE.equals(map(r.get("rewards")).get("leveledUp"))
                        && Long.valueOf(8).equals(c.get("level"))
                        && Long.valueOf(3360).equals(c.get("xp"))
                        && Long.valueOf(115).equals(c.get("thawmarks"))
                        && inventoryQuantity(c, "ledger_spire_blade") == 1
                        && Long.valueOf(194).equals(c.get("health"))
                        && Long.valueOf(194).equals(c.get("maxHealth")),
                        "60*(L-1)*L curve: 3,360 xp is exactly level 8, class health 110+7*12");

                check(ok(a.request("{\"op\":\"quest_accept\","
                        + "\"questId\":\"sap_without_a_receipt\"}")), "accept a third quest");
                check(ok(a.request("{\"op\":\"quest_abandon\","
                        + "\"questId\":\"sap_without_a_receipt\"}")), "abandon it");
                r = a.request("{\"op\":\"quest_progress\","
                        + "\"questId\":\"sap_without_a_receipt\",\"progress\":1}");
                check(isError(r, "quest_not_active"), "abandoned quest takes no progress");

                // Inventory.
                r = a.request("{\"op\":\"item_use\",\"itemId\":\"thaw_tonic\"}");
                check(isError(r, "already_full_health"), "no drinking tonics at full health");
                r = a.request("{\"op\":\"item_use\",\"itemId\":\"compact_stamp\"}");
                check(isError(r, "item_not_usable"), "gear is not a consumable");
                r = a.request("{\"op\":\"item_discard\",\"itemId\":\"thaw_tonic\","
                        + "\"quantity\":2}");
                check(ok(r) && inventoryQuantity(map(r.get("character")),
                        "thaw_tonic") == 1, "discard removes exactly that many");
                r = a.request("{\"op\":\"item_discard\",\"itemId\":\"thaw_tonic\","
                        + "\"quantity\":99}");
                check(isError(r, "invalid_quantity"), "cannot discard what is not carried");

                check(ok(a.request("{\"op\":\"save_character\"}")), "explicit save");
                check(ok(a.request("{\"op\":\"leave_world\"}")), "leave_world saves and departs");
                r = a.request("{\"op\":\"position_update\",\"position\":"
                        + "{\"x\":0,\"y\":0,\"z\":0}}");
                check(isError(r, "not_in_world"), "no movement checkpoints from the menu");

                r = a.request("{\"op\":\"logout\"}");
                check(ok(r), "logout");
                r = a.request("{\"op\":\"list_characters\"}");
                check(isError(r, "not_authenticated"), "session is unauthenticated after logout");

                r = a.request("{\"op\":\"quit\"}");
                check(ok(r), "quit acknowledged before close");
            }
        } finally {
            server.close();
        }

        String saved = Files.readString(dataFile, StandardCharsets.UTF_8);
        check(!saved.contains(password), "data file contains no plaintext password");
        check(saved.contains("passwordHash") && saved.contains("salt"),
                "data file stores salt + PBKDF2 hash");

        // Restart against the same data file: the account and character survive.
        EverthawServer restarted = new EverthawServer(0, "127.0.0.1", dataFile);
        if (!inMemory) {
            restarted.start();
        }
        try (Client c = Client.connect(restarted)) {
            Map<String, Object> r = c.request("{\"op\":\"login\","
                    + "\"username\":\"smoke_warden\",\"password\":\"" + password + "\"}");
            check(ok(r) && Long.valueOf(1).equals(r.get("characterCount")),
                    "after restart, login finds the saved account");
            r = c.request("{\"op\":\"list_characters\"}");
            Map<String, Object> sera = map(list(r, "characters").get(0));
            check(ok(r) && "Sera Vale".equals(sera.get("name")),
                    "after restart, Sera Vale is still there");
            check(Long.valueOf(8).equals(sera.get("level"))
                    && Long.valueOf(3360).equals(sera.get("xp"))
                    && Long.valueOf(115).equals(sera.get("thawmarks"))
                    && "meltwater_shallows".equals(sera.get("zoneId"))
                    && number(map(sera.get("position")), "x") == 50500.0
                    && list(sera, "quests").size() == 2
                    && inventoryQuantity(sera, "thaw_tonic") == 1,
                    "after restart, level/xp/thawmarks/zone/position/quests/inventory intact");

            // Abrupt disconnect: no save, no leave_world, no quit. The dirty
            // position checkpoint must still reach disk.
            check(ok(c.request("{\"op\":\"enter_world\",\"name\":\"Sera Vale\"}")),
                    "re-enter the world after restart");
            check(ok(c.request("{\"op\":\"position_update\",\"position\":"
                    + "{\"x\":12000,\"y\":3000,\"z\":100}}")),
                    "checkpoint, then vanish without saving");
            c.disconnectAbruptly();
            Thread.sleep(750); // let the server see the disconnect
            check(Files.readString(dataFile, StandardCharsets.UTF_8)
                    .contains("\"x\":12000.0"),
                    "disconnect persisted the last position checkpoint");
        } finally {
            restarted.close();
        }
        runMigration(dataFile.getParent(), password);
    }

    /**
     * A server 0.1 data file (version 1: display zone name, no health,
     * position, quests or inventory) must load with defaults and be
     * rewritten as version 2 on the first mutation.
     */
    private static void runMigration(Path dir, String password) throws Exception {
        Passwords.Stored stored = Passwords.hash(password.toCharArray());
        Map<String, Object> character = Json.obj();
        character.put("name", "Legacy Warden");
        character.put("className", "Oathbound");
        character.put("level", 1);
        character.put("xp", 0);
        character.put("thawmarks", 0);
        character.put("zone", "The Meltwater Shallows");
        character.put("questStage", "prologue");
        character.put("createdAt", 1_700_000_000_000L);
        Map<String, Object> account = Json.obj();
        account.put("username", "legacy_warden");
        account.put("salt", stored.saltBase64());
        account.put("passwordHash", stored.hashBase64());
        account.put("pbkdf2Iterations", stored.iterations());
        account.put("createdAt", 1_700_000_000_000L);
        account.put("characters", List.of(character));
        Map<String, Object> root = Json.obj();
        root.put("version", 1);
        root.put("accounts", List.of(account));
        Path v1File = dir.resolve("everthaw-db-v1.json");
        Files.writeString(v1File, Json.stringify(root), StandardCharsets.UTF_8);

        EverthawServer server = new EverthawServer(0, "127.0.0.1", v1File);
        if (!inMemory) {
            server.start();
        }
        try (Client c = Client.connect(server)) {
            check(ok(c.request("{\"op\":\"login\",\"username\":\"legacy_warden\","
                    + "\"password\":\"" + password + "\"}")),
                    "version 1 account still logs in");
            Map<String, Object> r = c.request("{\"op\":\"list_characters\"}");
            Map<String, Object> legacy = map(list(r, "characters").get(0));
            check("meltwater_shallows".equals(legacy.get("zoneId"))
                    && "oathbound".equals(legacy.get("classId"))
                    && Long.valueOf(170).equals(legacy.get("health"))
                    && inventoryQuantity(legacy, "thaw_tonic") == 3,
                    "version 1 character migrated: zoneId, classId, health, kit");
            check(ok(c.request("{\"op\":\"enter_world\",\"name\":\"Legacy Warden\"}")),
                    "migrated character enters the world");
            check(Files.readString(v1File, StandardCharsets.UTF_8)
                    .contains("\"version\":2"),
                    "first mutation rewrites the data file as version 2");
        } finally {
            server.close();
        }
    }

    private static void deleteQuietly(Path dir) {
        if (dir == null) {
            return;
        }
        try (Stream<Path> paths = Files.walk(dir)) {
            paths.sorted(Comparator.reverseOrder()).forEach(p -> {
                try {
                    Files.deleteIfExists(p);
                } catch (IOException ignored) {
                    // temp directory; the OS will get it eventually
                }
            });
        } catch (IOException ignored) {
            // temp directory; the OS will get it eventually
        }
    }
}
