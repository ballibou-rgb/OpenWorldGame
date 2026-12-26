#include "SOWGHud.h"

#include "OWGArt.h"
#include "OWGSlateHelpers.h"
#include "SOWGHotbar.h"
#include "Rendering/DrawElements.h"
#include "Styling/SlateBrush.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SOverlay.h"

using namespace OWGSlate;

void SOWGBar::Construct(const FArguments& InArgs)
{
	Fill = OWGArt::GetBrush(InArgs._Fill, 14.f / 512.f, 14.f / 48.f);
	Value = InArgs._Value;
	ForceVolatile(true);
}

FVector2D SOWGBar::ComputeDesiredSize(float) const
{
	return FVector2D(300.0, 30.0);
}

int32 SOWGBar::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& OutElements,
	int32 LayerId, const FWidgetStyle&, bool) const
{
	constexpr float Rim = 8.f;
	const FVector2f Size = Geometry.GetLocalSize();
	FSlateDrawElement::MakeBox(OutElements, LayerId, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2f(0.f, 0.f))),
		OWGArt::GetBrush(TEXT("Bar_Back"), 24.f / 512.f, 24.f / 64.f), ESlateDrawEffect::None, FLinearColor::White);
	const float Width = (Size.X - Rim * 2.f) * FMath::Clamp(Value ? Value() : 0.f, 0.f, 1.f);
	if (Width > 1.f)
	{
		FSlateDrawElement::MakeBox(OutElements, LayerId + 1,
			Geometry.ToPaintGeometry(FVector2f(Width, Size.Y - Rim * 2.f), FSlateLayoutTransform(FVector2f(Rim, Rim))), Fill, ESlateDrawEffect::None, FLinearColor::White);
	}
	return LayerId + 1;
}

void SOWGHud::Construct(const FArguments& InArgs)
{
	const TFunction<float(int32)> Vital = InArgs._Vital;
	const TFunction<FText()> ServerMessage = InArgs._ServerMessage;
	const TFunction<FText()> Building = InArgs._Building;
	const TSharedRef<SVerticalBox> Bars = SNew(SVerticalBox);
	AddRow(Bars, MakeLiveText(InArgs._Body, 14), 3.f);
	const TCHAR* const Names[] = { TEXT("Leben"), TEXT("Essen"), TEXT("Wasser"), TEXT("Ausdauer") };
	const TCHAR* const Fills[] = { TEXT("Bar_Health"), TEXT("Bar_Food"), TEXT("Bar_Water"), TEXT("Bar_Stamina") };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		AddRow(Bars, SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(84.f)[MakeText(Names[Index], 14)]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SOWGBar).Fill(FString(Fills[Index])).Value(TFunction<float()>([Vital, Index] { return Vital(Index); }))
			], 2.f);
	}

	ChildSlot
	[
		SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(26.f)
		[
			Bars
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(20.f)
		[
			SNew(SBorder)
			.BorderImage(OWGArt::GetBrush(TEXT("Tooltip"), 16.f / 256.f, 16.f / 128.f))
			.BorderBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.85f))
			.Padding(FMargin(20.f, 12.f))
			[
				MakeLiveText(InArgs._World, 14)
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(20.f)
		[
			SNew(SBorder)
			.Visibility_Lambda([ServerMessage]
			{
				return ServerMessage && !ServerMessage().IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			.BorderImage(OWGArt::GetBrush(TEXT("Tooltip"), 16.f / 256.f, 16.f / 128.f))
			.Padding(FMargin(24.f, 14.f))
			[
				MakeWrappedText(ServerMessage, 16, 560.f)
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(110.f)
		[
			MakeWrappedText(InArgs._Notice, 20, 900.f)
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(20.f)
		[
			MakeLiveText(InArgs._Stats, 13)
		]
		// Ueber den Leisten, darunter bleibt Platz fuer die Eingabezeile
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(26.f, 0.f, 0.f, 250.f))
		[
			MakeWrappedText(InArgs._Chat, 15, 560.f)
		]
		// Rechts neben den Leisten
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(440.f, 0.f, 0.f, 26.f))
		[
			MakeLiveText(InArgs._Effects, 14)
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(20.f)
		[
			SNew(SOWGHotbar).Player(InArgs._Player)
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(26.f)
		[
			SNew(SBorder)
			.Visibility_Lambda([Building] { return Building && !Building().IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.BorderImage(OWGArt::GetBrush(TEXT("Tooltip"), 16.f / 256.f, 16.f / 128.f))
			.Padding(FMargin(24.f, 12.f))
			[
				MakeLiveText(Building, 15)
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(26.f)
		[
			MakeLiveText(InArgs._Hand, 14)
		]
	];
}
