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
 * listing, chat broadcast between two logged-in clients, error cases, logout,
 * quit, and persistence across a server restart. Nothing it creates is kept.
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
                        && "prologue".equals(c.get("questStage")),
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
            check(ok(r) && "Sera Vale".equals(map(list(r, "characters").get(0)).get("name")),
                    "after restart, Sera Vale is still there");
        } finally {
            restarted.close();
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
