#include "OWGSurface.h"

#include "Components/PrimitiveComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CoreMisc.h"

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
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Base)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, &Component);
	Component.SetMaterial(0, Material);
	return Material;
}

void OWGSurface::SetColor(UPrimitiveComponent& Component, const FLinearColor& Color)
{
	if (UMaterialInstanceDynamic* Material = Get(Component))
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void OWGSurface::SetColor(UPrimitiveComponent& Component, const FString& Hex)
{
	SetColor(Component, FLinearColor(FColor::FromHex(Hex)));
}
