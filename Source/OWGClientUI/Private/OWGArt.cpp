#include "OWGArt.h"

#include "Brushes/SlateNoResource.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "OWGLog.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"

namespace
{
	FString GetFolder()
	{
		return FPaths::ProjectContentDir() / TEXT("OWG/UI");
	}

	FSlateFontInfo MakeFont(const TCHAR* File, int32 Size)
	{
		// Je Datei nur einmal anlegen, sonst laedt Slate die Schrift fuer jeden Text neu.
		static TMap<FString, TSharedPtr<const FCompositeFont>> Fonts;
		TSharedPtr<const FCompositeFont>& Font = Fonts.FindOrAdd(File);
		if (!Font.IsValid())
		{
			Font = MakeShared<FStandaloneCompositeFont>(
				NAME_None, GetFolder() / TEXT("Fonts") / File, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
		return FSlateFontInfo(Font, float(Size));
	}
}

const FSlateBrush* OWGArt::Find(const FString& Name, float BorderX, float BorderY)
{
	static TMap<FString, TSharedPtr<FSlateBrush>> Brushes;
	if (const TSharedPtr<FSlateBrush>* Known = Brushes.Find(Name))
	{
		return Known->Get();
	}

	TSharedPtr<FSlateBrush> Brush;
	for (const TCHAR* Extension : { TEXT(".png"), TEXT(".jpg") })
	{
		const FString File = GetFolder() / Name + Extension;
		if (!IFileManager::Get().FileExists(*File))
		{
			continue;
		}
		UTexture2D* Texture = FImageUtils::ImportFileAsTexture2D(File);
		if (!Texture)
		{
			UE_LOG(LogOWG, Warning, TEXT("Bild laesst sich nicht lesen: %s"), *File);
			continue;
		}
		// Bleibt bis zum Ende des Spiels, sonst raeumt Unreal es weg.
		Texture->AddToRoot();
		Brush = MakeShared<FSlateBrush>();
		Brush->SetResourceObject(Texture);
		Brush->ImageSize = FVector2f(float(Texture->GetSizeX()), float(Texture->GetSizeY()));
		Brush->DrawAs = BorderX > 0.f ? ESlateBrushDrawType::Box : ESlateBrushDrawType::Image;
		Brush->Margin = FMargin(BorderX, BorderY);
		break;
	}
	Brushes.Add(Name, Brush);
	return Brush.Get();
}

const FSlateBrush* OWGArt::GetBrush(const FString& Name, float BorderX, float BorderY)
{
	static const FSlateNoResource Nothing;
	const FSlateBrush* Brush = Find(Name, BorderX, BorderY);
	return Brush ? Brush : &Nothing;
}

const FSlateBrush* OWGArt::FindIcon(const TCHAR* Folder, FName Name, FName Epoch)
{
	const FString General = FString(Folder) + TEXT("/") + Name.ToString();
	const FSlateBrush* Own = Epoch.IsNone() ? nullptr : Find(General + TEXT("_") + Epoch.ToString());
	return Own ? Own : Find(General);
}

FSlateFontInfo OWGArt::GetFont(int32 Size, bool bBold)
{
	return MakeFont(bBold ? TEXT("Alegreya-Bold.ttf") : TEXT("Alegreya-Regular.ttf"), Size);
}

FSlateFontInfo OWGArt::GetTitleFont(int32 Size)
{
	return MakeFont(TEXT("Cinzel-Bold.ttf"), Size);
}

const FButtonStyle& OWGArt::GetButtonStyle()
{
	static const FButtonStyle Style = []
	{
		constexpr float X = 28.f / 512.f;
		constexpr float Y = 28.f / 128.f;
		return FButtonStyle()
			.SetNormal(*GetBrush(TEXT("Button_Normal"), X, Y))
			.SetHovered(*GetBrush(TEXT("Button_Hover"), X, Y))
			.SetPressed(*GetBrush(TEXT("Button_Pressed"), X, Y))
			.SetDisabled(*GetBrush(TEXT("Button_Disabled"), X, Y))
			.SetNormalPadding(FMargin(20.f, 9.f, 20.f, 9.f))
			.SetPressedPadding(FMargin(20.f, 11.f, 20.f, 7.f));
	}();
	return Style;
}

const FButtonStyle& OWGArt::GetSlotStyle()
{
	static const FButtonStyle Style = []
	{
		constexpr float Border = 20.f / 192.f;
		return FButtonStyle()
			.SetNormal(*GetBrush(TEXT("Slot_Normal"), Border, Border))
			.SetHovered(*GetBrush(TEXT("Slot_Hover"), Border, Border))
			.SetPressed(*GetBrush(TEXT("Slot_Selected"), Border, Border))
			.SetDisabled(*GetBrush(TEXT("Slot_Missing"), Border, Border))
			.SetNormalPadding(FMargin(10.f))
			.SetPressedPadding(FMargin(10.f));
	}();
	return Style;
}

const FEditableTextBoxStyle& OWGArt::GetTextBoxStyle()
{
	static const FEditableTextBoxStyle Style = []
	{
		const FSlateBrush& Box = *GetBrush(TEXT("TextBox"), 16.f / 512.f, 16.f / 96.f);
		const FLinearColor Ink(0.04f, 0.02f, 0.01f);
		return FEditableTextBoxStyle(FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox"))
			.SetBackgroundImageNormal(Box)
			.SetBackgroundImageHovered(Box)
			.SetBackgroundImageFocused(Box)
			.SetBackgroundImageReadOnly(Box)
			.SetBackgroundColor(FLinearColor::White)
			.SetForegroundColor(Ink)
			.SetFocusedForegroundColor(Ink)
			.SetPadding(FMargin(16.f, 10.f));
	}();
	return Style;
}
