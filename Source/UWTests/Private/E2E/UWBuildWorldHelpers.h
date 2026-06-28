// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UWorld;

/**
 * Static helper shared between automation tests and any future driver.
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
 * Used by automation tests and any downstream driver.
 */
FString UWComputeSHA256HexFromBuffer(const TArray<uint8>& Buffer);

/**
 * Build the canonical E2E scene, serialize to binary, save to OutPath, and
 * compute SHA-256. Consolidates logic shared by the artifact test and any
 * future driver (replaces the former commandlet Main() body).
 *
 * Outputs machine-parseable sentinel lines to the log:
 *   E2E_UWLD_SHA256=<hexlower>
 *   E2E_UWLD_BYTES=<n>
 *
 * @param OutPath    Absolute file path to write (parent directories created automatically).
 * @param OutSha256  Receives the 64-char lowercase hex SHA-256, or empty string on failure.
 * @param OutBytes   Receives byte count of the written artifact.
 * @return true on full success (scene built, serialized, saved, hash computed).
 */
bool UWBuildAndSaveWorld(const FString& OutPath, FString& OutSha256, int32& OutBytes);
