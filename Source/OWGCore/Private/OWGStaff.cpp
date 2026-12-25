#include "OWGStaff.h"

#include "Misc/DateTime.h"

const TCHAR* OWGStaff::GetRoleName(EOWGStaffRole Role)
{
	switch (Role)
	{
	case EOWGStaffRole::Moderator: return TEXT("Mod");
	case EOWGStaffRole::Admin: return TEXT("Admin");
	case EOWGStaffRole::Owner: return TEXT("Inhaber");
	case EOWGStaffRole::Operator: return TEXT("Betreiber");
	default: return TEXT("Spieler");
	}
}

FString OWGStaff::FormatAccount(const FString& Account)
{
	FString Text;
	for (int32 Index = 0; Index < AccountDigits && Index < Account.Len(); ++Index)
	{
		if (Index > 0 && Index % 4 == 0)
		{
			Text.AppendChar(TEXT('-'));
		}
		Text.AppendChar(Account[Index]);
	}
	return Text;
}

FString OWGStaff::ParseAccount(const FString& Line)
{
	FString Digits;
	for (const TCHAR Letter : Line.ToUpper())
	{
		if (Letter == TEXT('#'))
		{
			break; // danach kommt eine Notiz
		}
		if ((Letter >= TEXT('0') && Letter <= TEXT('9')) || (Letter >= TEXT('A') && Letter <= TEXT('F')))
		{
			Digits.AppendChar(Letter);
		}
		else if (Letter != TEXT('-') && Letter != TEXT(' ') && Letter != TEXT('\r') && Letter != TEXT('\t'))
		{
			return FString();
		}
	}
	return Digits.Len() == AccountDigits ? Digits : FString();
}

FString OWGStaff::FormatTime(int64 UnixTime)
{
	const int64 Offset = FDateTime::Now().ToUnixTimestamp() - FDateTime::UtcNow().ToUnixTimestamp();
	return FDateTime::FromUnixTimestamp(UnixTime + Offset).ToString(TEXT("%d.%m.%Y %H:%M"));
}

bool OWGStaff::CanPunish(EOWGStaffRole Actor, EOWGStaffRole Target, EOWGPenalty Kind, int32 Minutes, int32 ModMaxMinutes)
{
	if (Actor < EOWGStaffRole::Moderator || Actor <= Target || Minutes < 0)
	{
		return false;
	}
	const bool bLasting = Kind == EOWGPenalty::Mute || Kind == EOWGPenalty::Ban;
	return Actor >= EOWGStaffRole::Admin || !bLasting || (Minutes > 0 && Minutes <= ModMaxMinutes);
}

bool OWGStaff::CanLift(EOWGStaffRole Actor, EOWGStaffRole Target, EOWGPenalty Kind)
{
	return Actor > Target && Actor >= (Kind == EOWGPenalty::Mute ? EOWGStaffRole::Moderator : EOWGStaffRole::Admin);
}

bool OWGStaff::CanSetRole(EOWGStaffRole Actor, EOWGStaffRole Current, EOWGStaffRole New)
{
	// Inhaber und Betreiber stehen nur in Dateien auf dem Server, nie im Menue.
	return Actor >= EOWGStaffRole::Admin && Actor > Current && Actor > New && New <= EOWGStaffRole::Admin;
}
