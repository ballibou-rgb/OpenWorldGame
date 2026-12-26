#include "SOWGItemSlot.h"

#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "OWGArt.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"

TSharedPtr<SWidget> FOWGItemDrag::GetDefaultDecorator() const
{
	constexpr float Size = 56.f;
	return SNew(SBox).WidthOverride(Size).HeightOverride(Size)
		[
			SNew(SImage).Image(Icon ? Icon : &OWGArt::GetSlotStyle().Normal)
		];
}

void FOWGItemDrag::OnDrop(bool bDropWasHandled, const FPointerEvent& MouseEvent)
{
	FDragDropOperation::OnDrop(bDropWasHandled, MouseEvent);
	if (!bDropWasHandled && OnLost)
	{
		OnLost();
	}
}

void SOWGItemSlot::Construct(const FArguments& InArgs)
{
	OnPressed = InArgs._OnPressed;
	OnDragged = InArgs._OnDragged;
	OnDropped = InArgs._OnDropped;
	const TFunction<const FSlateBrush*()> Icon = InArgs._Icon;
	const TFunction<FLinearColor()> FrameColor = InArgs._FrameColor;
	const TFunction<FLinearColor()> IconColor = InArgs._IconColor;
	const TFunction<FText()> Tip = InArgs._Tip;

	SetToolTipText(TAttribute<FText>::CreateLambda([Tip] { return Tip ? Tip() : FText::GetEmpty(); }));
	ChildSlot
	[
		SNew(SBox).WidthOverride(InArgs._Size).HeightOverride(InArgs._Size)
		[
			SNew(SBorder)
			.BorderImage_Lambda([this] { return bDropHere || IsHovered() ? &OWGArt::GetSlotStyle().Hovered : &OWGArt::GetSlotStyle().Normal; })
			.BorderBackgroundColor_Lambda([FrameColor] { return FSlateColor(FrameColor ? FrameColor() : FLinearColor::White); })
			.Padding(FMargin(InArgs._Size * 0.12f))
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SImage)
					.Image_Lambda([Icon]
					{
						// Ein leerer Pinsel statt keiner: Sonst zeichnet Slate ein weisses Feld.
						const FSlateBrush* Picture = Icon ? Icon() : nullptr;
						return Picture ? Picture : FCoreStyle::Get().GetBrush("NoBrush");
					})
					.ColorAndOpacity_Lambda([IconColor] { return FSlateColor(IconColor ? IconColor() : FLinearColor::White); })
				]
				+ SOverlay::Slot()
				[
					InArgs._Overlay ? InArgs._Overlay.ToSharedRef() : SNullWidget::NullWidget
				]
			]
		]
	];
}

FReply SOWGItemSlot::OnMouseButtonDown(const FGeometry&, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		// Erst beim Bewegen wird daraus ein Ziehen, sonst ist es ein Klick.
		return FReply::Handled().DetectDrag(AsShared(), EKeys::LeftMouseButton);
	}
	return Event.GetEffectingButton() == EKeys::RightMouseButton ? FReply::Handled() : FReply::Unhandled();
}

FReply SOWGItemSlot::OnMouseButtonUp(const FGeometry&, const FPointerEvent& Event)
{
	const bool bRight = Event.GetEffectingButton() == EKeys::RightMouseButton;
	if (!OnPressed || (!bRight && Event.GetEffectingButton() != EKeys::LeftMouseButton))
	{
		return FReply::Unhandled();
	}
	OnPressed(bRight);
	return FReply::Handled();
}

FReply SOWGItemSlot::OnDragDetected(const FGeometry&, const FPointerEvent&)
{
	const TSharedPtr<FOWGItemDrag> Drag = OnDragged ? OnDragged() : nullptr;
	return Drag ? FReply::Handled().BeginDragDrop(Drag.ToSharedRef()) : FReply::Unhandled();
}

void SOWGItemSlot::OnDragEnter(const FGeometry&, const FDragDropEvent& Event)
{
	bDropHere = Event.GetOperationAs<FOWGItemDrag>().IsValid();
}

void SOWGItemSlot::OnDragLeave(const FDragDropEvent&)
{
	bDropHere = false;
}

FReply SOWGItemSlot::OnDrop(const FGeometry&, const FDragDropEvent& Event)
{
	bDropHere = false;
	const TSharedPtr<FOWGItemDrag> Drag = Event.GetOperationAs<FOWGItemDrag>();
	return Drag && OnDropped && OnDropped(*Drag) ? FReply::Handled() : FReply::Unhandled();
}
