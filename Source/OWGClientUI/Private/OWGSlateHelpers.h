#pragma once

#include "OWGArt.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGPlayerController.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace OWGSlate
{
	/** Ab dieser Groesse ist es eine Ueberschrift und bekommt die Zierschrift. */
	constexpr int32 TitleSize = 18;

	inline FSlateFontInfo GetTextFont(int32 Size)
	{
		return Size >= TitleSize ? OWGArt::GetTitleFont(Size) : OWGArt::GetFont(Size);
	}

	inline TSharedRef<SWidget> MakeText(const FString& Text, int32 Size)
	{
		return SNew(STextBlock)
			.Text(FText::FromString(Text))
			.Font(GetTextFont(Size))
			.ColorAndOpacity(Size >= TitleSize ? OWGArt::Gold : OWGArt::Cream)
			.ShadowOffset(FVector2D(1.0, 1.0))
			.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	}

	/** Text, der sich waehrend der Anzeige aendert */
	inline TSharedRef<SWidget> MakeLiveText(TFunction<FText()> GetText, int32 Size)
	{
		return SNew(STextBlock)
			.Text_Lambda([GetText] { return GetText ? GetText() : FText::GetEmpty(); })
			.Font(OWGArt::GetFont(Size, true))
			.ColorAndOpacity(OWGArt::Cream)
			.ShadowOffset(FVector2D(1.0, 2.0))
			.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	}

	/** Mehrzeiliger Text mit fester Breite */
	inline TSharedRef<SWidget> MakeWrappedText(TFunction<FText()> GetText, int32 Size, float Width)
	{
		return SNew(SBox).WidthOverride(Width)
			[
				SNew(STextBlock)
				.Text_Lambda([GetText] { return GetText ? GetText() : FText::GetEmpty(); })
				.Font(OWGArt::GetFont(Size))
				.ColorAndOpacity(OWGArt::Cream)
				.ShadowOffset(FVector2D(1.0, 1.0))
				.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f))
				.AutoWrapText(true)
			];
	}

	inline TSharedRef<SWidget> MakePicture(const FString& Name, float Width, float Height)
	{
		return SNew(SBox).WidthOverride(Width).HeightOverride(Height)[SNew(SImage).Image(OWGArt::GetBrush(Name))];
	}

	/** Epoche des eigenen Charakters. Danach richtet sich, wie gemeinsame Gegenstaende aussehen. */
	inline FName GetEpoch(const TWeakObjectPtr<AOWGPlayerController>& Player)
	{
		return Player.IsValid() ? Player->GetProgress().Epoch : FName();
	}

	/** Symbol aus Content/OWG/UI/Items oder Buildables vor dem Text. Gibt es keines, bleibt nur der Text. */
	inline TSharedRef<SWidget> MakeWithIcon(const TCHAR* Folder, FName Name, FName Epoch, float Size, const TSharedRef<SWidget>& Content)
	{
		const FSlateBrush* Picture = OWGArt::FindIcon(Folder, Name, Epoch);
		if (!Picture)
		{
			return Content;
		}
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 10.f, 0.f))
			[
				SNew(SBox).WidthOverride(Size).HeightOverride(Size)[SNew(SImage).Image(Picture)]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				Content
			];
	}

	/** Holztafel mit Bronzerahmen */
	inline TSharedRef<SWidget> MakePanel(const TSharedRef<SWidget>& Content)
	{
		return SNew(SBorder)
			.BorderImage(OWGArt::GetBrush(TEXT("Panel_Dark"), 32.f / 512.f, 32.f / 512.f))
			.BorderBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.96f))
			.Padding(FMargin(36.f, 28.f))
			[
				Content
			];
	}

	/** Fenster in der Mitte, dahinter ist das Spiel oder der Hintergrund abgedunkelt */
	inline TSharedRef<SWidget> MakeWindow(const TSharedRef<SWidget>& Content)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.45f))
			.Padding(FMargin(24.f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				MakePanel(Content)
			];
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

	inline const TCHAR* GetToolTypeName(EOWGToolType Tool)
	{
		switch (Tool)
		{
		case EOWGToolType::Shovel: return TEXT("Schaufel");
		case EOWGToolType::Knife: return TEXT("Messer");
		case EOWGToolType::Saw: return TEXT("Säge");
		case EOWGToolType::Hammer: return TEXT("Bauhammer");
		case EOWGToolType::SmithHammer: return TEXT("Schmiedehammer");
		case EOWGToolType::Chisel: return TEXT("Meißel");
		default: return TEXT("Werkzeug");
		}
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
		case EOWGEquipSlot::Neck: return TEXT("Hals");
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

	inline const FLinearColor AvailableColor(0.75f, 1.f, 0.65f);
	inline const FLinearColor MissingColor(0.55f, 0.42f, 0.42f);
}
