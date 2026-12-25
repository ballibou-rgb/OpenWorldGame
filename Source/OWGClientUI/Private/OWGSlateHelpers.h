#pragma once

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
}
