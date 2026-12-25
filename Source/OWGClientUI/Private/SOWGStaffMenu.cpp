#include "SOWGStaffMenu.h"

#include "OWGPlayerController.h"
#include "OWGSlateHelpers.h"
#include "OWGStaff.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SScrollBox.h"

using namespace OWGSlate;

namespace
{
	template <typename... ArgTypes>
	void AddButton(const TSharedRef<SHorizontalBox>& Line, const FString& Text, FReply (SOWGStaffMenu::*Action)(ArgTypes...), SOWGStaffMenu* Menu, ArgTypes... Args)
	{
		Line->AddSlot().AutoWidth().Padding(3.f)
			[
				SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(Menu, Action, Args...)
				[
					MakeText(Text, 13)
				]
			];
	}

	FString DescribeUntil(int64 Until)
	{
		return Until < 0 ? FString(TEXT("dauerhaft")) : TEXT("bis ") + OWGStaff::FormatTime(Until);
	}

	TSharedRef<SWidget> MakeStaffList(const TSharedRef<SVerticalBox>& List)
	{
		return SNew(SScrollBox) + SScrollBox::Slot()[List];
	}
}

void SOWGStaffMenu::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	OnClose = InArgs._OnClose;
	View = InArgs._View;

	const TSharedRef<SVerticalBox> Right = SNew(SVerticalBox);
	AddRow(Right, SAssignNew(ActionBox, SBox).WidthOverride(700.f).HeightOverride(300.f));
	AddRow(Right, MakeText(TEXT("Grund (sieht der Spieler)"), 14), 2.f);
	AddRow(Right, SAssignNew(Reason, SEditableTextBox).Style(&OWGArt::GetTextBoxStyle()).Font(OWGArt::GetFont(15)), 2.f);
	AddRow(Right, MakeText(TEXT("Dauer in Stunden, für Auszeit und Stumm"), 14), 2.f);
	const TSharedRef<SHorizontalBox> Hours = SNew(SHorizontalBox);
	Hours->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(110.f)
			[
				SAssignNew(Duration, SEditableTextBox).Style(&OWGArt::GetTextBoxStyle()).Font(OWGArt::GetFont(15)).Text(FText::FromString(TEXT("24")))
			]
		];
	AddButton(Hours, TEXT("1 Std."), &SOWGStaffMenu::SetHours, this, 1);
	AddButton(Hours, TEXT("1 Tag"), &SOWGStaffMenu::SetHours, this, 24);
	AddButton(Hours, TEXT("3 Tage"), &SOWGStaffMenu::SetHours, this, 3 * 24);
	AddButton(Hours, TEXT("7 Tage"), &SOWGStaffMenu::SetHours, this, 7 * 24);
	AddButton(Hours, TEXT("30 Tage"), &SOWGStaffMenu::SetHours, this, 30 * 24);
	AddRow(Right, Hours, 2.f);
	AddRow(Right, MakeText(TEXT("Nachricht an alle (leer = entfernen)"), 14), 2.f);
	const TSharedRef<SHorizontalBox> Announcement = SNew(SHorizontalBox);
	Announcement->AddSlot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SAssignNew(Message, SEditableTextBox).Style(&OWGArt::GetTextBoxStyle()).Font(OWGArt::GetFont(15))
		];
	AddButton(Announcement, TEXT("Senden"), &SOWGStaffMenu::SendAnnouncement, this);
	AddRow(Right, Announcement, 2.f);

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(FString::Printf(TEXT("Moderation (%s)"), Player.IsValid() ? OWGStaff::GetRoleName(Player->StaffRole) : TEXT("")), 24));
	AddRow(Box, MakeLiveText(InArgs._Notice, 15), 0.f);
	AddRow(Box, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SAssignNew(ListBox, SBox).WidthOverride(430.f).HeightOverride(540.f)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(16.f, 0.f, 0.f, 0.f))
		[
			Right
		]);
	AddRow(Box, MakeText(TEXT("Protokoll"), 18), 2.f);
	AddRow(Box, SAssignNew(LogBox, SBox).WidthOverride(1150.f).HeightOverride(150.f), 2.f);
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGStaffMenu::Close)[MakeText(TEXT("Zurück"), 16)]);
	ChildSlot[MakeWindow(Box)];

	SetView(View);
}

