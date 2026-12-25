#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.h"
#include "Widgets/SCompoundWidget.h"

class AOWGPlayerController;
class SBox;
class SEditableTextBox;
class SHorizontalBox;

/** Verwaltung fuer Mods, Admins, Inhaber und Betreiber. Ob etwas erlaubt ist, entscheidet immer der Server. */
class SOWGStaffMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGStaffMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_ARGUMENT(FOWGStaffView, View)
		SLATE_ARGUMENT(TFunction<FText()>, Notice)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	/** Neuer Stand vom Server. Auswahl und Eingaben bleiben. */
	void SetView(const FOWGStaffView& NewView);

private:
	void ShowList();
	void ShowActions();
	void ShowLog();
	const FOWGStaffEntry* FindSelected() const;
	FReply Select(FString Name);
	FReply SetHours(int32 Hours);
	/** bPermanent: Dauer nicht beachten */
	FReply Punish(EOWGPenalty Kind, bool bPermanent);
	FReply Lift(EOWGPenalty Kind);
	FReply SetRole(EOWGStaffRole Role);
	FReply SendAnnouncement();
	FReply Close();
	int32 GetMinutes() const;

	TWeakObjectPtr<AOWGPlayerController> Player;
	FSimpleDelegate OnClose;
	FOWGStaffView View;
	FString Selected;
	TSharedPtr<SBox> ListBox;
	TSharedPtr<SBox> ActionBox;
	TSharedPtr<SBox> LogBox;
	TSharedPtr<SEditableTextBox> Reason;
	TSharedPtr<SEditableTextBox> Duration;
	TSharedPtr<SEditableTextBox> Message;
};
