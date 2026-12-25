#include "OWGServerConfig.h"

#include "GameplayTagContainer.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "OWGGameplayTags.h"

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

	if (MaxPlayers < 1)
	{
		OutError = FString::Printf(TEXT("MaxPlayers muss mindestens 1 sein, ist aber %d"), MaxPlayers);
		return false;
	}

	if (EpochMode == EOWGEpochMode::Fixed)
	{
		const FGameplayTag RootTag = OWGTags::Epoch;
		const FGameplayTag EpochTag = FGameplayTag::RequestGameplayTag(FixedEpoch, /*ErrorIfNotFound*/ false);
		if (!EpochTag.IsValid() || EpochTag == RootTag || !EpochTag.MatchesTag(RootTag))
		{
			OutError = FString::Printf(TEXT("Epoche '%s' ist unbekannt"), *FixedEpoch.ToString());
			return false;
		}
	}

	return true;
}
