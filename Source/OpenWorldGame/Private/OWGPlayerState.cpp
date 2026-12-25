#include "OWGPlayerState.h"

#include "Net/UnrealNetwork.h"

void AOWGPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOWGPlayerState, CharacterName);
	DOREPLIFETIME(AOWGPlayerState, CharacterId);
	DOREPLIFETIME(AOWGPlayerState, GroupId);
}
