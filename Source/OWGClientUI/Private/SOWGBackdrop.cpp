#include "SOWGBackdrop.h"

#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "OWGArt.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"

namespace
{
	const TCHAR* const Scenes[] = { TEXT("Norse"), TEXT("Medieval"), TEXT("Roman") };
	constexpr double SceneSeconds = 22.0;
	constexpr double FadeSeconds = 2.5;

	/** Fester Zufallswert von 0 bis 1 je Funke */
	double Scatter(int32 Index, int32 Salt)
	{
		return FMath::Frac(FMath::Sin(Index * 12.9898 + Salt * 78.233) * 43758.5453);
	}

	void DrawImage(FSlateWindowElementList& OutElements, int32 LayerId, const FGeometry& Geometry, const FSlateBrush* Brush,
		const FVector2f& Offset, const FVector2f& Size, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(OutElements, LayerId, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Offset)), Brush, ESlateDrawEffect::None, Color);
	}
}

void SOWGBackdrop::Construct(const FArguments&)
{
	// Steht nie still, also jedes Bild neu zeichnen.
	ForceVolatile(true);
}

void SOWGBackdrop::SetEpoch(FName InEpoch)
{
	if (InEpoch != Epoch)
	{
		PreviousEpoch = Epoch;
		Epoch = InEpoch;
		ChangeTime = FPlatformTime::Seconds();
	}
}

FVector2D SOWGBackdrop::ComputeDesiredSize(float) const
{
	return FVector2D(1.0, 1.0);
}

int32 SOWGBackdrop::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& OutElements,
	int32 LayerId, const FWidgetStyle&, bool) const
{
	const double Time = FPlatformTime::Seconds();
	const FVector2f Size = Geometry.GetLocalSize();
	if (Size.X < 1.f || Size.Y < 1.f)
	{
		return LayerId;
	}
	DrawImage(OutElements, LayerId++, Geometry, FCoreStyle::Get().GetBrush("WhiteBrush"), FVector2f(0.f, 0.f), Size, FLinearColor(0.005f, 0.006f, 0.01f));

	// -1 bis 1, je nachdem wo die Maus steht
	const FVector2f Cursor = Geometry.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos());
	const FVector2f Look(FMath::Clamp(Cursor.X / Size.X * 2.f - 1.f, -1.f, 1.f), FMath::Clamp(Cursor.Y / Size.Y * 2.f - 1.f, -1.f, 1.f));

	auto GetScene = [](FName Wanted, int64 Step) { return Wanted.IsNone() ? FName(Scenes[Step % UE_ARRAY_COUNT(Scenes)]) : Wanted; };
	const int64 Step = int64(Time / SceneSeconds);
	const double InStep = Time - Step * SceneSeconds;
	FName Current = GetScene(Epoch, Step);
	FName Before = Current;
	float Fade = 1.f;
	if (Time - ChangeTime < FadeSeconds)
	{
		Before = GetScene(PreviousEpoch, Step);
		Fade = float((Time - ChangeTime) / FadeSeconds);
	}
	else if (Epoch.IsNone() && InStep < FadeSeconds)
	{
		Before = GetScene(Epoch, Step + UE_ARRAY_COUNT(Scenes) - 1);
		Fade = float(InStep / FadeSeconds);
	}
	if (Before != Current)
	{
		LayerId = PaintScene(Before, 1.f, Time, Look, Geometry, OutElements, LayerId);
	}
	LayerId = PaintScene(Current, Before == Current ? 1.f : FMath::SmoothStep(0.f, 1.f, Fade), Time, Look, Geometry, OutElements, LayerId);
	DrawImage(OutElements, LayerId++, Geometry, OWGArt::GetBrush(TEXT("Vignette")), FVector2f(0.f, 0.f), Size, FLinearColor::White);
	return LayerId;
}

