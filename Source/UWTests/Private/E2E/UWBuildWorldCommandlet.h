// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "UWBuildWorldCommandlet.generated.h"

class UWorld;

/**
 * UUWBuildWorldCommandlet — headless world-builder commandlet.
 *
 * Invocation:
 *   UnrealEditor-Cmd.exe Project.uproject -run=UWBuildWorld
 *       -E2EOut="path/to/world.uwld"
 *       -unattended -nullrhi -nosound -nopause
 *
 * Outputs (machine-parseable log lines):
 *   E2E_UWLD_SHA256=<hex32lower>
 *   E2E_UWLD_BYTES=<n>
 *
 * Returns 0 on success, non-zero on any failure.
 */
UCLASS()
class UUWBuildWorldCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UUWBuildWorldCommandlet();

	/** Entry point called by the commandlet runner. */
	virtual int32 Main(const FString& Params) override;
};

/**
 * Static helper shared between the commandlet and the automation test.
 * Spawns AUWSwitch, AUWDoor, and AUWPressurePlate at fixed transforms,
 * assigns stable PrimitiveIDs, and wires:
 *   Switch  ──► Door
 *   PressurePlate ──► Door
 *
 * @param World  Isolated world (EWorldType::Game, no NetDriver).
 * @return true if all three actors were spawned and wired successfully.
 */
bool UWBuildE2EScene(UWorld* World);

/**
 * Compute SHA-256 of Buffer using Windows BCrypt CNG.
 * Returns 64-char lowercase hex string, or empty string on failure.
 * Used by both the commandlet and the automation test.
 */
FString UWComputeSHA256HexFromBuffer(const TArray<uint8>& Buffer);
