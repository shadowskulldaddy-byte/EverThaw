#include "EverthawData.h"

namespace EverthawData
{
	int32 WrapIndex(int32 Index, int32 Count)
	{
		if (Count <= 0)
		{
			return 0;
		}
		int32 Result = Index % Count;
		if (Result < 0)
		{
			Result += Count;
		}
		return Result;
	}

	int32 ClassCount()
	{
		return 9;
	}

	FClassInfo GetClass(int32 Index)
	{
		static const FClassInfo Classes[] =
		{
			{ TEXT("oathbound"), TEXT("Oathbound"), TEXT("Tank"), TEXT("Promises become armor. Break your word, lose the plate."), 170, 19, 13, 3, 10, TEXT("Resolve") },
			{ TEXT("wallbreaker"), TEXT("Wallbreaker"), TEXT("Melee siege"), TEXT("Doors, walls and stubborn clauses are all just suggestions."), 150, 16, 15, 3, 7, TEXT("Momentum") },
			{ TEXT("ragewright"), TEXT("Ragewright"), TEXT("Melee fury"), TEXT("A pressure gauge where a temper should be. Vent on enemies."), 145, 16, 15, 3, 6, TEXT("Pressure") },
			{ TEXT("riftknife"), TEXT("Riftknife"), TEXT("Portal rogue"), TEXT("Steps through the fine print and comes out behind you."), 120, 13, 16, 3, 5, TEXT("Ink") },
			{ TEXT("stormscribe"), TEXT("Stormscribe"), TEXT("Weather mage"), TEXT("Writes weather clauses in the sky and underlines them twice."), 110, 12, 16, 3, 4, TEXT("Ink") },
			{ TEXT("hexbroker"), TEXT("Hexbroker"), TEXT("Curse market"), TEXT("Buys curses low, sells them back to their owners at interest."), 115, 12, 15, 3, 4, TEXT("Credit") },
			{ TEXT("gravechaplain"), TEXT("Gravechaplain"), TEXT("Healer"), TEXT("Negotiates with the dead. Resurrection has a waiting room."), 125, 14, 14, 3, 6, TEXT("Grace") },
			{ TEXT("wildcontractor"), TEXT("Wildcontractor"), TEXT("Beast pacts"), TEXT("Every animal companion signed something. Most read it first."), 130, 14, 15, 3, 6, TEXT("Pact") },
			{ TEXT("songsmith"), TEXT("Songsmith"), TEXT("Music"), TEXT("Retunes physics one verse at a time. Gravity hums along."), 118, 13, 15, 3, 5, TEXT("Tempo") }
		};
		return Classes[WrapIndex(Index, ClassCount())];
	}

	int32 NameCount()
	{
		return 8;
	}

	const TCHAR* GetNamePreset(int32 Index)
	{
		static const TCHAR* Names[] =
		{
			TEXT("Wren Halloway"), TEXT("Casimir Thaw"), TEXT("Mira Undertow"),
			TEXT("Joss Penumbra"), TEXT("Sable Meridian"), TEXT("Tamsin Vale"),
			TEXT("Orin Saltmere"), TEXT("Lio Frostmark")
		};
		return Names[WrapIndex(Index, NameCount())];
	}

	int32 OriginCount()
	{
		return 5;
	}

	const TCHAR* GetOrigin(int32 Index)
	{
		static const TCHAR* Origins[] =
		{
			TEXT("Solmere clerk who read the wrong page"),
			TEXT("Meltwater flood-farmer"),
			TEXT("Glasswood sap-runner"),
			TEXT("Cinder Union apprentice"),
			TEXT("Reformed snow smuggler")
		};
		return Origins[WrapIndex(Index, OriginCount())];
	}

	int32 CloakCount()
	{
		return 5;
	}

	FCloakInfo GetCloak(int32 Index)
	{
		static const FCloakInfo Cloaks[] =
		{
			{ TEXT("Thawwarden Teal"), FLinearColor(0.02f, 0.35f, 0.38f) },
			{ TEXT("Festival Amber"),  FLinearColor(0.85f, 0.42f, 0.05f) },
			{ TEXT("Auditor White"),   FLinearColor(0.85f, 0.88f, 0.92f) },
			{ TEXT("Cinder Red"),      FLinearColor(0.55f, 0.06f, 0.04f) },
			{ TEXT("Glasswood Violet"),FLinearColor(0.30f, 0.10f, 0.55f) }
		};
		return Cloaks[WrapIndex(Index, CloakCount())];
	}

	FVector SpawnLocation()
	{
		return FVector(-2000.0, 0.0, 140.0);
	}

	FVector PippaLocation()
	{
		return FVector(-1100.0, 350.0, 0.0);
	}

	int32 LanternCount()
	{
		return 3;
	}

	FVector LanternLocation(int32 Index)
	{
		static const FVector Lanterns[] =
		{
			FVector(300.0, -1000.0, 0.0),
			FVector(1300.0, 850.0, 0.0),
			FVector(2300.0, -250.0, 0.0)
		};
		return Lanterns[WrapIndex(Index, LanternCount())];
	}

	const TCHAR* LanternName(int32 Index)
	{
		static const TCHAR* Names[] =
		{
			TEXT("Low-Tide Lantern"),
			TEXT("Rooftop Lantern"),
			TEXT("Festival Lantern")
		};
		return Names[WrapIndex(Index, LanternCount())];
	}

