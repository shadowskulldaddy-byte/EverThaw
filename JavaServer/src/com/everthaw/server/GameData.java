package com.everthaw.server;

import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * Server-defined game data: the canonical zones, the contract catalog and the
 * item catalog.
 *
 * <p>Aligned with the Unreal client's {@code EverthawData.json} dataVersion 2:
 * the same ten zones (names, level ranges, world centres), the same thirteen
 * campaign contracts in the same prerequisite chain with the same objective
 * counts and rewards, the same twenty-one items, the same level cap and XP
 * curve, and the same class base health and health per level. Where the
 * session server cannot mean the same thing as the offline client — kill XP
 * and loot, gear bonuses, the final ending choice — PROTOCOL.md, "Alignment
 * with the Unreal data", says so explicitly. Keep this file and that JSON in
 * sync by hand; there is no build step that does it.
 *
 * <p>This is what makes the session layer <em>authoritative about rules</em>
 * even though there is no world simulation yet. A client may claim "I made
 * progress on contract X" — that claim is trusted for now, because only the
 * client simulates combat — but it cannot invent a contract, skip a
 * prerequisite, complete one twice, or choose its own reward. XP, thawmarks,
 * item grants, level-ups and health are all computed here and in
 * {@link Database} from this data, never taken from a request.
 *
 * <p>IDs are the contract with the Unreal client: lower-case
 * {@code snake_case}, stable forever. Display names may be reworded or
 * localised client-side; IDs must not change once characters reference them
 * in the data file.
 */
public final class GameData {

    private GameData() {
    }

    /** Unreal EverthawData.json dataVersion this catalog mirrors. */
    public static final int GAME_DATA_VERSION = 2;

    // ------------------------------------------------------------------ zones

    /**
     * One zone. Coordinates are Unreal world units (centimetres), Z up, in the
     * client's one shared world: {@code spawn} is the zone's
     * {@code worldCenterCm} from the Unreal data, so absolute client
     * coordinates mean the same thing here. Bounds are a generous server
     * sanity box around that centre (+/-100,000 cm horizontally, so boxes
     * overlap), not level geometry: anything outside is rejected, but plenty
     * inside is still inside a wall. Level range is the Unreal data's,
     * advisory only — the server has no gates.
     */
    public record Zone(String id, String name, int minLevel, int maxLevel,
                       double spawnX, double spawnY, double spawnZ,
                       double minX, double maxX, double minY, double maxY,
                       double minZ, double maxZ) {

        public boolean contains(double x, double y, double z) {
            return x >= minX && x <= maxX && y >= minY && y <= maxY
                    && z >= minZ && z <= maxZ;
        }

        public Map<String, Object> toJson() {
            Map<String, Object> m = Json.obj();
            m.put("id", id);
            m.put("name", name);
            m.put("minLevel", minLevel);
            m.put("maxLevel", maxLevel);
            m.put("spawn", positionJson(spawnX, spawnY, spawnZ, 0.0));
            Map<String, Object> bounds = Json.obj();
            bounds.put("minX", minX);
            bounds.put("maxX", maxX);
            bounds.put("minY", minY);
            bounds.put("maxY", maxY);
            bounds.put("minZ", minZ);
            bounds.put("maxZ", maxZ);
            m.put("bounds", bounds);
            return m;
        }
    }

    private static Zone zone(String id, String name, int minLevel, int maxLevel,
                             double centerX) {
        return new Zone(id, name, minLevel, maxLevel, centerX, 0.0, 0.0,
                centerX - 100_000.0, centerX + 100_000.0,
                -100_000.0, 100_000.0, -20_000.0, 50_000.0);
    }

    /** The ten canonical zones, in the Unreal data's order. */
    public static final List<Zone> ZONES = List.of(
            zone("solmere", "Solmere, the Purchased Summer", 1, 60, 24000.0),
            zone("meltwater_shallows", "The Meltwater Shallows", 1, 8, 0.0),
            zone("glasswood", "The Glasswood", 8, 16, 48000.0),
            zone("graveyard_paused_wars", "Graveyard of Paused Wars", 16, 24, 72000.0),
            zone("sunken_counting_house", "The Sunken Counting-House", 20, 28, 96000.0),
            zone("cinderfall_terraces", "Cinderfall Terraces", 24, 32, 120000.0),
            zone("howling_tollway", "The Howling Tollway", 32, 40, 144000.0),
            zone("upside_down_market", "The Upside-Down Market", 36, 44, 168000.0),
            zone("salt_cathedral", "The Salt Cathedral", 40, 48, 192000.0),
            zone("frostline_frontier", "The Frostline Frontier", 48, 60, 216000.0));

