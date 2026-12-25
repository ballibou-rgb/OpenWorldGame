#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.h"

/** Wer darf was. Der Server entscheidet damit, das Menue zeigt damit nur an, was geht. Plan: Docs/KEYS.md */
namespace OWGStaff
{
	/** So viele Zeichen der Kontonummer stehen in Betreiber.txt und werden angezeigt. Genug, dass sie niemand nachbauen kann. */
	inline constexpr int32 AccountDigits = 20;

	OWGCORE_API const TCHAR* GetRoleName(EOWGStaffRole Role);
	/** "A1B2-C3D4-..." aus dem vollen Konto */
	OWGCORE_API FString FormatAccount(const FString& Account);
	/** Umkehrung fuer eine Zeile aus Betreiber.txt. Leer, wenn die Zeile keine Kontonummer enthaelt. */
	OWGCORE_API FString ParseAccount(const FString& Line);
	/** Unix-Zeit als Datum und Uhrzeit dieses Rechners */
	OWGCORE_API FString FormatTime(int64 UnixTime);

	/** Minutes 0 = dauerhaft. ModMaxMinutes = laengste Auszeit, die ein Mod geben darf. */
	OWGCORE_API bool CanPunish(EOWGStaffRole Actor, EOWGStaffRole Target, EOWGPenalty Kind, int32 Minutes, int32 ModMaxMinutes);
	OWGCORE_API bool CanLift(EOWGStaffRole Actor, EOWGStaffRole Target, EOWGPenalty Kind);
	OWGCORE_API bool CanSetRole(EOWGStaffRole Actor, EOWGStaffRole Current, EOWGStaffRole New);
}
