#include "SOWGEventMenu.h"

#include "OWGSlateHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"

using namespace OWGSlate;

void SOWGEventMenu::Construct(const FArguments& InArgs)
{
	OnClose = InArgs._OnClose;

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(TEXT("Während du weg warst"), 22));
	for (const FString& Line : InArgs._Lines)
	{
		AddRow(Box, MakeText(Line, 13), 2.f);
	}
	AddRow(Box, SNew(SButton).OnClicked(this, &SOWGEventMenu::Close)[MakeText(TEXT("Weiter"), 16)]);

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.03f, 0.85f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			Box
		]
	];
}

FReply SOWGEventMenu::Close()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}
