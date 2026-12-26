#include "SOWGBuildMenu.h"

#include "GameFramework/Pawn.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGInventoryComponent.h"
#include "OWGPlayerController.h"
#include "OWGSlateHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"

using namespace OWGSlate;

void SOWGBuildMenu::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	OnClose = InArgs._OnClose;

	const TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	const TArray<FString> Categories = GetCategories();
	for (const FString& Category : Categories)
	{
		Tabs->AddSlot()
			.AutoWidth()
			.Padding(3.f)
			[
				SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center)
				.ButtonColorAndOpacity(this, &SOWGBuildMenu::GetTabColor, Category)
				.OnClicked(this, &SOWGBuildMenu::ShowCategory, Category)
				[
					MakeText(Category, 13)
				]
			];
	}

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(TEXT("Bauen"), 22));
	AddRow(Box, Tabs);
	AddRow(Box, SAssignNew(PartsBox, SBox).WidthOverride(1000.f).HeightOverride(420.f));
	AddRow(Box, MakeText(TEXT("Beim Bauen: Linksklick setzt, Mausrad oder R dreht, Alt schaltet das Einrasten um. Esc oder Rechtsklick beendet, B öffnet dieses Fenster wieder."), 12));
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGBuildMenu::Close)[MakeText(TEXT("Nicht bauen, zurück ins Spiel"), 14)]);

	ChildSlot
	[
		MakeWindow(Box)
	];

	if (!Categories.IsEmpty())
	{
		ShowCategory(Categories[0]);
	}
}

bool SOWGBuildMenu::IsVisiblePart(const FOWGBuildableRow& Row) const
{
	return Player.IsValid() && Player->CanUse(Row.Epoch, Row.Stage) && Player->HasSeenAll(Row.Cost);
}

TArray<FString> SOWGBuildMenu::GetCategories() const
{
	TArray<FString> Categories;
	UOWGDataSubsystem::Get().Buildables->ForeachRow<FOWGBuildableRow>(TEXT("GetCategories"), [&](const FName&, const FOWGBuildableRow& Row)
	{
		if (IsVisiblePart(Row) && !Categories.Contains(Row.Category))
		{
			Categories.Add(Row.Category);
		}
	});
	return Categories;
}

FReply SOWGBuildMenu::ShowCategory(FString Category)
{
	Shown = Category;
	const TSharedRef<SWrapBox> Parts = SNew(SWrapBox).UseAllottedSize(true);
	UOWGDataSubsystem::Get().Buildables->ForeachRow<FOWGBuildableRow>(TEXT("ShowCategory"), [&](const FName& Id, const FOWGBuildableRow& Row)
	{
		if (!IsVisiblePart(Row) || Row.Category != Category)
		{
			return;
		}
		Parts->AddSlot()
			.Padding(4.f)
			[
				SNew(SBox)
				.WidthOverride(190.f)
				.HeightOverride(90.f)
				[
					SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Fill).VAlign(VAlign_Center)
					.ButtonColorAndOpacity(this, &SOWGBuildMenu::GetPartColor, Id)
					.OnClicked(this, &SOWGBuildMenu::Choose, Id)
					[
						MakeWithIcon(TEXT("Buildables"), Id, GetEpoch(Player), 56.f,
							SNew(STextBlock)
							.Text(FText::FromString(FString::Printf(TEXT("%s\n%s"), *Row.DisplayName, *DescribeCost(Row.Cost))))
							.Font(GetTextFont(11))
							.AutoWrapText(true))
					]
				]
			];
	});
	PartsBox->SetContent(Parts);
	return FReply::Handled();
}

FSlateColor SOWGBuildMenu::GetPartColor(FName Buildable) const
{
	const APawn* Pawn = Player.IsValid() ? Player->GetPawn() : nullptr;
	const UOWGInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UOWGInventoryComponent>() : nullptr;
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGBuildableRow* Row = Data.Find<FOWGBuildableRow>(Data.Buildables, Buildable);
	return Inventory && Inventory->HasItems(Row->Cost) ? AvailableColor : MissingColor;
}

FSlateColor SOWGBuildMenu::GetTabColor(FString Category) const
{
	return Category == Shown ? FLinearColor(1.f, 0.9f, 0.6f) : FLinearColor(0.55f, 0.55f, 0.55f);
}

FReply SOWGBuildMenu::Choose(FName Buildable)
{
	if (Player.IsValid())
	{
		Player->PendingBuildable = Buildable;
	}
	return Close();
}

FReply SOWGBuildMenu::Close()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}