void SOWGStaffMenu::SetView(const FOWGStaffView& NewView)
{
	View = NewView;
	ShowList();
	ShowActions();
	ShowLog();
}

void SOWGStaffMenu::ShowList()
{
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	for (const FOWGStaffEntry& Entry : View.Entries)
	{
		FString Text = Entry.Name;
		if (Entry.Role != EOWGStaffRole::None)
		{
			Text += FString::Printf(TEXT("  [%s]"), OWGStaff::GetRoleName(Entry.Role));
		}
		Text += Entry.bOnline ? TEXT("  online") : TEXT("");
		Text += Entry.BannedUntil != 0 ? TEXT("  gesperrt") : TEXT("");
		Text += Entry.MutedUntil != 0 ? TEXT("  stumm") : TEXT("");
		AddRow(List, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).OnClicked(this, &SOWGStaffMenu::Select, Entry.Name)[MakeText(Text, 14)], 1.f);
	}
	ListBox->SetContent(MakeStaffList(List));
}

void SOWGStaffMenu::ShowActions()
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	const FOWGStaffEntry* Entry = FindSelected();
	if (!Entry || !Player.IsValid())
	{
		AddRow(Box, MakeText(TEXT("Links einen Spieler wählen."), 16));
		ActionBox->SetContent(Box);
		return;
	}

	AddRow(Box, MakeText(Entry->Name, 22), 2.f);
	AddRow(Box, MakeText(FString::Printf(TEXT("%s, %s, Verwarnungen: %d"), OWGStaff::GetRoleName(Entry->Role),
		Entry->bOnline ? TEXT("online") : TEXT("offline"), Entry->Warnings), 14), 2.f);
	if (Entry->BannedUntil != 0)
	{
		AddRow(Box, MakeText(TEXT("Gesperrt ") + DescribeUntil(Entry->BannedUntil), 14), 2.f);
	}
	if (Entry->MutedUntil != 0)
	{
		AddRow(Box, MakeText(TEXT("Stumm ") + DescribeUntil(Entry->MutedUntil), 14), 2.f);
	}

	const EOWGStaffRole Own = Player->StaffRole;
	const int32 ModMaxMinutes = FMath::RoundToInt32(OWGSettings::Get(TEXT("ModMaxTimeoutHours")) * 60.f);
	if (!OWGStaff::CanPunish(Own, Entry->Role, EOWGPenalty::Warning, 0, ModMaxMinutes))
	{
		AddRow(Box, MakeText(TEXT("Dieser Spieler hat gleich viele oder mehr Rechte als du."), 14));
		ActionBox->SetContent(Box);
		return;
	}

	const TSharedRef<SHorizontalBox> Penalties = SNew(SHorizontalBox);
	AddButton(Penalties, TEXT("Verwarnen"), &SOWGStaffMenu::Punish, this, EOWGPenalty::Warning, true);
	AddButton(Penalties, TEXT("Stumm"), &SOWGStaffMenu::Punish, this, EOWGPenalty::Mute, false);
	AddButton(Penalties, TEXT("Rauswerfen"), &SOWGStaffMenu::Punish, this, EOWGPenalty::Kick, true);
	AddButton(Penalties, TEXT("Auszeit"), &SOWGStaffMenu::Punish, this, EOWGPenalty::Ban, false);
	if (OWGStaff::CanPunish(Own, Entry->Role, EOWGPenalty::Ban, 0, ModMaxMinutes))
	{
		AddButton(Penalties, TEXT("Dauerhaft sperren"), &SOWGStaffMenu::Punish, this, EOWGPenalty::Ban, true);
	}
	else
	{
		AddRow(Box, MakeText(FString::Printf(TEXT("Als Mod höchstens %d Stunden."), ModMaxMinutes / 60), 13), 2.f);
	}
	AddRow(Box, Penalties, 2.f);

	const TSharedRef<SHorizontalBox> Others = SNew(SHorizontalBox);
	if (Entry->BannedUntil != 0 && OWGStaff::CanLift(Own, Entry->Role, EOWGPenalty::Ban))
	{
		AddButton(Others, TEXT("Sperre aufheben"), &SOWGStaffMenu::Lift, this, EOWGPenalty::Ban);
	}
	if (Entry->MutedUntil != 0 && OWGStaff::CanLift(Own, Entry->Role, EOWGPenalty::Mute))
	{
		AddButton(Others, TEXT("Darf wieder schreiben"), &SOWGStaffMenu::Lift, this, EOWGPenalty::Mute);
	}
	for (const EOWGStaffRole Role : { EOWGStaffRole::None, EOWGStaffRole::Moderator, EOWGStaffRole::Admin })
	{
		if (Role != Entry->Role && OWGStaff::CanSetRole(Own, Entry->Role, Role))
		{
			AddButton(Others, Role == EOWGStaffRole::None ? FString(TEXT("Rolle entziehen")) : FString::Printf(TEXT("Zum %s machen"), OWGStaff::GetRoleName(Role)),
				&SOWGStaffMenu::SetRole, this, Role);
		}
	}
	AddRow(Box, Others, 2.f);
	ActionBox->SetContent(Box);
}

