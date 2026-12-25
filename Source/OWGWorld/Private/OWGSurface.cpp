#include "OWGSurface.h"

#include "Components/PrimitiveComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CoreMisc.h"

namespace
{
	UMaterialInstanceDynamic* MakeColored(UPrimitiveComponent& Component)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		return Base ? UMaterialInstanceDynamic::Create(Base, &Component) : nullptr;
	}
}

UMaterialInstanceDynamic* OWGSurface::Get(UPrimitiveComponent& Component)
{
	if (IsRunningDedicatedServer())
	{
		return nullptr;
	}
	if (UMaterialInstanceDynamic* Existing = Cast<UMaterialInstanceDynamic>(Component.GetMaterial(0)))
	{
		return Existing;
	}
	UMaterialInstanceDynamic* Material = MakeColored(Component);
	Component.SetMaterial(0, Material);
	return Material;
}

void OWGSurface::SetColor(UPrimitiveComponent& Component, const FLinearColor& Color)
{
	UMaterialInstanceDynamic* Material = Get(Component);
	if (Material && Material->Parent && Material->Parent->GetName() != TEXT("BasicShapeMaterial"))
	{
		// Vorher lag hier eine Fototextur, die kennt keine Farbe.
		Material = MakeColored(Component);
		Component.SetMaterial(0, Material);
	}
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

bool OWGSurface::SetGround(UPrimitiveComponent& Component, FName Ground)
{
	if (Ground.IsNone() || IsRunningDedicatedServer())
	{
		return false;
	}
	const FString Name = TEXT("MI_") + Ground.ToString();
	const FString Path = FString::Printf(TEXT("/Game/OWG/World/%s.%s"), *Name, *Name);
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Base)
	{
		Component.SetMaterial(0, UMaterialInstanceDynamic::Create(Base, &Component));
	}
	return Base != nullptr;
}

void OWGSurface::SetColor(UPrimitiveComponent& Component, const FString& Hex)
{
	SetColor(Component, FLinearColor(FColor::FromHex(Hex)));
}
