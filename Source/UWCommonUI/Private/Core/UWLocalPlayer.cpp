// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWLocalPlayer.h"
#include "Core/UWPlayerController.h"
#include "Character/UWCharacter.h"
#include "UWCommonUI.h"

UUWLocalPlayer::UUWLocalPlayer()
{
}

AUWPlayerController* UUWLocalPlayer::GetUWPlayerController() const
{
	return Cast<AUWPlayerController>(GetPlayerController(GetWorld()));
}

AUWCharacter* UUWLocalPlayer::GetUWCharacter() const
{
	if (AUWPlayerController* PC = GetUWPlayerController())
	{
		return PC->GetUWCharacter();
	}
	return nullptr;
}
