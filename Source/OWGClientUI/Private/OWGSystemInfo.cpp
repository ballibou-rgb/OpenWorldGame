#include "OWGSystemInfo.h"

#include "HAL/PlatformMisc.h"
#include "OWGBuildSettings.h"

FString OWGSystemInfo::GetGraphicsCard()
{
	return FPlatformMisc::GetPrimaryGPUBrand();
}

FString OWGSystemInfo::GetDriverHint()
{
	// Linux meldet z. B. "NVIDIA GeForce GTX 1070 (NVIDIA UNIX x86_64 Kernel Module  550.163.01  ...)".
	const FString Marker = TEXT("Kernel Module");
	const FString Card = GetGraphicsCard();
	const int32 Start = Card.Find(Marker);
	if (Start == INDEX_NONE)
	{
		return FString();
	}
	const int32 Version = FCString::Atoi(*Card.Mid(Start + Marker.Len()).TrimStart());
	if (Version <= 0 || Version >= OWGBuildSettings::OldestNvidiaDriver)
	{
		return FString();
	}
	return FString::Printf(TEXT("Dein NVIDIA-Treiber (%d) ist älter als empfohlen (%d). Das Spiel läuft trotzdem. Bei Bildfehlern oder Abstürzen hilft ein neuerer Treiber."),
		Version, OWGBuildSettings::OldestNvidiaDriver);
}