int32 SOWGBackdrop::PaintScene(FName Scene, float Opacity, double Time, const FVector2f& Look, const FGeometry& Geometry,
	FSlateWindowElementList& OutElements, int32 LayerId) const
{
	constexpr float Overlap = 1.1f; // Die Bilder sind groesser als der Schirm, damit am Rand nie eine Luecke entsteht.
	constexpr float ImageAspect = 16.f / 9.f;
	const FVector2f Size = Geometry.GetLocalSize();
	const float Height = FMath::Max(Size.Y, Size.X / ImageAspect) * Overlap;
	const FVector2f ImageSize(Height * ImageAspect, Height);
	const FVector2f Spare((ImageSize.X - Size.X) * 0.5f, (ImageSize.Y - Size.Y) * 0.5f);
	const float Drift = float(FMath::Sin(Time * 0.09));
	const FLinearColor Tint(1.f, 1.f, 1.f, Opacity);
	const bool bCold = Scene == TEXT("Norse");
	const FString Name = Scene.ToString();

	auto DrawFog = [&](float Top, float Tall, double Speed, float Strength)
	{
		const float Width = Tall * 4.f;
		const float Shift = float(FMath::Fmod(Time * Speed, double(Width)));
		const FLinearColor Color = bCold ? FLinearColor(0.5f, 0.75f, 0.8f, Strength * Opacity)
			: Scene == TEXT("Roman") ? FLinearColor(0.9f, 0.5f, 0.3f, Strength * Opacity) : FLinearColor(0.45f, 0.5f, 0.68f, Strength * Opacity);
		for (float X = Shift - Width; X < Size.X; X += Width)
		{
			DrawImage(OutElements, LayerId, Geometry, OWGArt::GetBrush(TEXT("Fog")), FVector2f(X, Size.Y * Top), FVector2f(Width, Tall), Color);
		}
		++LayerId;
	};

	if (const FSlateBrush* Whole = OWGArt::Find(TEXT("Epoch_") + Name))
	{
		const FVector2f Offset(-Spare.X * (1.f + 0.5f * Look.X + 0.4f * Drift), -Spare.Y * (1.f + 0.5f * Look.Y));
		DrawImage(OutElements, LayerId++, Geometry, Whole, Offset, ImageSize, Tint);
		DrawFog(0.68f, Size.Y * 0.3f, 14.0, 0.16f);
	}
	else
	{
		for (int32 Layer = 0; Layer < 3; ++Layer)
		{
			// Vorn bewegt sich mehr als hinten, dadurch wirkt das Bild raeumlich.
			const float Depth = 0.18f + Layer * 0.36f;
			const FVector2f Offset(-Spare.X * (1.f + Depth * (0.6f * Look.X + 0.35f * Drift)), -Spare.Y * (1.f + Depth * 0.6f * Look.Y));
			const FSlateBrush* Brush = OWGArt::Find(FString::Printf(TEXT("Layer_%s_%d"), *Name, Layer));
			if (Brush)
			{
				DrawImage(OutElements, LayerId++, Geometry, Brush, Offset, ImageSize, Tint);
			}
			if (Layer < 2)
			{
				DrawFog(0.56f + Layer * 0.14f, Size.Y * 0.28f, 11.0 + Layer * 13.0, 0.14f + Layer * 0.06f);
			}
		}
	}

	// Funken steigen auf, Schnee faellt
	const FSlateBrush* Spark = OWGArt::GetBrush(TEXT("Spark"));
	const int32 Count = bCold ? 110 : 45;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const double Speed = bCold ? 0.035 + 0.05 * Scatter(Index, 1) : 0.03 + 0.06 * Scatter(Index, 1);
		const double Progress = FMath::Frac(Time * Speed + Scatter(Index, 2));
		const double Sway = FMath::Sin(Time * (0.4 + Scatter(Index, 3)) + Index) * 0.018;
		const float X = float(FMath::Frac(Scatter(Index, 4) + Sway + (bCold ? Progress * 0.12 : 0.0))) * Size.X;
		const float Y = float(bCold ? Progress * 1.1 - 0.05 : 1.05 - Progress * 0.75) * Size.Y;
		const float Glow = bCold ? 0.55f : float(FMath::Sin(Progress * 3.14159) * (0.55 + 0.45 * FMath::Sin(Time * 6.0 + Index * 2.0)));
		const float Diameter = (bCold ? 7.f : 9.f) + 10.f * float(Scatter(Index, 5));
		const FLinearColor Color = bCold ? FLinearColor(0.85f, 0.95f, 1.f, Glow * Opacity) : FLinearColor(1.f, 0.42f, 0.08f, FMath::Max(0.f, Glow) * Opacity);
		DrawImage(OutElements, LayerId, Geometry, Spark, FVector2f(X, Y), FVector2f(Diameter, Diameter), Color);
	}
	return LayerId + 1;
}