    private static final Map<String, Zone> ZONES_BY_ID = index(ZONES, Zone::id);

    public static Zone zoneById(String id) {
        return id == null ? null : ZONES_BY_ID.get(id);
    }

    /** Zone whose display name matches, for migrating v1 data files. */
    public static Zone zoneByName(String name) {
        for (Zone z : ZONES) {
            if (z.name().equalsIgnoreCase(name) || z.id().equalsIgnoreCase(name)) {
                return z;
            }
        }
        return null;
    }

    // ------------------------------------------------------------------ items

    /**
     * One item type, exactly as in the Unreal data. {@code healPercent} is a
     * percentage of maximum health (only the Thaw Tonic heals);
     * {@code powerBonus} and {@code healthBonus} are carried in the catalog so
     * the client need not hard-code them, but the server does <em>not</em>
     * apply them — it has no equipment slots or combat, so its maxHealth is
     * class-and-level only. {@code maxStack} is a server-only limit (the
     * Unreal data has none): gear and quest items are unique, the rest 99.
     */
    public record Item(String id, String name, String kind, int healPercent,
                       int powerBonus, int healthBonus, int maxStack) {
        public Map<String, Object> toJson() {
            Map<String, Object> m = Json.obj();
            m.put("id", id);
            m.put("name", name);
            m.put("kind", kind);
            m.put("healPercent", healPercent);
            m.put("powerBonus", powerBonus);
            m.put("healthBonus", healthBonus);
            m.put("maxStack", maxStack);
            return m;
        }
    }

    /** All twenty-one items. Materials are enemy loot in Unreal; see PROTOCOL.md. */
    public static final List<Item> ITEMS = List.of(
            new Item("thaw_tonic", "Thaw Tonic", "consumable", 35, 0, 0, 99),
            new Item("contraband_snow", "Contraband Snow", "material", 0, 0, 0, 99),
            new Item("liquid_light_sap", "Liquid-Light Sap", "material", 0, 0, 0, 99),
            new Item("ceasefire_rivet", "Ceasefire Rivet", "material", 0, 0, 0, 99),
            new Item("drowned_ledger_leaf", "Drowned Ledger Leaf", "material", 0, 0, 0, 99),
            new Item("coal_heart_shard", "Coal-Heart Shard", "material", 0, 0, 0, 99),
            new Item("bottled_memory", "Bottled Memory", "material", 0, 0, 0, 99),
            new Item("inverted_coin", "Inverted Coin", "material", 0, 0, 0, 99),
            new Item("cathedral_salt", "Cathedral Salt", "material", 0, 0, 0, 99),
            new Item("frostline_seal_wax", "Frostline Seal Wax", "material", 0, 0, 0, 99),
            new Item("compact_stamp", "Compact Stamp", "gear", 0, 3, 15, 1),
            new Item("ledger_spire_blade", "Ledger Spire Blade", "gear", 0, 7, 25, 1),
            new Item("glasswood_prism", "Glasswood Prism", "gear", 0, 11, 40, 1),
            new Item("paused_war_banner", "Paused War Banner", "gear", 0, 15, 60, 1),
            new Item("vault_counterweight", "Vault Counterweight", "gear", 0, 19, 80, 1),
            new Item("heart_engine_core", "Heart-Engine Core", "gear", 0, 24, 105, 1),
            new Item("tollway_windkey", "Tollway Windkey", "gear", 0, 28, 125, 1),
            new Item("market_gravity_broker", "Gravity Broker's Coat", "gear", 0, 33, 150, 1),
            new Item("leviathan_rib_charm", "Leviathan Rib Charm", "gear", 0, 38, 180, 1),
            new Item("frostline_counter_seal", "Frostline Counter-Seal", "gear", 0, 44, 220, 1),
            new Item("spring_itself", "A Receipt for Spring", "quest", 0, 0, 0, 1));

    private static final Map<String, Item> ITEMS_BY_ID = index(ITEMS, Item::id);

    public static Item itemById(String id) {
        return id == null ? null : ITEMS_BY_ID.get(id);
    }

