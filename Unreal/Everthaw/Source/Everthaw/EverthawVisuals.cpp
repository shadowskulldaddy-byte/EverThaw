#include "EverthawVisuals.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UObjectGlobals.h"

namespace EverthawVisuals
{
	UStaticMesh* LoadBasicShape(const TCHAR* ShapeName)
	{
		const FString Path = FString::Printf(
			TEXT("/Engine/BasicShapes/%s.%s"), ShapeName, ShapeName);
		return LoadObject<UStaticMesh>(nullptr, *Path);
	}

	void ApplyColor(UStaticMeshComponent* Component, const FLinearColor& Color)
	{
		if (!Component)
		{
			return;
		}

		UMaterialInterface* Base = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (!Base)
		{
			// Leave the engine default material on. Grey geometry that
			// plays correctly beats a crash on the title screen.
			return;
		}

		UMaterialInstanceDynamic* Dynamic =
			Component->CreateDynamicMaterialInstance(0, Base);
		if (Dynamic)
		{
			// "Color" is the vector parameter on the stock basic shape
			// material. If a future engine renames it, this call is a
			// harmless no-op and the shapes stay their default tint.
			Dynamic->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
}
