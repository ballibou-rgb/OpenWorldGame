#include "OWGSurface.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CoreMisc.h"

namespace
{
	UMaterialInstanceDynamic* MakeColored(UObject& Owner)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		return Base ? UMaterialInstanceDynamic::Create(Base, &Owner) : nullptr;
	}

	/** Aus Scripts/import-textures.sh, nullptr = noch nicht ausgefuehrt */
	UMaterialInterface* FindWorldMaterial(const FString& Name)
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/OWG/World/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UStaticMesh* FindMesh(const TCHAR* Folder, FName Model)
	{
		if (Model.IsNone() || IsRunningDedicatedServer())
		{
			return nullptr;
		}
		const FString Name = TEXT("SM_") + Model.ToString();
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/OWG/%s/%s.%s"), Folder, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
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
	UMaterialInterface* Base = FindWorldMaterial(TEXT("MI_") + Ground.ToString());
	if (Base)
	{
		Component.SetMaterial(0, UMaterialInstanceDynamic::Create(Base, &Component));
	}
	return Base != nullptr;
}

UMaterialInterface* OWGSurface::MakeGround(UObject& Owner, FName Ground, const FLinearColor& Color)
{
	if (IsRunningDedicatedServer())
	{
		return nullptr;
	}
	if (UMaterialInterface* Photo = Ground.IsNone() ? nullptr : FindWorldMaterial(TEXT("MI_") + Ground.ToString()))
	{
		return Photo;
	}
	UMaterialInstanceDynamic* Colored = MakeColored(Owner);
	if (Colored)
	{
		Colored->SetVectorParameterValue(TEXT("Color"), Color);
	}
	return Colored;
}

UStaticMesh* OWGSurface::FindModel(FName Model)
{
	return FindMesh(TEXT("Nature"), Model);
}

UStaticMesh* OWGSurface::FindProp(FName Buildable, FName Epoch)
{
	UStaticMesh* Own = Epoch.IsNone() ? nullptr : FindMesh(TEXT("Props"), FName(*(Buildable.ToString() + TEXT("_") + Epoch.ToString())));
	return Own ? Own : FindMesh(TEXT("Props"), Buildable);
}

bool OWGSurface::SetWall(UPrimitiveComponent& Component, FName Surface, const FVector& Size)
{
	UMaterialInterface* Base = Surface.IsNone() || IsRunningDedicatedServer() ? nullptr : FindWorldMaterial(TEXT("MW_") + Surface.ToString());
	if (!Base)
	{
		return false;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, &Component);
	Material->SetVectorParameterValue(TEXT("Size"), FLinearColor(float(Size.X), float(Size.Y), float(Size.Z)));
	Component.SetMaterial(0, Material);
	return true;
}

UMaterialInterface* OWGSurface::MakeWater(UObject& Owner)
{
	UMaterialInterface* Water = IsRunningDedicatedServer() ? nullptr : FindWorldMaterial(TEXT("M_Water"));
	return Water ? Water : MakeGround(Owner, FName(), FLinearColor(0.02f, 0.10f, 0.16f));
}

void OWGSurface::SetTint(UPrimitiveComponent& Component, const FLinearColor& Tint)
{
	UMaterialInterface* Base = IsRunningDedicatedServer() ? nullptr : Component.GetMaterial(0);
	if (Base)
	{
		UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Base);
		if (!Material)
		{
			Material = UMaterialInstanceDynamic::Create(Base, &Component);
			Component.SetMaterial(0, Material);
		}
		Material->SetVectorParameterValue(TEXT("Tint"), Tint);
	}
}

void OWGSurface::SetColor(UPrimitiveComponent& Component, const FString& Hex)
{
	SetColor(Component, FLinearColor(FColor::FromHex(Hex)));
}
