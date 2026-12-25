#pragma once

#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace OWGSlate
{
	inline TSharedRef<SWidget> MakeText(const FString& Text, int32 Size)
	{
		return SNew(STextBlock)
			.Text(FText::FromString(Text))
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", Size));
	}

	inline void AddRow(const TSharedRef<SVerticalBox>& Box, const TSharedRef<SWidget>& Row, float Padding = 6.f)
	{
		Box->AddSlot()
			.AutoHeight()
			.Padding(Padding)
			[
				Row
			];
	}

	inline FString GetItemName(FName Item)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Item);
		return Row ? Row->DisplayName : Item.ToString();
	}

	inline FString DescribeCost(const TMap<FName, int32>& Cost)
	{
		FString Text;
		for (const TPair<FName, int32>& Pair : Cost)
		{
			Text += FString::Printf(TEXT("%s%d %s"), Text.IsEmpty() ? TEXT("") : TEXT(", "), Pair.Value, *GetItemName(Pair.Key));
		}
		return Text.IsEmpty() ? FString(TEXT("kostenlos")) : Text;
	}

	inline const TCHAR* GetSlotName(EOWGEquipSlot Slot)
	{
		switch (Slot)
		{
		case EOWGEquipSlot::Head: return TEXT("Kopf");
		case EOWGEquipSlot::Body: return TEXT("Körper");
		case EOWGEquipSlot::Legs: return TEXT("Beine");
		case EOWGEquipSlot::Feet: return TEXT("Füße");
		case EOWGEquipSlot::Cloak: return TEXT("Umhang");
		case EOWGEquipSlot::MainHand: return TEXT("Haupthand");
		case EOWGEquipSlot::OffHand: return TEXT("Nebenhand");
		default: return TEXT("");
		}
	}

	/** Bis es Bilder gibt, zeigt die Farbe eines Felds die Art des Gegenstands. */
	inline FLinearColor GetCategoryColor(EOWGItemCategory Category)
	{
		switch (Category)
		{
		case EOWGItemCategory::Wood: return FLinearColor(0.45f, 0.28f, 0.12f);
		case EOWGItemCategory::Fiber: return FLinearColor(0.55f, 0.6f, 0.25f);
		case EOWGItemCategory::Stone: return FLinearColor(0.5f, 0.5f, 0.52f);
		case EOWGItemCategory::Ore: return FLinearColor(0.6f, 0.4f, 0.3f);
		case EOWGItemCategory::Liquid: return FLinearColor(0.2f, 0.45f, 0.75f);
		case EOWGItemCategory::Crop: return FLinearColor(0.35f, 0.65f, 0.2f);
		case EOWGItemCategory::Alchemy: return FLinearColor(0.55f, 0.3f, 0.65f);
		case EOWGItemCategory::AnimalProduct: return FLinearColor(0.7f, 0.3f, 0.3f);
		case EOWGItemCategory::Food: return FLinearColor(0.8f, 0.55f, 0.2f);
		default: return FLinearColor(0.4f, 0.45f, 0.6f);
		}
	}

	inline const FLinearColor AvailableColor(0.35f, 0.65f, 0.35f);
	inline const FLinearColor MissingColor(0.45f, 0.3f, 0.3f);
}