	// ---- v0.2 tables, mirrored from Content/Data/EverthawData.json ----
	int32 ZoneCount() { return 10; }
	FZoneInfo GetZone(int32 Index)
	{
		static const FZoneInfo Zones[] =
		{
			{ TEXT("solmere"), TEXT("Solmere, the Purchased Summer"), TEXT("Eternal-spring capital where snow is contraband and every blossom is itemised."), TEXT("The Ledger Spire"), 1, 60, 24000.0, 0, FLinearColor(0.55f, 0.48f, 0.32f), FLinearColor(0.85f, 0.55f, 0.10f), FLinearColor(0.70f, 0.62f, 0.45f) },
			{ TEXT("meltwater_shallows"), TEXT("The Meltwater Shallows"), TEXT("Flood-farmers, boats between rooftops, and a tide on an unpublished schedule."), TEXT("The three tide lanterns"), 1, 8, 0.0, 1, FLinearColor(0.62f, 0.50f, 0.30f), FLinearColor(0.05f, 0.42f, 0.45f), FLinearColor(0.30f, 0.18f, 0.09f) },
			{ TEXT("glasswood"), TEXT("The Glasswood"), TEXT("Stained-glass trees with liquid-light sap and very sharp autumns."), TEXT("The Hollow Trunk"), 8, 16, 48000.0, 2, FLinearColor(0.10f, 0.25f, 0.22f), FLinearColor(0.35f, 0.16f, 0.60f), FLinearColor(0.10f, 0.55f, 0.60f) },
			{ TEXT("graveyard_paused_wars"), TEXT("Graveyard of Paused Wars"), TEXT("Armies that died mid-argument, still waiting for a ruling."), TEXT("The Ceasefire Bell"), 16, 24, 72000.0, 3, FLinearColor(0.22f, 0.24f, 0.20f), FLinearColor(0.45f, 0.50f, 0.42f), FLinearColor(0.60f, 0.62f, 0.58f) },
			{ TEXT("sunken_counting_house"), TEXT("The Sunken Counting-House"), TEXT("A contract vault under black water. The final page is missing."), TEXT("The Drowned Vault"), 20, 28, 96000.0, 4, FLinearColor(0.08f, 0.18f, 0.22f), FLinearColor(0.75f, 0.68f, 0.45f), FLinearColor(0.25f, 0.35f, 0.38f) },
			{ TEXT("cinderfall_terraces"), TEXT("Cinderfall Terraces"), TEXT("Volcanic terraces, unionised golems, and coal-hearts on strike."), TEXT("The Heart-Engine"), 24, 32, 120000.0, 5, FLinearColor(0.25f, 0.10f, 0.07f), FLinearColor(0.90f, 0.30f, 0.05f), FLinearColor(0.35f, 0.18f, 0.12f) },
			{ TEXT("howling_tollway"), TEXT("The Howling Tollway"), TEXT("A wind-scoured road where the toll is paid in memories."), TEXT("The Memory Tolls"), 32, 40, 144000.0, 6, FLinearColor(0.35f, 0.32f, 0.28f), FLinearColor(0.70f, 0.75f, 0.80f), FLinearColor(0.20f, 0.22f, 0.28f) },
			{ TEXT("upside_down_market"), TEXT("The Upside-Down Market"), TEXT("Floating isles trading black-market winter by the crate."), TEXT("The Inverted Exchange"), 36, 44, 168000.0, 7, FLinearColor(0.30f, 0.20f, 0.35f), FLinearColor(0.90f, 0.60f, 0.10f), FLinearColor(0.15f, 0.45f, 0.50f) },
			{ TEXT("salt_cathedral"), TEXT("The Salt Cathedral"), TEXT("An evaporated ocean, sung back to sleep one tide at a time."), TEXT("The Leviathan Ribs"), 40, 48, 192000.0, 8, FLinearColor(0.78f, 0.76f, 0.70f), FLinearColor(0.55f, 0.65f, 0.70f), FLinearColor(0.90f, 0.88f, 0.82f) },
			{ TEXT("frostline_frontier"), TEXT("The Frostline Frontier"), TEXT("A wall of blizzard with a front desk. The final negotiation."), TEXT("The Customs House of Winter"), 48, 60, 216000.0, 9, FLinearColor(0.82f, 0.88f, 0.95f), FLinearColor(0.25f, 0.45f, 0.65f), FLinearColor(0.60f, 0.75f, 0.90f) },
		};
		return Zones[WrapIndex(Index, ZoneCount())];
	}
	int32 FactionCount() { return 5; }
	FFactionInfo GetFaction(int32 Index)
	{
		static const FFactionInfo Factions[] =
		{
			{ TEXT("thawwardens"), TEXT("Thawwardens"), TEXT("Part heroes, part debt negotiators, licensed to fight a season.") },
			{ TEXT("winter_auditors"), TEXT("Winter Court of Auditors"), TEXT("Winter's collectors, led by Sister Cailin Voss. Polite. Punctual. Freezing.") },
			{ TEXT("cinder_union"), TEXT("Cinder Union"), TEXT("Golems and furnace crews who keep the world's heart-engine honest.") },
			{ TEXT("meltwater_compact"), TEXT("Meltwater Compact"), TEXT("Flood-farmers and tide-clerks who stamp first and swim later.") },
			{ TEXT("second_sunrise"), TEXT("Order of the Second Sunrise"), TEXT("Chaplains who believe every ending deserves a negotiated dawn.") },
		};
		return Factions[WrapIndex(Index, FactionCount())];
	}
	FAbilityInfo GetAbility(int32 ClassIndex, int32 AbilityIndex)
	{
		static const FAbilityInfo Abilities[][4] =
		{
			{
				{ TEXT("oathbound_1"), TEXT("Sworn Strike"), TEXT("A promise, delivered edge-first."), 0, 1, 100, 0, 0.80f, 520.0f },
				{ TEXT("oathbound_2"), TEXT("Clause of Thorns"), TEXT("Nearby foes learn what you swore."), 1, 3, 85, 20, 7.00f, 650.0f },
				{ TEXT("oathbound_3"), TEXT("Kept Word"), TEXT("Your word becomes a shield."), 3, 8, 220, 25, 14.00f, 0.0f },
				{ TEXT("oathbound_4"), TEXT("Unbroken Oath"), TEXT("The whole contract, enforced at once."), 1, 16, 230, 45, 24.00f, 800.0f },
			},
			{
				{ TEXT("wallbreaker_1"), TEXT("Door Argument"), TEXT("Doors are suggestions."), 0, 1, 115, 0, 1.00f, 500.0f },
				{ TEXT("wallbreaker_2"), TEXT("Demolition Clause"), TEXT("Walls, clauses, formations: gone."), 1, 3, 110, 22, 8.00f, 650.0f },
				{ TEXT("wallbreaker_3"), TEXT("Rubble Coat"), TEXT("Wear the wall you broke."), 3, 8, 180, 22, 14.00f, 0.0f },
				{ TEXT("wallbreaker_4"), TEXT("Siege Signature"), TEXT("Signed with a battering ram."), 0, 16, 320, 45, 22.00f, 560.0f },
			},
			{
				{ TEXT("ragewright_1"), TEXT("Vent"), TEXT("Pressure finds a target."), 0, 1, 110, 0, 0.70f, 500.0f },
				{ TEXT("ragewright_2"), TEXT("Boiler Psalm"), TEXT("Steam, in four-part harmony."), 1, 3, 105, 20, 7.00f, 620.0f },
				{ TEXT("ragewright_3"), TEXT("Second Wind Valve"), TEXT("Breathe out the damage."), 2, 8, 170, 25, 16.00f, 0.0f },
				{ TEXT("ragewright_4"), TEXT("Redline"), TEXT("The gauge gives up first."), 1, 16, 260, 45, 24.00f, 780.0f },
			},
			{
				{ TEXT("riftknife_1"), TEXT("Fine Print"), TEXT("Out of the margins, behind them."), 0, 1, 120, 0, 0.70f, 540.0f },
				{ TEXT("riftknife_2"), TEXT("Footnote Flurry"), TEXT("Small text, many cuts."), 0, 3, 190, 20, 6.00f, 560.0f },
				{ TEXT("riftknife_3"), TEXT("Elsewhere Clause"), TEXT("Briefly not where the blow lands."), 3, 8, 170, 22, 14.00f, 0.0f },
				{ TEXT("riftknife_4"), TEXT("Tear the Page"), TEXT("Reality loses a paragraph."), 1, 16, 250, 45, 23.00f, 750.0f },
			},
			{
				{ TEXT("stormscribe_1"), TEXT("Raincheck"), TEXT("Weather, postponed onto a foe."), 0, 1, 105, 0, 0.90f, 1500.0f },
				{ TEXT("stormscribe_2"), TEXT("Underlined Twice"), TEXT("Lightning with emphasis."), 1, 3, 115, 24, 8.00f, 900.0f },
				{ TEXT("stormscribe_3"), TEXT("Fair Weather"), TEXT("A local forecast of recovery."), 2, 8, 180, 26, 16.00f, 0.0f },
				{ TEXT("stormscribe_4"), TEXT("Clause of Storms"), TEXT("The sky signs in full."), 1, 16, 290, 50, 26.00f, 1000.0f },
			},
			{
				{ TEXT("hexbroker_1"), TEXT("Margin Call"), TEXT("Their curse comes due."), 0, 1, 105, 0, 0.90f, 1400.0f },
				{ TEXT("hexbroker_2"), TEXT("Interest Accrues"), TEXT("Everyone nearby owes more."), 1, 3, 110, 22, 8.00f, 850.0f },
				{ TEXT("hexbroker_3"), TEXT("Buy Back the Pain"), TEXT("Cheap at the price."), 2, 8, 190, 25, 16.00f, 0.0f },
				{ TEXT("hexbroker_4"), TEXT("Hostile Takeover"), TEXT("You own their bad luck now."), 0, 16, 340, 50, 24.00f, 1500.0f },
			},
			{
				{ TEXT("gravechaplain_1"), TEXT("Last Rites, Draft"), TEXT("A first draft, firmly worded."), 0, 1, 95, 0, 0.90f, 1400.0f },
				{ TEXT("gravechaplain_2"), TEXT("Waiting Room Bell"), TEXT("The dead look up from their magazines."), 1, 3, 95, 22, 8.00f, 850.0f },
				{ TEXT("gravechaplain_3"), TEXT("Negotiated Dawn"), TEXT("Death accepts your terms."), 2, 8, 280, 28, 14.00f, 0.0f },
				{ TEXT("gravechaplain_4"), TEXT("Second Sunrise"), TEXT("Morning, again, on purpose."), 1, 16, 240, 50, 26.00f, 950.0f },
			},
			{
				{ TEXT("wildcontractor_1"), TEXT("Signed Talon"), TEXT("The hawk read the contract first."), 0, 1, 110, 0, 0.80f, 1300.0f },
				{ TEXT("wildcontractor_2"), TEXT("Pack Addendum"), TEXT("Additional signatories arrive."), 1, 3, 110, 22, 8.00f, 850.0f },
				{ TEXT("wildcontractor_3"), TEXT("Den Mother Clause"), TEXT("Rest is in the agreement."), 2, 8, 200, 25, 16.00f, 0.0f },
				{ TEXT("wildcontractor_4"), TEXT("Migration"), TEXT("Everything with wings, at once."), 1, 16, 270, 48, 25.00f, 950.0f },
			},
			{
				{ TEXT("songsmith_1"), TEXT("Sharp Note"), TEXT("Retunes one foe, painfully."), 0, 1, 105, 0, 0.80f, 1400.0f },
				{ TEXT("songsmith_2"), TEXT("Chorus of Loose Stones"), TEXT("Gravity hums along."), 1, 3, 110, 22, 8.00f, 880.0f },
				{ TEXT("songsmith_3"), TEXT("Lullaby in Triplicate"), TEXT("Filed under rest."), 2, 8, 210, 25, 15.00f, 0.0f },
				{ TEXT("songsmith_4"), TEXT("Finale Physics"), TEXT("The verse where falling changes key."), 1, 16, 280, 50, 26.00f, 980.0f },
			},
		};
		return Abilities[WrapIndex(ClassIndex, ClassCount())][WrapIndex(AbilityIndex, 4)];
	}
	int32 ItemCount() { return 21; }
	FItemInfo GetItem(int32 Index)
	{
		static const FItemInfo Rows[] =
		{
			{ TEXT("thaw_tonic"), TEXT("Thaw Tonic"), TEXT("consumable"), TEXT("Warm, amber, mildly legal. Restores health (H)."), 0, 0, 35 },
			{ TEXT("contraband_snow"), TEXT("Contraband Snow"), TEXT("material"), TEXT("Evidence. Melting evidence, if you dawdle."), 0, 0, 0 },
			{ TEXT("liquid_light_sap"), TEXT("Liquid-Light Sap"), TEXT("material"), TEXT("Glasswood sap. Do not shake near auditors."), 0, 0, 0 },
			{ TEXT("ceasefire_rivet"), TEXT("Ceasefire Rivet"), TEXT("material"), TEXT("Held a war still for a century."), 0, 0, 0 },
			{ TEXT("drowned_ledger_leaf"), TEXT("Drowned Ledger Leaf"), TEXT("material"), TEXT("The ink remembers being dry."), 0, 0, 0 },
			{ TEXT("coal_heart_shard"), TEXT("Coal-Heart Shard"), TEXT("material"), TEXT("Still warm. Still union."), 0, 0, 0 },
			{ TEXT("bottled_memory"), TEXT("Bottled Memory"), TEXT("material"), TEXT("Somebody's first snow. Handle gently."), 0, 0, 0 },
			{ TEXT("inverted_coin"), TEXT("Inverted Coin"), TEXT("material"), TEXT("Falls up. Spends down."), 0, 0, 0 },
			{ TEXT("cathedral_salt"), TEXT("Cathedral Salt"), TEXT("material"), TEXT("A whole ocean, remembered as seasoning."), 0, 0, 0 },
			{ TEXT("frostline_seal_wax"), TEXT("Frostline Seal Wax"), TEXT("material"), TEXT("Winter's own wax, borrowed back."), 0, 0, 0 },
			{ TEXT("compact_stamp"), TEXT("Compact Stamp"), TEXT("gear"), TEXT("Pippa's spare. Authority, in miniature."), 3, 15, 0 },
			{ TEXT("ledger_spire_blade"), TEXT("Ledger Spire Blade"), TEXT("gear"), TEXT("Balanced, like the books claim to be."), 7, 25, 0 },
			{ TEXT("glasswood_prism"), TEXT("Glasswood Prism"), TEXT("gear"), TEXT("Splits light and arguments."), 11, 40, 0 },
			{ TEXT("paused_war_banner"), TEXT("Paused War Banner"), TEXT("gear"), TEXT("Nobody charges under it. Nobody retreats either."), 15, 60, 0 },
			{ TEXT("vault_counterweight"), TEXT("Vault Counterweight"), TEXT("gear"), TEXT("Exactly as heavy as a missing page."), 19, 80, 0 },
			{ TEXT("heart_engine_core"), TEXT("Heart-Engine Core"), TEXT("gear"), TEXT("A coal-heart that chose you."), 24, 105, 0 },
			{ TEXT("tollway_windkey"), TEXT("Tollway Windkey"), TEXT("gear"), TEXT("Opens roads the wind closed."), 28, 125, 0 },
			{ TEXT("market_gravity_broker"), TEXT("Gravity Broker's Coat"), TEXT("gear"), TEXT("Tailored for falling in style."), 33, 150, 0 },
			{ TEXT("leviathan_rib_charm"), TEXT("Leviathan Rib Charm"), TEXT("gear"), TEXT("The sea, in miniature, on your side."), 38, 180, 0 },
			{ TEXT("frostline_counter_seal"), TEXT("Frostline Counter-Seal"), TEXT("gear"), TEXT("For signing back."), 44, 220, 0 },
			{ TEXT("spring_itself"), TEXT("A Receipt for Spring"), TEXT("quest"), TEXT("Paid, renegotiated, or torn - it is yours now."), 0, 0, 0 },
		};
		return Rows[WrapIndex(Index, ItemCount())];
	}
	int32 NpcCount() { return 14; }
	FNpcInfo GetNpc(int32 Index)
	{
		static const FNpcInfo Rows[] =
		{
			{ TEXT("pippa"), TEXT("Pippa"), TEXT("of the Meltwater Compact"), 1, -1100.0, 350.0, FLinearColor(0.02f, 0.38f, 0.40f), TEXT("Festival is on, lanterns are lit, and nobody here owes"), TEXT("Winter anything this week. That is your doing.") },
			{ TEXT("odessa_quill"), TEXT("Odessa Quill"), TEXT("Marshal of the Thawwardens"), 0, -1500.0, 350.0, FLinearColor(0.02f, 0.30f, 0.45f), TEXT("Solmere has three hundred years of spring and one week"), TEXT("of nerve left. Spend both carefully.") },
			{ TEXT("bram_tallow"), TEXT("Bram Tallow"), TEXT("licensed thawmark changer"), 0, -600.0, -900.0, FLinearColor(0.60f, 0.35f, 0.08f), TEXT("Thawmarks melt if hoarded, friend. So do I, in this"), TEXT("purchased spring. Buy a tonic, live a little.") },
			{ TEXT("ilya_vane"), TEXT("Ilya Vane"), TEXT("Glasswood sap-runner"), 2, -1500.0, 350.0, FLinearColor(0.35f, 0.16f, 0.60f), TEXT("Mind the trees. They are beautiful, and they keep"), TEXT("every reflection they catch.") },
			{ TEXT("general_moss"), TEXT("General Moss"), TEXT("the Undertaker-General"), 3, -1500.0, 350.0, FLinearColor(0.30f, 0.38f, 0.28f), TEXT("My armies paused mid-charge. A century on, they"), TEXT("mostly play cards and await a ruling.") },
			{ TEXT("marin_vellum"), TEXT("Marin Vellum"), TEXT("drowned archivist"), 4, -1500.0, 350.0, FLinearColor(0.15f, 0.35f, 0.42f), TEXT("Everything here was filed twice: once in ink,"), TEXT("once in water. The water kept better records.") },
			{ TEXT("juna_coalheart"), TEXT("Juna Coalheart"), TEXT("Cinder Union foreman"), 5, -1500.0, 350.0, FLinearColor(0.65f, 0.15f, 0.05f), TEXT("The golems are not striking against work. They are"), TEXT("striking against being spent like coal.") },
			{ TEXT("asha_tollkeeper"), TEXT("Asha"), TEXT("keeper of the memory tolls"), 6, -1500.0, 350.0, FLinearColor(0.45f, 0.50f, 0.60f), TEXT("The wind takes a memory per crossing. Choose one"), TEXT("you can spare, or it will choose for you.") },
			{ TEXT("vex_parallax"), TEXT("Vex Parallax"), TEXT("gravity broker"), 7, -1500.0, 350.0, FLinearColor(0.55f, 0.20f, 0.55f), TEXT("Winter by the crate, spring by the bottle, gravity"), TEXT("on credit. You look like a serious buyer.") },
			{ TEXT("rhea_salt"), TEXT("Cantor Rhea"), TEXT("of the Second Sunrise"), 8, -1500.0, 350.0, FLinearColor(0.75f, 0.72f, 0.62f), TEXT("We sing the ocean to sleep so it does not remember"), TEXT("all at once what it is owed.") },
			{ TEXT("boro_customs"), TEXT("Chief Boro"), TEXT("Frostline customs"), 9, -1500.0, 350.0, FLinearColor(0.25f, 0.40f, 0.60f), TEXT("Declare all seasons, weapons, and intentions."), TEXT("Especially intentions. Hers are already declared.") },
			{ TEXT("cailin_voss"), TEXT("Sister Cailin Voss"), TEXT("Winter Court of Auditors"), 9, 1900.0, 0.0, FLinearColor(0.88f, 0.92f, 1.00f), TEXT("Thawwarden. Three hundred years, and you are the"), TEXT("first to arrive with the paperwork in order.") },
			{ TEXT("solenne"), TEXT("Prioress Solenne"), TEXT("Order of the Second Sunrise"), 0, 800.0, 1100.0, FLinearColor(0.85f, 0.65f, 0.20f), TEXT("Every ending deserves a negotiated dawn. Even"), TEXT("a city's. Especially a city's.") },
			{ TEXT("tally_keeper"), TEXT("Old Fen"), TEXT("tide-clerk"), 1, 600.0, 1200.0, FLinearColor(0.20f, 0.45f, 0.35f), TEXT("Tide is unpublished, but I read its handwriting."), TEXT("Boats between rooftops by Thursday, mark me.") },
		};
		return Rows[WrapIndex(Index, NpcCount())];
	}
	int32 EnemyCount() { return 20; }
	FEnemyInfo GetEnemy(int32 Index)
	{
		static const FEnemyInfo Rows[] =
		{
			{ TEXT("snow_smuggler"), TEXT("Snow Smuggler"), 1, 3, 80, 7, 96, 12, TEXT("contraband_snow"), 0.55f, FLinearColor(0.75f, 0.80f, 0.85f), 1.00f },
			{ TEXT("tide_pinch"), TEXT("Tide-Pinch Crab"), 1, 4, 105, 9, 118, 14, TEXT("thaw_tonic"), 0.55f, FLinearColor(0.60f, 0.20f, 0.10f), 0.80f },
			{ TEXT("alley_frost_dealer"), TEXT("Alley Frost Dealer"), 0, 5, 130, 10, 140, 16, TEXT("contraband_snow"), 0.55f, FLinearColor(0.70f, 0.78f, 0.88f), 1.00f },
			{ TEXT("runaway_audit"), TEXT("Runaway Audit"), 0, 6, 160, 12, 162, 18, TEXT("thaw_tonic"), 0.55f, FLinearColor(0.85f, 0.88f, 0.92f), 1.05f },
			{ TEXT("glass_husk"), TEXT("Glass Husk"), 2, 11, 260, 16, 272, 28, TEXT("liquid_light_sap"), 0.55f, FLinearColor(0.30f, 0.55f, 0.65f), 1.10f },
			{ TEXT("sap_poacher"), TEXT("Sap Poacher"), 2, 13, 310, 18, 316, 32, TEXT("liquid_light_sap"), 0.55f, FLinearColor(0.35f, 0.20f, 0.55f), 1.00f },
			{ TEXT("paused_lancer"), TEXT("Paused Lancer"), 3, 19, 430, 23, 448, 44, TEXT("ceasefire_rivet"), 0.55f, FLinearColor(0.45f, 0.50f, 0.42f), 1.10f },
			{ TEXT("war_clerk_wraith"), TEXT("War-Clerk Wraith"), 3, 21, 480, 25, 492, 48, TEXT("ceasefire_rivet"), 0.55f, FLinearColor(0.60f, 0.65f, 0.70f), 1.00f },
			{ TEXT("drowned_counter"), TEXT("Drowned Counter"), 4, 24, 560, 28, 558, 54, TEXT("drowned_ledger_leaf"), 0.55f, FLinearColor(0.15f, 0.35f, 0.42f), 1.05f },
			{ TEXT("vault_eel"), TEXT("Vault Eel"), 4, 26, 620, 30, 602, 58, TEXT("drowned_ledger_leaf"), 0.55f, FLinearColor(0.10f, 0.25f, 0.30f), 0.90f },
			{ TEXT("strike_breaker_golem"), TEXT("Strike-Breaker Golem"), 5, 29, 720, 33, 668, 64, TEXT("coal_heart_shard"), 0.55f, FLinearColor(0.40f, 0.16f, 0.08f), 1.35f },
			{ TEXT("cinder_imp"), TEXT("Cinder Imp"), 5, 30, 660, 32, 690, 66, TEXT("coal_heart_shard"), 0.55f, FLinearColor(0.85f, 0.30f, 0.05f), 0.80f },
			{ TEXT("toll_wraith"), TEXT("Toll Wraith"), 6, 35, 820, 37, 800, 76, TEXT("bottled_memory"), 0.55f, FLinearColor(0.65f, 0.72f, 0.80f), 1.10f },
			{ TEXT("wind_bandit"), TEXT("Wind Bandit"), 6, 37, 880, 39, 844, 80, TEXT("bottled_memory"), 0.55f, FLinearColor(0.25f, 0.28f, 0.35f), 1.00f },
			{ TEXT("gravity_thief"), TEXT("Gravity Thief"), 7, 40, 960, 42, 910, 86, TEXT("inverted_coin"), 0.55f, FLinearColor(0.50f, 0.22f, 0.60f), 1.00f },
			{ TEXT("crate_winter"), TEXT("Crate of Escaped Winter"), 7, 42, 1040, 44, 954, 90, TEXT("contraband_snow"), 0.55f, FLinearColor(0.85f, 0.90f, 0.98f), 1.15f },
			{ TEXT("salt_choir_wraith"), TEXT("Salt Choir Wraith"), 8, 45, 1120, 47, 1020, 96, TEXT("cathedral_salt"), 0.55f, FLinearColor(0.85f, 0.84f, 0.78f), 1.10f },
			{ TEXT("tide_debt"), TEXT("Tide Debt"), 8, 47, 1200, 49, 1064, 100, TEXT("cathedral_salt"), 0.55f, FLinearColor(0.35f, 0.50f, 0.58f), 1.20f },
			{ TEXT("winter_auditor"), TEXT("Winter Auditor"), 9, 51, 1320, 53, 1152, 108, TEXT("frostline_seal_wax"), 0.55f, FLinearColor(0.88f, 0.92f, 1.00f), 1.10f },
			{ TEXT("blizzard_bailiff"), TEXT("Blizzard Bailiff"), 9, 54, 1450, 57, 1218, 114, TEXT("frostline_seal_wax"), 0.55f, FLinearColor(0.60f, 0.75f, 0.92f), 1.25f },
		};
		return Rows[WrapIndex(Index, EnemyCount())];
	}
	int32 ContractCount() { return 13; }
	FContractInfo GetContract(int32 Index)
	{
		static const FContractInfo Rows[] =
		{
			{ TEXT("lantern_law"), TEXT("Lantern Law"), 1, 1, TEXT("pippa"), 0, 3, 1, 120, 25, TEXT("compact_stamp"), TEXT("Light the three tide lanterns"), TEXT("Light our three tide lanterns and I will stamp the"), TEXT("Shallows 'occupied, festive, do not collect'."), TEXT("Lit, witnessed, and filed. Solmere is next,"), TEXT("Thawwarden. Cailin Voss is asking for you by name.") },
			{ TEXT("stamp_of_solmere"), TEXT("The Stamp of Solmere"), 1, 0, TEXT("odessa_quill"), 1, 4, 3, 3240, 90, TEXT("ledger_spire_blade"), TEXT("Defeat Solmere threats"), TEXT("Frost dealers are selling winter in my alleys, and"), TEXT("an audit has run away with legs. Clear them out."), TEXT("The alleys are spring again. Now the hard part:"), TEXT("the original contract is missing its final page.") },
			{ TEXT("sap_without_a_receipt"), TEXT("Sap Without a Receipt"), 1, 2, TEXT("ilya_vane"), 2, 4, 9, 11040, 140, TEXT("glasswood_prism"), TEXT("Collect liquid-light sap vials"), TEXT("The Hollow Trunk remembers every signature ever"), TEXT("lit beneath it. Bring me four vials of liquid light."), TEXT("See that reflection? A second signatory, three"), TEXT("hundred years ago. The paused wars knew her.") },
			{ TEXT("ceasefire_renewal"), TEXT("Ceasefire Renewal"), 2, 3, TEXT("general_moss"), 3, 4, 17, 10800, 190, TEXT("paused_war_banner"), TEXT("Renew the ceasefire banners"), TEXT("My ceasefire expires at dusk, and both armies are"), TEXT("terrible losers. Renew the four banners, quickly."), TEXT("Another century of cards, then. The woman you seek"), TEXT("filed her copy where the water keeps the books.") },
			{ TEXT("missing_final_page"), TEXT("The Missing Final Page"), 2, 4, TEXT("marin_vellum"), 2, 4, 22, 7920, 240, TEXT("vault_counterweight"), TEXT("Recover drowned contract pages"), TEXT("Four pages drift in the vault, and one of them is"), TEXT("not like the others. Mind the counters; they count."), TEXT("There. The final page was never lost, Thawwarden."), TEXT("It was withheld - by Winter, and by us.") },
			{ TEXT("undertakers_signature"), TEXT("The Undertaker's Signature"), 2, 3, TEXT("general_moss"), 1, 4, 25, 12240, 280, TEXT("thaw_tonic"), TEXT("Defeat graveyard threats"), TEXT("Auditors stir my paused armies to pressure the"), TEXT("city. Put the war back to sleep, and I will sign."), TEXT("Signed, witnessed by ten thousand patient dead."), TEXT("Take my name to the terraces. Heat is leverage.") },
			{ TEXT("heart_engine_terms"), TEXT("Heart-Engine Terms"), 3, 5, TEXT("juna_coalheart"), 3, 4, 29, 18000, 340, TEXT("heart_engine_core"), TEXT("Set the heart-engine valves"), TEXT("Set the four terrace valves to union terms and the"), TEXT("heart-engine stops burning golems for spring."), TEXT("Warmth without theft. Remember that at the"), TEXT("Frostline: there was always another way to pay.") },
			{ TEXT("memories_owed"), TEXT("Memories Owed"), 3, 6, TEXT("asha_tollkeeper"), 2, 4, 34, 16560, 400, TEXT("tollway_windkey"), TEXT("Recover bottled memories"), TEXT("The tollway keeps what travellers paid. Four of"), TEXT("these memories belong to the first signatory."), TEXT("She did not sell the city, Thawwarden. She bought"), TEXT("it time, and hid the price where only wind reads.") },
			{ TEXT("howling_audit"), TEXT("The Howling Audit"), 3, 6, TEXT("asha_tollkeeper"), 1, 4, 38, 13680, 460, TEXT("thaw_tonic"), TEXT("Defeat tollway threats"), TEXT("Winter sends wraiths to collect the road itself."), TEXT("Refuse them, loudly, the way this road prefers."), TEXT("The wind carries your name ahead of you now."), TEXT("The market above will pretend not to know it.") },
			{ TEXT("winter_by_the_crate"), TEXT("Winter by the Crate"), 4, 7, TEXT("vex_parallax"), 2, 4, 41, 19920, 540, TEXT("market_gravity_broker"), TEXT("Seize crates of black-market winter"), TEXT("Four crates of escaped winter, Thawwarden. Seize"), TEXT("them and I will deny everything, beautifully."), TEXT("You see? Winter leaks, spring leaks. The contract"), TEXT("was a sieve from the day it was signed.") },
			{ TEXT("what_the_sea_is_owed"), TEXT("What the Sea Is Owed"), 4, 8, TEXT("rhea_salt"), 3, 4, 45, 27600, 640, TEXT("leviathan_rib_charm"), TEXT("Wake the cathedral tide-bells"), TEXT("Wake the four tide-bells gently. The sea must hear"), TEXT("its own name before you bargain for the land."), TEXT("The ocean is listening now, and it is not Winter's"), TEXT("witness. Go to the Frostline with a choir behind you.") },
			{ TEXT("customs_of_winter"), TEXT("The Customs of Winter"), 5, 9, TEXT("boro_customs"), 1, 4, 50, 24240, 760, TEXT("frostline_counter_seal"), TEXT("Defeat Frostline threats"), TEXT("Auditors and bailiffs, collecting early and off the"), TEXT("books. Clear my frontier and the desk is yours."), TEXT("Declared, stamped, admitted. Sister Cailin Voss"), TEXT("will see you now. She has waited three centuries.") },
			{ TEXT("stand_at_the_frostline"), TEXT("Stand at the Frostline"), 5, 9, TEXT("cailin_voss"), 3, 3, 54, 33000, 1000, TEXT("spring_itself"), TEXT("Read the three clause seals"), TEXT("Read the three clause seals aloud, Thawwarden:"), TEXT("the price, the term, and the name that was hidden."), TEXT("Then you know everything I know. Pay, renegotiate,"), TEXT("or tear it up - but choose like someone who read it.") },
		};
		return Rows[WrapIndex(Index, ContractCount())];
	}
	int32 EndingCount() { return 3; }
	FEndingInfo GetEnding(int32 Index)
	{
		static const FEndingInfo Rows[] =
		{
			{ TEXT("pay"), TEXT("Pay the Debt"), TEXT("Solmere pays in stored summers, coal-hearts given freely, and three centuries of interest. Spring becomes honest, and a little poorer, and entirely its own.") },
			{ TEXT("renegotiate"), TEXT("Renegotiate the Seasons"), TEXT("A new contract: winter visits, spring rests, nobody is owned. Cailin Voss signs with something almost like relief.") },
			{ TEXT("tear_up"), TEXT("Tear Up the Contract"), TEXT("Paper burns beautifully. The blizzard arrives to find a city that has learned furnaces, lanterns, and each other. Winter, uninvited, is only weather.") },
		};
		return Rows[WrapIndex(Index, EndingCount())];
	}

