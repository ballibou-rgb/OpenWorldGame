#include "SOWGGlobe.h"

#include "GameFramework/Pawn.h"
#include "Input/Events.h"
#include "OWGBiomeMap.h"
#include "OWGDataRows.h"
#include "OWGLand.h"
#include "OWGPlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	constexpr float GlobePixels = 720.f;
	constexpr int32 TextureSide = 640;
	constexpr int32 GlobeMapSide = 512;

	/** Flache Karte in Farbe, gilt fuer eine Welt */
	TArray<FColor> GMapColors;
	int32 GMapRevision = 0;
	int32 GMapRows = 0;

	/** Aufgedeckt? Weich zwischen den Kartenfeldern, in Ost-West-Richtung rundherum */
	float GetKnownAt(const TArray<uint8>& Explored, double U, double V)
	{
		constexpr int32 Cells = OWGBiomeMap::MapSide;
		const double X = U * Cells - 0.5;
		const double Y = V * Cells - 0.5;
		const int32 X0 = FMath::FloorToInt32(X);
		const int32 Y0 = FMath::FloorToInt32(Y);
		auto Get = [&](int32 CellX, int32 CellY)
		{
			const int32 Row = FMath::Clamp(CellY, 0, Cells - 1);
			return OWGBiomeMap::IsExplored(Explored, Row * Cells + (CellX + Cells) % Cells) ? 1.0 : 0.0;
		};
		const double North = FMath::Lerp(Get(X0, Y0), Get(X0 + 1, Y0), X - X0);
		const double South = FMath::Lerp(Get(X0, Y0 + 1), Get(X0 + 1, Y0 + 1), X - X0);
		const double Known = FMath::Lerp(North, South, Y - Y0);
		return float(FMath::Clamp(Known * 2.0 - 0.3, 0.0, 1.0));
	}
}

void SOWGGlobe::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	SetClipping(EWidgetClipping::ClipToBounds);
	Texture = TStrongObjectPtr<UTexture2D>(UTexture2D::CreateTransient(TextureSide, TextureSide, PF_B8G8R8A8));
	Texture->UpdateResource();
	Brush.SetResourceObject(Texture.Get());
	Brush.ImageSize = FVector2f(GlobePixels, GlobePixels);
	Brush.DrawAs = ESlateBrushDrawType::Image;
	LookAtPlayer();
}

void SOWGGlobe::LookAtPlayer()
{
	if (const APawn* Pawn = Player.IsValid() ? Player->GetPawn() : nullptr)
	{
		View.LookAt(Pawn->GetActorLocation(), OWGBiomeMap::GetHalfSize());
		bChanged = true;
	}
}

FVector2D SOWGGlobe::ComputeDesiredSize(float) const
{
	return FVector2D(GlobePixels, GlobePixels);
}

bool SOWGGlobe::PaintMapRows()
{
	constexpr int32 RowsPerFrame = 12;
	if (GMapRevision != OWGBiomeMap::GetRevision())
	{
		GMapRevision = OWGBiomeMap::GetRevision();
		GMapRows = 0;
		GMapColors.Init(FColor(58, 50, 42), GlobeMapSide * GlobeMapSide);
	}
	if (GMapRows >= GlobeMapSide)
	{
		return false;
	}
	const double Half = OWGBiomeMap::GetHalfSize();
	const double Step = Half * 2.0 / GlobeMapSide;
	const int32 End = FMath::Min(GMapRows + RowsPerFrame, GlobeMapSide);
	for (; GMapRows < End; ++GMapRows)
	{
		for (int32 X = 0; X < GlobeMapSide; ++X)
		{
			const FVector Location((X + 0.5) * Step - Half, (GMapRows + 0.5) * Step - Half, 0.0);
			const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Location));
			GMapColors[GMapRows * GlobeMapSide + X] = OWGGlobe::GetMapColor(Biome ? FColor::FromHex(Biome->Color) : FColor(100, 100, 100),
				OWGLand::GetHeight(Location.X, Location.Y), OWGLand::GetHeight(Location.X - Step, Location.Y - Step));
		}
	}
	return true;
}

