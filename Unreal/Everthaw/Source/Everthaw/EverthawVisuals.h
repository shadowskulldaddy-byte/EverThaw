#pragma once

#include "CoreMinimal.h"
#include "Math/Color.h"

class UStaticMesh;
class UStaticMeshComponent;

// Stock engine basic shapes, referenced by path at runtime. No mesh or
// material asset is copied into this project: /Engine/BasicShapes/* is
// part of every Unreal installation (the same paths the editor's own basic
// shape factory uses), and colour comes from a dynamic instance of the
// stock BasicShapeMaterial.
namespace EverthawVisuals
{
	// ShapeName is "Cube", "Sphere", "Cylinder", "Cone", or "Plane".
	// Every basic shape is 100 cm across, centred on its origin.
	// Returns nullptr if the engine content is missing; callers must cope.
	UStaticMesh* LoadBasicShape(const TCHAR* ShapeName);

	// Tints a component through a fresh dynamic material instance.
	// Safe to call again later (for example when a lantern is lit).
	void ApplyColor(UStaticMeshComponent* Component, const FLinearColor& Color);
}
