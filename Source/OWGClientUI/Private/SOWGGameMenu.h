#pragma once

#include "CoreMinimal.h"
#include "OWGDataRows.h"
#include "OWGTypes.h"
#include "Widgets/SCompoundWidget.h"

class AOWGPlayerController;
class AOWGPlayerState;
class SEditableTextBox;
class SVerticalBox;

/** Menue im Spiel (Tab): Handwerk, Bauen, Aufgaben, Mitspieler, Gruppe und Diplomatie */
class SOWGGameMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGGameMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_ATTRIBUTE(FText, Notice)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	void AddRecipes(const TSharedRef<SVerticalBox>& Box);
	void AddBuildables(const TSharedRef<SVerticalBox>& Box);
	void AddEquipment(const TSharedRef<SVerticalBox>& Box);
	void AddQuests(const TSharedRef<SVerticalBox>& Box);
	void AddPlayers(const TSharedRef<SVerticalBox>& Box);
	void AddGroups(const TSharedRef<SVerticalBox>& Box);
	void AddDiplomacy(const TSharedRef<SVerticalBox>& Box);

	FReply Close();
	FReply Craft(FName Recipe);
	FReply Unequip(EOWGEquipSlot Slot);
	FReply Build(FName Buildable);
	FReply Give(TWeakObjectPtr<AOWGPlayerState> Target);
	FReply Teach(TWeakObjectPtr<AOWGPlayerState> Target);
	FReply Invite(TWeakObjectPtr<AOWGPlayerState> Target);
	FReply CreateGroup();
	FReply AcceptInvite();
	FReply LeaveGroup();
	FReply Propose(FGuid Party, EOWGRelation Relation);

	TWeakObjectPtr<AOWGPlayerController> Player;
	FSimpleDelegate OnClose;
	TSharedPtr<SEditableTextBox> GroupName;
};
