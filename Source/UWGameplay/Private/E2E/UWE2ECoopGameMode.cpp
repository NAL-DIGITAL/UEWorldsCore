// Copyright NALWorlds Team. All Rights Reserved.

#include "E2E/UWE2ECoopGameMode.h"

#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"

AUWE2ECoopGameMode::AUWE2ECoopGameMode()
{
	// Use the engine's trivial pawn — no skeletal mesh, no ALS, no camera effects.
	// ADefaultPawn has a simple sphere collision component and a floating movement
	// component. In -nullrhi -game mode there is nothing to render so no crash occurs.
	DefaultPawnClass      = ADefaultPawn::StaticClass();

	// Engine defaults for everything else — avoid any NAL-specific class that
	// could pull in AUWCharacter, ALS, or AUWGameStateBase.
	PlayerControllerClass = APlayerController::StaticClass();
	GameStateClass        = AGameStateBase::StaticClass();
	PlayerStateClass      = APlayerState::StaticClass();
}
