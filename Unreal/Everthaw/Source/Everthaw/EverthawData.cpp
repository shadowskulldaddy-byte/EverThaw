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
			{ TEXT("Oathbound"),      TEXT("Tank"),        TEXT("Promises become armor. Break your word, lose the plate.") },
			{ TEXT("Wallbreaker"),    TEXT("Melee siege"), TEXT("Doors, walls and stubborn clauses are all just suggestions.") },
			{ TEXT("Ragewright"),     TEXT("Melee fury"),  TEXT("A pressure gauge where a temper should be. Vent on enemies.") },
			{ TEXT("Riftknife"),      TEXT("Portal rogue"),TEXT("Steps through the fine print and comes out behind you.") },
			{ TEXT("Stormscribe"),    TEXT("Weather mage"),TEXT("Writes weather clauses in the sky and underlines them twice.") },
			{ TEXT("Hexbroker"),      TEXT("Curse market"),TEXT("Buys curses low, sells them back to their owners at interest.") },
			{ TEXT("Gravechaplain"),  TEXT("Healer"),      TEXT("Negotiates with the dead. Resurrection has a waiting room.") },
			{ TEXT("Wildcontractor"), TEXT("Beast pacts"), TEXT("Every animal companion signed something. Most read it first.") },
			{ TEXT("Songsmith"),      TEXT("Music"),       TEXT("Retunes physics one verse at a time. Gravity hums along.") }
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
}
