#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"

struct FButtonStyle;
struct FEditableTextBoxStyle;
struct FSlateBrush;

/**
 * Bilder und Schriften der Menues aus Content/OWG/UI. Sie werden als PNG oder JPG direkt geladen, ein Import im
 * Editor ist nicht noetig. Fehlt ein Bild, bleibt die Stelle leer und das Menue bedienbar.
 */
namespace OWGArt
{
	/** nullptr, wenn es das Bild nicht gibt. Border: Anteil des Rands, der beim Dehnen erhalten bleibt (0 = ganzes Bild dehnen). */
	const FSlateBrush* Find(const FString& Name, float BorderX = 0.f, float BorderY = 0.f);
	/** Wie Find, aber ersatzweise unsichtbar statt nullptr */
	const FSlateBrush* GetBrush(const FString& Name, float BorderX = 0.f, float BorderY = 0.f);

	/** Symbol eines Gegenstands (Folder "Items") oder Bauteils ("Buildables"), zuerst das der Epoche, dann das allgemeine. nullptr = gibt es nicht */
	const FSlateBrush* FindIcon(const TCHAR* Folder, FName Name, FName Epoch);

	FSlateFontInfo GetFont(int32 Size, bool bBold = false);
	FSlateFontInfo GetTitleFont(int32 Size);

	/** Breite Knoepfe aus Leder und Bronze */
	const FButtonStyle& GetButtonStyle();
	/** Quadratische Felder aus Stein */
	const FButtonStyle& GetSlotStyle();
	const FEditableTextBoxStyle& GetTextBoxStyle();

	inline const FLinearColor Gold(0.83f, 0.60f, 0.24f);
	inline const FLinearColor Cream(0.86f, 0.79f, 0.64f);
}