void SOWGGlobe::Render()
{
	const TArray<uint8>& Explored = Player->GetProgress().Explored;
	OWGGlobe::Render(View, GMapColors, GlobeMapSide, [&Explored](double U, double V) { return GetKnownAt(Explored, U, V); }, TextureSide, Pixels);

	// Der Grafikthread liest die Kopie spaeter und raeumt sie dann weg.
	const uint32 Pitch = TextureSide * sizeof(FColor);
	uint8* Copy = new uint8[Pitch * TextureSide];
	FMemory::Memcpy(Copy, Pixels.GetData(), Pitch * TextureSide);
	Texture->UpdateTextureRegions(0, 1, new FUpdateTextureRegion2D(0, 0, 0, 0, TextureSide, TextureSide), Pitch, sizeof(FColor), Copy,
		[](uint8* Data, const FUpdateTextureRegion2D* Region)
		{
			delete[] Data;
			delete Region;
		});
}

void SOWGGlobe::Tick(const FGeometry&, const double, const float)
{
	bChanged |= PaintMapRows();
	if (bChanged && Player.IsValid())
	{
		bChanged = false;
		Render();
	}
}

int32 SOWGGlobe::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
	FSlateWindowElementList& OutElements, int32 LayerId, const FWidgetStyle&, bool) const
{
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FVector2f Size = Geometry.GetLocalSize();
	auto DrawBox = [&](float X, float Y, float Width, const FLinearColor& Color, int32 Layer)
	{
		FSlateDrawElement::MakeBox(OutElements, Layer, Geometry.ToPaintGeometry(FVector2f(Width, Width), FSlateLayoutTransform(FVector2f(X, Y))),
			White, ESlateDrawEffect::None, Color);
	};
	FSlateDrawElement::MakeBox(OutElements, LayerId, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2f(0.f, 0.f))),
		&Brush, ESlateDrawEffect::None, FLinearColor::White);
	if (!Player.IsValid())
	{
		return LayerId;
	}

	auto DrawMarker = [&](const FVector& Location, float Width, const FLinearColor& Color)
	{
		FVector2D Place;
		if (View.Project(Location, OWGBiomeMap::GetHalfSize(), Place))
		{
			const float X = float(Place.X) * Size.X;
			const float Y = float(Place.Y) * Size.Y;
			DrawBox(X - Width * 0.5f - 2.f, Y - Width * 0.5f - 2.f, Width + 4.f, FLinearColor(0.f, 0.f, 0.f), LayerId + 1);
			DrawBox(X - Width * 0.5f, Y - Width * 0.5f, Width, Color, LayerId + 2);
		}
	};
	const FOWGProgress& Progress = Player->GetProgress();
	DrawMarker(Progress.Spawn, 10.f, FLinearColor(0.1f, 0.4f, 1.f));
	if (Progress.bHasGrave)
	{
		DrawMarker(Progress.Grave, 12.f, FLinearColor(1.f, 0.05f, 0.05f));
	}
	if (const APawn* Pawn = Player->GetPawn())
	{
		DrawMarker(Pawn->GetActorLocation(), 9.f, FLinearColor(1.f, 1.f, 1.f));
	}
	return LayerId + 2;
}

FReply SOWGGlobe::OnMouseButtonDown(const FGeometry&, const FPointerEvent& Event)
{
	return Event.GetEffectingButton() == EKeys::LeftMouseButton ? FReply::Handled().CaptureMouse(AsShared()) : FReply::Unhandled();
}

FReply SOWGGlobe::OnMouseButtonUp(const FGeometry&, const FPointerEvent&)
{
	return HasMouseCapture() ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
}

FReply SOWGGlobe::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	const FVector2D Delta = FVector2D(Event.GetCursorDelta());
	const FVector2f Size = Geometry.GetLocalSize();
	const double Width = FMath::Max(1.0, double(Size.X) * Geometry.Scale);
	View.Drag(Delta.X / Width, Delta.Y / Width);
	bChanged = true;
	return FReply::Handled();
}

FReply SOWGGlobe::OnMouseWheel(const FGeometry&, const FPointerEvent& Event)
{
	View.ZoomBy(Event.GetWheelDelta() > 0.f ? 1.25 : 0.8);
	bChanged = true;
	return FReply::Handled();
}

FReply SOWGGlobe::OnMouseButtonDoubleClick(const FGeometry&, const FPointerEvent&)
{
	LookAtPlayer();
	return FReply::Handled();
}