    /**
     * What every new Thawwarden carries out of character creation. The Unreal
     * data specifies no starting kit; three Thaw Tonics is a server choice,
     * flagged as such in PROTOCOL.md.
     */
    public static final Map<String, Integer> STARTING_INVENTORY = Map.of("thaw_tonic", 3);

    /** Distinct item stacks one character may hold. Server-only limit. */
    public static final int MAX_INVENTORY_STACKS = 40;

    // ----------------------------------------------------------------- quests

    /**
     * One campaign contract. The Unreal objectives are already single
     * counters ({@code objectiveCount}: three lanterns, four pages), so they
     * map onto this model without loss; {@code objectiveKind}, the objective
     * text, the giver and the act ride along for the client's UI. Dialogue
     * stays client-side.
     *
     * <p>{@code recommendedLevel} is advisory, never a gate. It has to be:
     * contract XP alone leaves a character exactly one level below the next
     * contract's recommendation (Lantern Law ends at level 2, The Stamp of
     * Solmere recommends 3), because the client expects kill XP to make up the
     * difference and this server awards none. The prerequisite chain is the
     * hard gate.
     */
    public record Quest(String id, String name, int act, String zoneId, String giverNpcId,
                        String objectiveKind, String objective, int recommendedLevel,
                        String prerequisiteQuestId, int target, long xpReward,
                        long thawmarkReward, Map<String, Integer> itemRewards) {
        public Map<String, Object> toJson() {
            Map<String, Object> m = Json.obj();
            m.put("id", id);
            m.put("name", name);
            m.put("act", act);
            m.put("zoneId", zoneId);
            m.put("giverNpcId", giverNpcId);
            m.put("objectiveKind", objectiveKind);
            m.put("objective", objective);
            m.put("recommendedLevel", recommendedLevel);
            m.put("prerequisiteQuestId", prerequisiteQuestId);
            m.put("target", target);
            m.put("xpReward", xpReward);
            m.put("thawmarkReward", thawmarkReward);
            List<Object> items = new ArrayList<>();
            itemRewards.forEach((itemId, quantity) -> {
                Map<String, Object> entry = Json.obj();
                entry.put("itemId", itemId);
                entry.put("quantity", quantity);
                items.add(entry);
            });
            m.put("itemRewards", items);
            return m;
        }
    }

    /**
     * The thirteen campaign contracts, Lantern Law to Stand at the Frostline,
     * in prerequisite order, with the Unreal data's counts and rewards
     * unchanged. Contract XP alone totals 198,360 — level 58 of 60; the last
     * two levels are kill XP in the client and unreachable through this
     * server alone.
     */
    public static final List<Quest> QUESTS = List.of(
            new Quest("lantern_law", "Lantern Law", 1, "meltwater_shallows",
                    "pippa", "lanterns", "Light the three tide lanterns",
                    1, null, 3,
                    120, 25,
                    Map.of("compact_stamp", 1)),
            new Quest("stamp_of_solmere", "The Stamp of Solmere", 1, "solmere",
                    "odessa_quill", "defeat", "Defeat Solmere threats",
                    3, "lantern_law", 4,
                    3240, 90,
                    Map.of("ledger_spire_blade", 1)),
            new Quest("sap_without_a_receipt", "Sap Without a Receipt", 1, "glasswood",
                    "ilya_vane", "collect", "Collect liquid-light sap vials",
                    9, "stamp_of_solmere", 4,
                    11040, 140,
                    Map.of("glasswood_prism", 1)),
            new Quest("ceasefire_renewal", "Ceasefire Renewal", 2, "graveyard_paused_wars",
                    "general_moss", "attune", "Renew the ceasefire banners",
                    17, "sap_without_a_receipt", 4,
                    10800, 190,
                    Map.of("paused_war_banner", 1)),
            new Quest("missing_final_page", "The Missing Final Page", 2, "sunken_counting_house",
                    "marin_vellum", "collect", "Recover drowned contract pages",
                    22, "ceasefire_renewal", 4,
                    7920, 240,
                    Map.of("vault_counterweight", 1)),
            new Quest("undertakers_signature", "The Undertaker's Signature", 2, "graveyard_paused_wars",
                    "general_moss", "defeat", "Defeat graveyard threats",
                    25, "missing_final_page", 4,
                    12240, 280,
                    Map.of("thaw_tonic", 1)),
            new Quest("heart_engine_terms", "Heart-Engine Terms", 3, "cinderfall_terraces",
                    "juna_coalheart", "attune", "Set the heart-engine valves",
                    29, "undertakers_signature", 4,
                    18000, 340,
                    Map.of("heart_engine_core", 1)),
            new Quest("memories_owed", "Memories Owed", 3, "howling_tollway",
                    "asha_tollkeeper", "collect", "Recover bottled memories",
                    34, "heart_engine_terms", 4,
                    16560, 400,
                    Map.of("tollway_windkey", 1)),
            new Quest("howling_audit", "The Howling Audit", 3, "howling_tollway",
                    "asha_tollkeeper", "defeat", "Defeat tollway threats",
                    38, "memories_owed", 4,
                    13680, 460,
                    Map.of("thaw_tonic", 1)),
            new Quest("winter_by_the_crate", "Winter by the Crate", 4, "upside_down_market",
                    "vex_parallax", "collect", "Seize crates of black-market winter",
                    41, "howling_audit", 4,
                    19920, 540,
                    Map.of("market_gravity_broker", 1)),
            new Quest("what_the_sea_is_owed", "What the Sea Is Owed", 4, "salt_cathedral",
                    "rhea_salt", "attune", "Wake the cathedral tide-bells",
                    45, "winter_by_the_crate", 4,
                    27600, 640,
                    Map.of("leviathan_rib_charm", 1)),
            new Quest("customs_of_winter", "The Customs of Winter", 5, "frostline_frontier",
                    "boro_customs", "defeat", "Defeat Frostline threats",
                    50, "what_the_sea_is_owed", 4,
                    24240, 760,
                    Map.of("frostline_counter_seal", 1)),
            new Quest("stand_at_the_frostline", "Stand at the Frostline", 5, "frostline_frontier",
                    "cailin_voss", "attune", "Read the three clause seals",
                    54, "customs_of_winter", 3,
                    33000, 1000,
                    Map.of("spring_itself", 1)));

