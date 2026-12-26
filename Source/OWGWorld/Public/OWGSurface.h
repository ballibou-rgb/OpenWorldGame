#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPrimitiveComponent;
class UStaticMesh;

/** Einfarbige Oberflaeche fuer die Platzhalter. Die Grundformen von Unreal tragen selbst ein Gittermaterial ohne Farbeinstellung. */
namespace OWGSurface
{
	/** Material des Bauteils, beim ersten Aufruf wird es angelegt. Auf dem Dedicated Server immer nullptr. */
	OWGWORLD_API UMaterialInstanceDynamic* Get(UPrimitiveComponent& Component);
	OWGWORLD_API void SetColor(UPrimitiveComponent& Component, const FLinearColor& Color);
	/** Fototextur aus Content/OWG/World. false = fehlt, siehe Scripts/import-textures.sh */
	OWGWORLD_API bool SetGround(UPrimitiveComponent& Component, FName Ground);
	/** Material eines Bodens: Fototextur oder, falls sie fehlt, einfarbig. Owner haelt das neue Material fest. */
	OWGWORLD_API UMaterialInterface* MakeGround(UObject& Owner, FName Ground, const FLinearColor& Color);
	/** Durchscheinendes Wasser aus Content/OWG/World, sonst einfarbig */
	OWGWORLD_API UMaterialInterface* MakeWater(UObject& Owner);
	/** Fotografiertes Modell aus Content/OWG/Nature. nullptr = nicht importiert, siehe Scripts/import-nature.sh, oder Server */
	OWGWORLD_API UStaticMesh* FindModel(FName Model);
	/** Mit ComfyUI erzeugtes Modell eines Bauteils aus Content/OWG/Props, zuerst das der Epoche, dann das allgemeine. nullptr = gibt es nicht */
	OWGWORLD_API UStaticMesh* FindProp(FName Buildable, FName Epoch);
	/** Fototextur auf einem Bauteil dieser Groesse in Metern. false = nicht importiert */
	OWGWORLD_API bool SetWall(UPrimitiveComponent& Component, FName Surface, const FVector& Size);
	/** Faerbt ein Modell aus Props um. Weiss = wie gemalt, ueber 1 heller */
	OWGWORLD_API void SetTint(UPrimitiveComponent& Component, const FLinearColor& Tint);
	/** Farbe als Hex-Wert aus den Spieldaten */
	OWGWORLD_API void SetColor(UPrimitiveComponent& Component, const FString& Hex);
}
