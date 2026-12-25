#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UPrimitiveComponent;

/** Einfarbige Oberflaeche fuer die Platzhalter. Die Grundformen von Unreal tragen selbst ein Gittermaterial ohne Farbeinstellung. */
namespace OWGSurface
{
	/** Material des Bauteils, beim ersten Aufruf wird es angelegt. Auf dem Dedicated Server immer nullptr. */
	OWGWORLD_API UMaterialInstanceDynamic* Get(UPrimitiveComponent& Component);
	OWGWORLD_API void SetColor(UPrimitiveComponent& Component, const FLinearColor& Color);
	/** Fototextur aus Content/OWG/World. false = fehlt, siehe Scripts/import-textures.sh */
	OWGWORLD_API bool SetGround(UPrimitiveComponent& Component, FName Ground);
	/** Farbe als Hex-Wert aus den Spieldaten */
	OWGWORLD_API void SetColor(UPrimitiveComponent& Component, const FString& Hex);
}