    private static final Map<String, Quest> QUESTS_BY_ID = index(QUESTS, Quest::id);

    public static Quest questById(String id) {
        return id == null ? null : QUESTS_BY_ID.get(id);
    }

    // -------------------------------------------------------------- levelling

    public static final int MAX_LEVEL = 60;

    /**
     * Cumulative XP required to <em>be</em> {@code level}:
     * {@code 60 * (level - 1) * level}, the Unreal data's curve. XP is a
     * lifetime total, never spent: level 2 at 120, 3 at 360, 8 at 3,360,
     * 60 at 212,400.
     */
    public static long xpForLevel(int level) {
        long l = Math.max(1, level);
        return 60 * (l - 1) * l;
    }

    private record ClassHealth(int base, int perLevel) {
    }

    /** Base health and health per level above 1, from the Unreal class stats. */
    private static final Map<String, ClassHealth> CLASS_HEALTH = Map.of(
            "oathbound", new ClassHealth(170, 19),
            "wallbreaker", new ClassHealth(150, 16),
            "ragewright", new ClassHealth(145, 16),
            "riftknife", new ClassHealth(120, 13),
            "stormscribe", new ClassHealth(110, 12),
            "hexbroker", new ClassHealth(115, 12),
            "gravechaplain", new ClassHealth(125, 14),
            "wildcontractor", new ClassHealth(130, 14),
            "songsmith", new ClassHealth(118, 13));

    /**
     * Class-and-level maximum health. Gear {@code healthBonus} is not included:
     * the server has no equipment model (see {@link Item}).
     */
    public static int maxHealth(String classId, int level) {
        ClassHealth health = CLASS_HEALTH.getOrDefault(classId, new ClassHealth(100, 12));
        return health.base() + health.perLevel() * Math.max(0, level - 1);
    }

    // ---------------------------------------------------------------- helpers

    public static Map<String, Object> positionJson(double x, double y, double z, double yaw) {
        Map<String, Object> m = Json.obj();
        m.put("x", x);
        m.put("y", y);
        m.put("z", z);
        m.put("yaw", yaw);
        return m;
    }

    private static <T> Map<String, T> index(List<T> items,
                                            java.util.function.Function<T, String> id) {
        Map<String, T> map = new LinkedHashMap<>();
        for (T item : items) {
            map.put(id.apply(item), item);
        }
        return Map.copyOf(map);
    }
}
