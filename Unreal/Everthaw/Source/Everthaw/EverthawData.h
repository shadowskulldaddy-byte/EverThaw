#pragma once

#include "CoreMinimal.h"
#include "Math/Color.h"
#include "Math/Vector.h"

// Original Everthaw design data used by the opening slice.
//
// The full world bible (all ten zones, five factions, five acts, quests)
// ships as loose data in Content/Data/EverthawData.json for expansion.
// The handful of values the playable opening actually needs are mirrored
// here in C++ on purpose: the first compile and the first Play session must
// not depend on JSON parsing, file staging, or content cooking. Keep the
// two in sync when either changes.
namespace EverthawData
{
	struct FClassInfo
	{
		const TCHAR* Name;
		const TCHAR* Role;
		const TCHAR* Blurb;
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

	// Wraps any integer into [0, Count). Used by every menu cycler.
	int32 WrapIndex(int32 Index, int32 Count);
}
