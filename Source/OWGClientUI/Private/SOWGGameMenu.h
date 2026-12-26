#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.h"
#include "Widgets/SCompoundWidget.h"

class AOWGPlayerController;
class AOWGPlayerState;
class SEditableTextBox;
class SVerticalBox;

/** Aufgaben, Mitspieler, Gruppe und Diplomatie (J) */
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
	void AddQuests(const TSharedRef<SVerticalBox>& Box);
	void AddProfessions(const TSharedRef<SVerticalBox>& Box);
	void AddSkills(const TSharedRef<SVerticalBox>& Box);
	void AddPlayers(const TSharedRef<SVerticalBox>& Box);
	void AddGroups(const TSharedRef<SVerticalBox>& Box);
	void AddDiplomacy(const TSharedRef<SVerticalBox>& Box);

	FReply Close();
	FReply ChooseProfession(FName Profession);
	FReply Give(TWeakObjectPtr<AOWGPlayerState> Target);
	FReply Trade(TWeakObjectPtr<AOWGPlayerState> Target);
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
