#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AOWGPlayerController;
class SBox;
struct FOWGBuildableRow;

/** Baumenue mit Reitern je Kategorie (B). Ein Klick waehlt das Teil und wechselt in die Bauvorschau. */
class SOWGBuildMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGBuildMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	/** Epoche und Stufe passen, und alle Materialien sind schon bekannt. Alles andere bleibt unsichtbar. */
	bool IsVisiblePart(const FOWGBuildableRow& Row) const;
	/** Kategorien in der Reihenfolge der Daten, nur solche mit baubaren Teilen */
	TArray<FString> GetCategories() const;
	FReply ShowCategory(FString Category);
	FReply Choose(FName Buildable);
	FReply Close();
	FSlateColor GetPartColor(FName Buildable) const;
	FSlateColor GetTabColor(FString Category) const;

	TWeakObjectPtr<AOWGPlayerController> Player;
	FSimpleDelegate OnClose;
	TSharedPtr<SBox> PartsBox;
	FString Shown;
};
