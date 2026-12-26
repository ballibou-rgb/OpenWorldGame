#include "SOWGMapMenu.h"

#include "GameFramework/Pawn.h"
#include "OWGBiomeMap.h"
#include "OWGDataRows.h"
#include "OWGLand.h"
#include "OWGPlayerController.h"
#include "OWGSlateHelpers.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"

using namespace OWGSlate;

namespace
{
	constexpr float MapPixels = 720.f;
	const FLinearColor UnknownColor(0.03f, 0.03f, 0.04f);
	const FLinearColor PlayerColor(1.f, 1.f, 1.f);
	const FLinearColor SpawnColor(0.1f, 0.4f, 1.f);
	const FLinearColor GraveColor(1.f, 0.05f, 0.05f);
}

void SOWGMap::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
}

FVector2D SOWGMap::ComputeDesiredSize(float) const
{
	return FVector2D(MapPixels, MapPixels);
}

int32 SOWGMap::OnPaint(const FPaintArgs&, const FGeometry& AllottedGeometry, const FSlateRect&,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle&, bool) const
{
	const FSlateBrush* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
	auto DrawBox = [&](float X, float Y, float Size, const FLinearColor& Color, int32 Layer)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, Layer,
			AllottedGeometry.ToPaintGeometry(FVector2f(Size, Size), FSlateLayoutTransform(FVector2f(X, Y))),
			Brush, ESlateDrawEffect::None, Color);
	};

	DrawBox(0.f, 0.f, MapPixels, UnknownColor, LayerId);
	if (!Player.IsValid())
	{
		return LayerId;
	}

	const FOWGProgress& Progress = Player->GetProgress();
	constexpr float CellPixels = MapPixels / OWGBiomeMap::MapSide;
	for (int32 Cell = 0; Cell < OWGBiomeMap::MapSide * OWGBiomeMap::MapSide; ++Cell)
	{
		if (!OWGBiomeMap::IsExplored(Progress.Explored, Cell))
		{
			continue;
		}
		if (const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(OWGBiomeMap::GetMapCellCenter(Cell))))
		{
			// Hoehe und Wasser: Berge heller, Taeler dunkler
			const FVector Middle = OWGBiomeMap::GetMapCellCenter(Cell);
			const double Height = OWGLand::GetHeight(Middle.X, Middle.Y);
			const FLinearColor Land = FLinearColor(FColor::FromHex(Biome->Color)) * float(FMath::Clamp(0.75 + Height / 12000.0, 0.75, 1.5));
			const FLinearColor Sea = FLinearColor(0.03f, 0.12f, 0.22f) * float(FMath::Clamp(1.3 + Height / 1500.0, 0.5, 1.3));
			FLinearColor Color = Height < 0.0 ? Sea : Land;
			Color.A = 1.f;
			// Norden ist oben, wie im Weltgenerator.
			DrawBox((Cell % OWGBiomeMap::MapSide) * CellPixels, (Cell / OWGBiomeMap::MapSide) * CellPixels, CellPixels + 0.5f,
				Color, LayerId + 1);
		}
	}

	auto DrawMarker = [&](const FVector& Location, float Size, const FLinearColor& Color)
	{
		constexpr double WorldSize = OWGBiomeMap::MapSide * OWGBiomeMap::MapCellSize;
		const float X = float((Location.X / WorldSize + 0.5) * MapPixels);
		const float Y = float((Location.Y / WorldSize + 0.5) * MapPixels);
		DrawBox(X - Size * 0.5f - 2.f, Y - Size * 0.5f - 2.f, Size + 4.f, FLinearColor(0.f, 0.f, 0.f), LayerId + 2);
		DrawBox(X - Size * 0.5f, Y - Size * 0.5f, Size, Color, LayerId + 3);
	};
	DrawMarker(Progress.Spawn, 10.f, SpawnColor);
	if (Progress.bHasGrave)
	{
		DrawMarker(Progress.Grave, 12.f, GraveColor);
	}
	if (const APawn* Pawn = Player->GetPawn())
	{
		DrawMarker(Pawn->GetActorLocation(), 8.f, PlayerColor);
	}
	return LayerId + 3;
}

void SOWGMapMenu::Construct(const FArguments& InArgs)
{
	OnClose = InArgs._OnClose;

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(TEXT("Karte   (weiß: du, blau: hier wachst du auf, rot: dein Grab, schwarz: unentdeckt)"), 14));
	AddRow(Box, SNew(SOWGMap).Player(InArgs._Player));
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGMapMenu::Close)[MakeText(TEXT("Schließen"), 16)]);

	ChildSlot
	[
		MakeWindow(Box)
	];
}

FReply SOWGMapMenu::Close()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}
