#pragma once

#include "CoreMinimal.h"
#include "Math/Color.h"
#include "Math/Vector.h"

// Original Everthaw design data used by the opening slice.
//
// The full v0.2 world (ten zones, five factions, nine classes with four
// abilities each, a 13-contract five-act campaign, NPCs, enemies, items,
// endings) ships as loose data in Content/Data/EverthawData.json
// (dataVersion 2, checked by Content/Data/validate_everthaw_data.py).
// The values the runtime needs are mirrored here in C++ on purpose: the
// game must not depend on JSON parsing, file staging, or content cooking.
// Keep the two in sync when either changes.
namespace EverthawData
{
	struct FClassInfo
	{
		const TCHAR* Id;
		const TCHAR* Name;
		const TCHAR* Role;
		const TCHAR* Blurb;
		int32 BaseHealth;
		int32 HealthPerLevel;
		int32 BasePower;
		int32 PowerPerLevel;
		int32 Armor;
		const TCHAR* ResourceName;
	};

	// Ability effects and contract objective kinds are plain ints in the
	// tables so the data stays aggregate-initialisable; these are the values.
	enum EAbilityEffect { EffectStrike = 0, EffectArea = 1, EffectHeal = 2, EffectGuard = 3 };
	enum EObjectiveKind { ObjectiveLanterns = 0, ObjectiveDefeat = 1, ObjectiveCollect = 2, ObjectiveAttune = 3 };

	struct FAbilityInfo
	{
		const TCHAR* Id;
		const TCHAR* Name;
		const TCHAR* Blurb;
		int32 Effect;          // EAbilityEffect
		int32 UnlockLevel;
		int32 PowerPercent;    // of the player's Power stat
		int32 ResourceCost;
		float CooldownSeconds;
		float RangeCm;         // 0 for self abilities
	};

	struct FZoneInfo
	{
		const TCHAR* Id;
		const TCHAR* Name;
		const TCHAR* Blurb;
		const TCHAR* Landmark;
		int32 MinLevel;
		int32 MaxLevel;
		// Zones share one runtime map, laid out as islands 240 m apart on X
		// (the Shallows stay on the origin). Travel is a teleport behind the
		// loading screen, so no .umap, streaming, or World Partition exists
		// to break. 216000 cm is well inside UE5 large-world coordinates.
		double CenterX;
		int32 Motif;           // layout flavour for AEverthawGameMode::BuildZone
		FLinearColor GroundColor;
		FLinearColor AccentColor;
		FLinearColor PropColor;
	};

	struct FFactionInfo
	{
		const TCHAR* Id;
		const TCHAR* Name;
		const TCHAR* Blurb;
	};

	struct FItemInfo
	{
		const TCHAR* Id;
		const TCHAR* Name;
		const TCHAR* Kind;     // consumable / material / gear / quest
		const TCHAR* Blurb;
		int32 PowerBonus;      // best owned gear only, never summed
		int32 HealthBonus;
		int32 HealPercent;
	};

	struct FNpcInfo
	{
		const TCHAR* Id;
		const TCHAR* Name;
		const TCHAR* Title;
		int32 ZoneIndex;
		double OffsetX;        // from the zone centre, cm
		double OffsetY;
		FLinearColor Color;
		const TCHAR* LineA;    // ambient dialogue, pre-wrapped for the HUD
		const TCHAR* LineB;
	};

	struct FEnemyInfo
	{
		const TCHAR* Id;
		const TCHAR* Name;
		int32 ZoneIndex;
		int32 Level;
		int32 Health;
		int32 Damage;
		int32 Experience;
		int32 Thawmarks;
		const TCHAR* LootItemId;
		float LootChance;
		FLinearColor Color;
		float Scale;
	};

	struct FContractInfo
	{
		const TCHAR* Id;
		const TCHAR* Name;
		int32 Act;             // 1-5
		int32 ZoneIndex;
		const TCHAR* GiverNpcId;
		int32 ObjectiveKind;   // EObjectiveKind
		int32 ObjectiveCount;  // <= 4 runtime objective slots
		int32 RecommendedLevel;
		int32 ExperienceReward;
		int32 ThawmarkReward;
		const TCHAR* RewardItemId;
		const TCHAR* ObjectiveText;
		const TCHAR* OfferA;
		const TCHAR* OfferB;
		const TCHAR* CompleteA;
		const TCHAR* CompleteB;
	};

	struct FEndingInfo
	{
		const TCHAR* Id;
		const TCHAR* Name;
		const TCHAR* Text;
	};

	struct FCloakInfo
	{
		const TCHAR* Name;
		FLinearColor Color;
	};

	int32 ClassCount();
	FClassInfo GetClass(int32 Index);

	int32 NameCount();
	const TCHAR* GetNamePreset(int32 Index);

	int32 OriginCount();
	const TCHAR* GetOrigin(int32 Index);

	int32 CloakCount();
	FCloakInfo GetCloak(int32 Index);

	// Meltwater Shallows opening layout, in centimetres. The walkable sand
	// and dock area is centred on the origin; the player starts west and
	// faces +X. AEverthawGameMode builds geometry around these points and
	// AEverthawPlayerController measures interaction distance to them, so
	// they live in exactly one place.
	FVector SpawnLocation();
	FVector PippaLocation();
	int32 LanternCount();
	FVector LanternLocation(int32 Index);
	const TCHAR* LanternName(int32 Index);

	int32 ZoneCount();
	FZoneInfo GetZone(int32 Index);
	int32 FactionCount();
	FFactionInfo GetFaction(int32 Index);
	FAbilityInfo GetAbility(int32 ClassIndex, int32 AbilityIndex); // 4 per class
	int32 ItemCount();
	FItemInfo GetItem(int32 Index);
	int32 FindItemIndex(const FString& Id); // -1 if unknown
	int32 NpcCount();
	FNpcInfo GetNpc(int32 Index);
	int32 EnemyCount();
	FEnemyInfo GetEnemy(int32 Index);
	int32 ContractCount();
	FContractInfo GetContract(int32 Index);
	int32 EndingCount();
	FEndingInfo GetEnding(int32 Index);

	// Shared zone layout, so the GameMode builder, the controller's
	// interaction checks, and the HUD labels can never disagree.
	FVector ZoneCenter(int32 ZoneIndex);
	FVector ZoneSpawn(int32 ZoneIndex);
	FVector ObjectiveLocation(int32 ZoneIndex, int32 Slot); // slots 0-3
	FVector EnemyHome(int32 ZoneIndex, int32 Slot);         // slots 0-5
	FVector PickupLocation(int32 ZoneIndex, int32 Slot);    // slots 0-2

	// Level curve: cumulative XP for a level is 60*(L-1)*L, cap 60.
	// Contract XP alone lands within one level of each recommendation.
	int32 LevelCap();
	int32 XpForLevel(int32 Level);
	int32 LevelForXp(int32 Experience);

	// Wraps any integer into [0, Count). Used by every menu cycler.
	int32 WrapIndex(int32 Index, int32 Count);
}
