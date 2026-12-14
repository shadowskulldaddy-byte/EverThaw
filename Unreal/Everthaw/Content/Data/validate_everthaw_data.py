#!/usr/bin/env python3
"""Validate EverthawData.json: counts, unique ids, every cross-reference,
campaign order, and that contract XP alone reaches each next contract.

Usage: python3 validate_everthaw_data.py [path-to-EverthawData.json]
Exits non-zero and prints every problem found; prints a summary on success.
This checks the design data only - it does not compile Unreal or prove the
C++ mirror in Source/Everthaw/EverthawData.cpp matches byte for byte.
"""
import json
import os
import sys

EXPECTED_ZONES = [
    "solmere", "meltwater_shallows", "glasswood", "graveyard_paused_wars",
    "sunken_counting_house", "cinderfall_terraces", "howling_tollway",
    "upside_down_market", "salt_cathedral", "frostline_frontier",
]
errors = []


def check(condition, message):
    if not condition:
        errors.append(message)


def ids(rows, label):
    seen = [r.get("id") for r in rows]
    check(all(seen), f"{label}: every row needs an id")
    check(len(set(seen)) == len(seen), f"{label}: duplicate ids {seen}")
    return set(seen)


def xp_for_level(level):
    return 60 * (level - 1) * level


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "EverthawData.json")
    with open(path, encoding="utf-8") as fh:
        d = json.load(fh)

    check(d.get("dataVersion") == 2, "dataVersion must be 2")
    zones, factions = d["zones"], d["factions"]
    classes, items, npcs = d["classes"], d["items"], d["npcs"]
    enemies, contracts, endings = d["enemies"], d["contracts"], d["endings"]
    zids, fids = ids(zones, "zones"), ids(factions, "factions")
    iids, nids = ids(items, "items"), ids(npcs, "npcs")
    ids(classes, "classes"); ids(enemies, "enemies")
    kids, eids = ids(contracts, "contracts"), ids(endings, "endings")

    check([z["id"] for z in zones] == EXPECTED_ZONES,
          f"zones must be exactly {EXPECTED_ZONES} in order")
    check(len(factions) == 5, "need 5 factions")
    check(len(classes) == 9, "need 9 classes")
    check(len(contracts) == 13, "need 13 contracts")
    check(len(d["acts"]) == 5, "need 5 acts")
    check(eids == {"pay", "renegotiate", "tear_up"}, "endings: pay/renegotiate/tear_up")
    check(len({tuple(z["worldCenterCm"]) for z in zones}) == 10,
          "zone world centres must be distinct (zones share one runtime map)")
    for z in zones:
        check(z["factionId"] in fids, f"{z['id']}: unknown faction")
        check(1 <= z["minLevel"] <= z["maxLevel"] <= 60, f"{z['id']}: bad level range")

    for c in classes:
        check(len(c["abilities"]) == 4, f"{c['id']}: need 4 abilities")
        check(c["stats"]["baseHealth"] > 0 and c["stats"]["basePower"] > 0,
              f"{c['id']}: stats must be positive")
        for a in c["abilities"]:
            check(a["effect"] in {"strike", "area", "heal", "guard"},
                  f"{a['id']}: unknown effect {a['effect']}")
            check(a["cooldownSeconds"] > 0 and a["powerPercent"] > 0,
                  f"{a['id']}: cooldown/power must be positive")
            if a["effect"] in {"strike", "area"}:
                check(a["rangeCm"] > 0, f"{a['id']}: damaging ability needs range")
        check(c["abilities"][0]["unlockLevel"] == 1
              and c["abilities"][0]["resourceCost"] == 0,
              f"{c['id']}: first ability must be a free level-1 basic")

    npc_by_id = {n["id"]: n for n in npcs}
    for n in npcs:
        check(n["zoneId"] in zids, f"{n['id']}: unknown zone")
        check(n["factionId"] in fids, f"{n['id']}: unknown faction")
        check(len(n["dialogueHooks"]) >= 2, f"{n['id']}: needs dialogue hooks")
    for e in enemies:
        check(e["zoneId"] in zids, f"{e['id']}: unknown zone")
        check(e["lootItemId"] in iids, f"{e['id']}: unknown loot item")
        check(e["health"] > 0 and e["damage"] > 0 and 0 < e["lootChance"] <= 1,
              f"{e['id']}: bad combat numbers")
    check({e["zoneId"] for e in enemies} == zids, "every zone needs enemies")
    check({n["zoneId"] for n in npcs} == zids, "every zone needs an NPC")

    cumulative = 0
    for idx, k in enumerate(contracts):
        check(k["zoneId"] in zids, f"{k['id']}: unknown zone")
        check(k["giverNpcId"] in nids, f"{k['id']}: unknown giver")
        if k["giverNpcId"] in npc_by_id:
            check(npc_by_id[k["giverNpcId"]]["zoneId"] == k["zoneId"],
                  f"{k['id']}: giver must stand in the contract zone")
        check(k["rewards"]["itemId"] in iids, f"{k['id']}: unknown reward item")
        check(k["objectiveKind"] in {"lanterns", "defeat", "collect", "attune"},
              f"{k['id']}: unknown objective kind")
        check(1 <= k["objectiveCount"] <= 4,
              f"{k['id']}: objective count must fit 4 runtime objective slots")
        check(1 <= k["act"] <= 5, f"{k['id']}: bad act")
        expected_prereq = contracts[idx - 1]["id"] if idx else None
        check(k["prerequisiteContractId"] == expected_prereq,
              f"{k['id']}: campaign must be a single chain")
        # Contract XP alone lands within one level of the recommendation;
        # the kills the contract itself requires cover the rest.
        check(cumulative >= xp_for_level(max(1, k["recommendedLevel"] - 1))
              or idx == 0,
              f"{k['id']}: contract XP so far ({cumulative}) leaves the player "
              f"far below recommended level {k['recommendedLevel']}")
        cumulative += k["rewards"]["experience"]
    check(contracts[0]["id"] == "lantern_law"
          and contracts[0]["objectiveKind"] == "lanterns",
          "contract 1 must stay Lantern Law in the Shallows")
    check({k["zoneId"] for k in contracts} == zids,
          "campaign must visit every zone")
    check([k["act"] for k in contracts] == sorted(k["act"] for k in contracts),
          "acts must not go backwards")
    fc = d["finalChoice"]
    check(fc["contractId"] == contracts[-1]["id"] in kids,
          "final choice must hang off the last contract")
    check(set(fc["endingIds"]) == eids, "final choice must offer every ending")
    check(contracts[-1]["zoneId"] == "frostline_frontier",
          "campaign must end at the Frostline")
    check(bool(d.get("companion", {}).get("id")), "companion missing")

    if errors:
        print(f"INVALID ({len(errors)} problem(s)):")
        for e in errors:
            print(" -", e)
        return 1
    print(f"OK: dataVersion 2, {len(zones)} zones, {len(factions)} factions, "
          f"{len(classes)} classes x4 abilities, {len(contracts)} contracts, "
          f"{len(npcs)} NPCs, {len(enemies)} enemies, {len(items)} items, "
          f"{len(endings)} endings; campaign XP total {cumulative} "
          f"(level 58 = {xp_for_level(58)}).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
