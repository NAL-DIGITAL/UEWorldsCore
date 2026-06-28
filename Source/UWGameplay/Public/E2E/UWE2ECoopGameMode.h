// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "UWE2ECoopGameMode.generated.h"

/**
 * AUWE2ECoopGameMode — Minimal GameMode for headless E2E co-op socket tests.
 *
 * Purpose:
 *   The default GlobalDefaultGameMode (AUWGameModeBase) spawns AUWCharacter,
 *   which requires ALS skeletal mesh + AnimBP. In headless -nullrhi -game mode
 *   the ALS camera-effects component crashes on a null skeletal mesh deref
 *   (UAlsxtCharacterCameraEffectsComponent::CameraEffectsTrace at line 419).
 *
 *   This GameMode avoids that crash by using ADefaultPawn (engine built-in,
 *   no skeletal mesh, no ALS, no camera-effects). The E2E harness only needs
 *   the client to be alive long enough to receive the replicated AUWDoor state
 *   — no character visuals or animations are required.
 *
 * Wiring:
 *   The host harness passes this GameMode via the listen URL:
 *     ?game=/Script/UWGameplay.UWE2ECoopGameMode
 *   Because the server specifies the GameMode in the URL, connecting clients
 *   inherit it automatically — no client-side flag needed.
 *
 * Design:
 *   - DefaultPawnClass      = ADefaultPawn   (engine built-in, trivial pawn)
 *   - PlayerControllerClass = APlayerController (engine default)
 *   - GameStateClass        = AGameStateBase (engine default)
 *   - PlayerStateClass      = APlayerState   (engine default)
 *   Nothing that references ALS, AUWCharacter, or any NAL-specific class.
 */
UCLASS()
class UWGAMEPLAY_API AUWE2ECoopGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AUWE2ECoopGameMode();
};