void SOWGStaffMenu::ShowLog()
{
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	for (const FString& Line : View.Log)
	{
		AddRow(List, MakeText(Line, 12), 1.f);
	}
	LogBox->SetContent(MakeStaffList(List));
}

const FOWGStaffEntry* SOWGStaffMenu::FindSelected() const
{
	return View.Entries.FindByPredicate([this](const FOWGStaffEntry& Entry) { return Entry.Name == Selected; });
}

FReply SOWGStaffMenu::Select(FString Name)
{
	Selected = Name;
	ShowActions();
	return FReply::Handled();
}

FReply SOWGStaffMenu::SetHours(int32 Hours)
{
	Duration->SetText(FText::FromString(FString::Printf(TEXT("%d"), Hours)));
	return FReply::Handled();
}

int32 SOWGStaffMenu::GetMinutes() const
{
	const FString Text = Duration->GetText().ToString().Replace(TEXT(","), TEXT("."));
	// 0 hiesse dauerhaft. Eine leere oder falsche Eingabe wird deshalb -1, das lehnt der Server ab.
	const int32 Minutes = FMath::RoundToInt32(FMath::Clamp(FCString::Atof(*Text), 0.f, 1000000.f) * 60.f);
	return Minutes > 0 ? Minutes : -1;
}

FReply SOWGStaffMenu::Punish(EOWGPenalty Kind, bool bPermanent)
{
	if (Player.IsValid() && FindSelected())
	{
		Player->ServerPunish(Selected, Kind, bPermanent ? 0 : GetMinutes(), Reason->GetText().ToString());
	}
	return FReply::Handled();
}

FReply SOWGStaffMenu::Lift(EOWGPenalty Kind)
{
	if (Player.IsValid())
	{
		Player->ServerLiftPenalty(Selected, Kind);
	}
	return FReply::Handled();
}

FReply SOWGStaffMenu::SetRole(EOWGStaffRole Role)
{
	if (Player.IsValid())
	{
		Player->ServerSetStaffRole(Selected, Role);
	}
	return FReply::Handled();
}

FReply SOWGStaffMenu::SendAnnouncement()
{
	if (Player.IsValid())
	{
		Player->ServerSetMessage(Message->GetText().ToString());
	}
	return FReply::Handled();
}

FReply SOWGStaffMenu::Close()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}
