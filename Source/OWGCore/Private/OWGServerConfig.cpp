#include "OWGServerConfig.h"

#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

bool UOWGServerConfig::ApplyCommandLine(FString& OutError)
{
	const TCHAR* CommandLine = FCommandLine::Get();

	FString ModeText;
	if (FParse::Value(CommandLine, TEXT("OWGEpochMode="), ModeText))
	{
		if (ModeText.Equals(TEXT("Fixed"), ESearchCase::IgnoreCase))
		{
			EpochMode = EOWGEpochMode::Fixed;
		}
		else if (ModeText.Equals(TEXT("Mixed"), ESearchCase::IgnoreCase))
		{
			EpochMode = EOWGEpochMode::Mixed;
		}
		else
		{
			OutError = FString::Printf(TEXT("OWGEpochMode '%s' ist unbekannt (Fixed oder Mixed)"), *ModeText);
			return false;
		}
	}

	FString EpochText;
	if (FParse::Value(CommandLine, TEXT("OWGEpoch="), EpochText))
	{
		FixedEpoch = FName(*EpochText);
	}

	FParse::Value(CommandLine, TEXT("OWGMaxPlayers="), MaxPlayers);
	FParse::Value(CommandLine, TEXT("OWGResourceMultiplier="), ResourceMultiplier);
	FParse::Value(CommandLine, TEXT("OWGWorld="), WorldName);
	FParse::Value(CommandLine, TEXT("OWGSaveDir="), SaveDir);

	if (MaxPlayers < 1)
	{
		OutError = FString::Printf(TEXT("MaxPlayers muss mindestens 1 sein, ist aber %d"), MaxPlayers);
		return false;
	}
	if (ResourceMultiplier <= 0.f || AutosaveSeconds <= 0.f)
	{
		OutError = TEXT("ResourceMultiplier und AutosaveSeconds muessen groesser als 0 sein");
		return false;
	}
	if (WorldName.IsEmpty() || FPaths::MakeValidFileName(WorldName) != WorldName)
	{
		OutError = FString::Printf(TEXT("WorldName '%s' ist kein gueltiger Dateiname"), *WorldName);
		return false;
	}
	return true;
}

bool UOWGServerConfig::IsEpochAllowed(FName Epoch) const
{
	return EpochMode == EOWGEpochMode::Mixed || Epoch == FixedEpoch;
}

FString UOWGServerConfig::GetDatabasePath() const
{
	const FString Directory = SaveDir.IsEmpty() ? FPaths::ProjectSavedDir() / TEXT("Worlds") : SaveDir;
	return FPaths::ConvertRelativePathToFull(Directory / WorldName + TEXT(".db"));
}
