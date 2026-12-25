#pragma once

#include "NativeGameplayTags.h"

// Epochen sind Tags statt eines Enums, damit neue Epochen ohne Umbau dazukommen.
namespace OWGTags
{
	OWGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Epoch);
	OWGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Epoch_Roman);
	OWGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Epoch_Medieval);
	OWGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Epoch_Norse);
}
