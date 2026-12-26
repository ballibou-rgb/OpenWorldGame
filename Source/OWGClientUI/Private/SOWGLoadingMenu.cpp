#include "SOWGLoadingMenu.h"

#include "OWGSlateHelpers.h"
#include "SOWGHud.h"
#include "Widgets/Input/SButton.h"

using namespace OWGSlate;

void SOWGLoadingMenu::Construct(const FArguments& InArgs)
{
	OnCancel = InArgs._OnCancel;

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeLiveText(InArgs._Title, 24));
	AddRow(Box, SNew(SBox).WidthOverride(620.f).HeightOverride(34.f)[SNew(SOWGBar).Fill(FString(TEXT("Bar_Stamina"))).Value(InArgs._Progress)], 10.f);
	AddRow(Box, MakeWrappedText(InArgs._Details, 15, 620.f));
	if (OnCancel.IsBound())
	{
		AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGLoadingMenu::Cancel)[MakeText(TEXT("Abbrechen"), 16)], 14.f);
	}
	ChildSlot[MakeWindow(Box)];
}

FReply SOWGLoadingMenu::Cancel()
{
	OnCancel.ExecuteIfBound();
	return FReply::Handled();
}