	int32 FindItemIndex(const FString& Id)
	{
		for (int32 Index = 0; Index < ItemCount(); ++Index)
		{
			if (Id == GetItem(Index).Id)
			{
				return Index;
			}
		}
		return -1;
	}

	FVector ZoneCenter(int32 ZoneIndex)
	{
		return FVector(GetZone(ZoneIndex).CenterX, 0.0, 0.0);
	}

	FVector ZoneSpawn(int32 ZoneIndex)
	{
		// The Shallows keep their authored opening landing.
		if (WrapIndex(ZoneIndex, ZoneCount()) == 1)
		{
			return SpawnLocation();
		}
		return ZoneCenter(ZoneIndex) + FVector(-2400.0, 0.0, 140.0);
	}

	FVector ObjectiveLocation(int32 ZoneIndex, int32 Slot)
	{
		static const FVector Offsets[] =
		{
			FVector(300.0, -1000.0, 0.0), FVector(1300.0, 850.0, 0.0),
			FVector(2300.0, -250.0, 0.0), FVector(-200.0, 1400.0, 0.0)
		};
		return ZoneCenter(ZoneIndex) + Offsets[WrapIndex(Slot, 4)];
	}

	FVector EnemyHome(int32 ZoneIndex, int32 Slot)
	{
		// East half of every zone, away from the landing and the NPCs, and
		// spaced so a careful player fights one or two at a time.
		static const FVector Offsets[] =
		{
			FVector(500.0, -1600.0, 0.0), FVector(900.0, 300.0, 0.0),
			FVector(1500.0, -1200.0, 0.0), FVector(1800.0, 1400.0, 0.0),
			FVector(2500.0, 600.0, 0.0), FVector(200.0, 1800.0, 0.0)
		};
		return ZoneCenter(ZoneIndex) + Offsets[WrapIndex(Slot, 6)];
	}

	FVector PickupLocation(int32 ZoneIndex, int32 Slot)
	{
		static const FVector Offsets[] =
		{
			FVector(-1600.0, -1300.0, 0.0), FVector(1100.0, -1800.0, 0.0),
			FVector(2600.0, 1600.0, 0.0)
		};
		return ZoneCenter(ZoneIndex) + Offsets[WrapIndex(Slot, 3)];
	}

	int32 LevelCap() { return 60; }

	int32 XpForLevel(int32 Level)
	{
		const int32 Clamped = FMath::Clamp(Level, 1, LevelCap());
		return 60 * (Clamped - 1) * Clamped;
	}

	int32 LevelForXp(int32 Experience)
	{
		int32 Level = 1;
		while (Level < LevelCap() && Experience >= XpForLevel(Level + 1))
		{
			++Level;
		}
		return Level;
	}
}
