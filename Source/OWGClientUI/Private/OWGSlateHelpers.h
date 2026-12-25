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
}
