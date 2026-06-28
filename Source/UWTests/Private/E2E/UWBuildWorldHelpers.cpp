// Copyright NALWorlds Team. All Rights Reserved.

/**
 * UWBuildWorldHelpers — free-function helpers for E2E world-artifact tests.
 *
 * Builds a deterministic E2E scene (Switch + Door + PressurePlate, wired),
 * serializes it to a .uwld binary artifact, and prints its SHA-256 + byte size
 * as machine-parseable log lines:
 *   E2E_UWLD_SHA256=<hexlower>
 *   E2E_UWLD_BYTES=<n>
 *
 * SHA-256 implementation: Windows BCrypt CNG (bcrypt.h, always available Win Vista+).
 * Bcrypt.lib is linked via UWTests.Build.cs (PublicSystemLibraries) — no #pragma here.
 *
 * Note: the former UUWBuildWorldCommandlet UCLASS was removed because -run=UWBuildWorld
 * crashed before Main() due to a pre-existing StateTreeEditorModule GEditor assertion
 * during engine startup in commandlet mode. The artifact is produced via the
 * UEWorlds.E2E.BuildWorldArtifactFile automation test instead, which runs in the
 * full editor loop where GEditor is set.
 */

#include "UWBuildWorldHelpers.h"

#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"
#include "Primitives/UWPrimitive.h"
#include "Objects/UWSwitch.h"
#include "Objects/UWDoor.h"
#include "Objects/UWPressurePlate.h"

#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// SHA-256 via Windows BCrypt CNG (available Win Vista+, no extra SDK needed)
// Bcrypt.lib is linked via UWTests.Build.cs PublicSystemLibraries — no #pragma comment needed.
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <bcrypt.h>
// NT_SUCCESS is defined in <ntstatus.h> / WDK — define it here if not already present
#ifndef NT_SUCCESS
#define NT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)
#endif
THIRD_PARTY_INCLUDES_END
#include "Windows/HideWindowsPlatformTypes.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWBuildWorldHelpers, Log, All);

// ---------------------------------------------------------------------------
//  Internal SHA-256 helper using Windows BCrypt CNG
// ---------------------------------------------------------------------------

static FString ComputeSHA256Hex(const void* Data, uint32 DataSize)
{
	BCRYPT_ALG_HANDLE hAlg = nullptr;
	BCRYPT_HASH_HANDLE hHash = nullptr;
	FString Result;

	NTSTATUS status = BCryptOpenAlgorithmProvider(
		&hAlg,
		BCRYPT_SHA256_ALGORITHM,
		nullptr,
		0);
	if (!NT_SUCCESS(status))
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("BCryptOpenAlgorithmProvider failed: 0x%08X"), (uint32)status);
		return FString();
	}

	status = BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0);
	if (!NT_SUCCESS(status))
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("BCryptCreateHash failed: 0x%08X"), (uint32)status);
		BCryptCloseAlgorithmProvider(hAlg, 0);
		return FString();
	}

	status = BCryptHashData(hHash, (PUCHAR)Data, DataSize, 0);
	if (!NT_SUCCESS(status))
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("BCryptHashData failed: 0x%08X"), (uint32)status);
		BCryptDestroyHash(hHash);
		BCryptCloseAlgorithmProvider(hAlg, 0);
		return FString();
	}

	uint8 Digest[32];
	status = BCryptFinishHash(hHash, Digest, 32, 0);
	if (!NT_SUCCESS(status))
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("BCryptFinishHash failed: 0x%08X"), (uint32)status);
		BCryptDestroyHash(hHash);
		BCryptCloseAlgorithmProvider(hAlg, 0);
		return FString();
	}

	BCryptDestroyHash(hHash);
	BCryptCloseAlgorithmProvider(hAlg, 0);

	for (int32 i = 0; i < 32; ++i)
	{
		Result += FString::Printf(TEXT("%02x"), Digest[i]);
	}
	return Result;
}

// ---------------------------------------------------------------------------
//  UWBuildE2EScene — static scene-builder (shared with automation tests)
// ---------------------------------------------------------------------------

bool UWBuildE2EScene(UWorld* World)
{
	if (!IsValid(World))
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("UWBuildE2EScene: World is null or invalid."));
		return false;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// -- Switch at (200, 0, 50) --
	AUWSwitch* SwitchActor = World->SpawnActor<AUWSwitch>(
		AUWSwitch::StaticClass(),
		FVector(200.0f, 0.0f, 50.0f),
		FRotator::ZeroRotator,
		SpawnParams);

	if (!SwitchActor)
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("UWBuildE2EScene: Failed to spawn AUWSwitch."));
		return false;
	}
	SwitchActor->PrimitiveID = FName("E2E_Switch_01");

	// -- Door at (500, 0, 50) --
	AUWDoor* DoorActor = World->SpawnActor<AUWDoor>(
		AUWDoor::StaticClass(),
		FVector(500.0f, 0.0f, 50.0f),
		FRotator::ZeroRotator,
		SpawnParams);

	if (!DoorActor)
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("UWBuildE2EScene: Failed to spawn AUWDoor."));
		return false;
	}
	DoorActor->PrimitiveID = FName("E2E_Door_01");

	// -- PressurePlate at (350, 200, 0) --
	AUWPressurePlate* PlateActor = World->SpawnActor<AUWPressurePlate>(
		AUWPressurePlate::StaticClass(),
		FVector(350.0f, 200.0f, 0.0f),
		FRotator::ZeroRotator,
		SpawnParams);

	if (!PlateActor)
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("UWBuildE2EScene: Failed to spawn AUWPressurePlate."));
		return false;
	}
	PlateActor->PrimitiveID = FName("E2E_PressurePlate_01");

	// -- Wire connections --
	// Both the Switch and the PressurePlate drive the Door (two interaction paths).
	// In NM_Standalone HasAuthority() == true, so AddConnection writes directly.
	const bool bSwitchConnected = SwitchActor->AddConnection(DoorActor);
	if (!bSwitchConnected)
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("UWBuildE2EScene: Switch->AddConnection(Door) failed."));
		return false;
	}

	const bool bPlateConnected = PlateActor->AddConnection(DoorActor);
	if (!bPlateConnected)
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("UWBuildE2EScene: PressurePlate->AddConnection(Door) failed."));
		return false;
	}

	UE_LOG(LogUWBuildWorldHelpers, Log,
		TEXT("UWBuildE2EScene: Spawned Switch[%s] Door[%s] PressurePlate[%s], 2 connections wired."),
		*SwitchActor->PrimitiveID.ToString(),
		*DoorActor->PrimitiveID.ToString(),
		*PlateActor->PrimitiveID.ToString());

	return true;
}

// ---------------------------------------------------------------------------
//  UWComputeSHA256HexFromBuffer — public helper
// ---------------------------------------------------------------------------

FString UWComputeSHA256HexFromBuffer(const TArray<uint8>& Buffer)
{
	return ComputeSHA256Hex(Buffer.GetData(), static_cast<uint32>(Buffer.Num()));
}

// ---------------------------------------------------------------------------
//  UWBuildAndSaveWorld — reusable pipeline: build → serialize → save → hash
// ---------------------------------------------------------------------------

bool UWBuildAndSaveWorld(const FString& OutPath, FString& OutSha256, int32& OutBytes)
{
	OutSha256.Empty();
	OutBytes = 0;

	// 1. Create isolated world and build scene
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!World)
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("UWBuildAndSaveWorld: Failed to create isolated UWorld."));
		return false;
	}

	if (!UWBuildE2EScene(World))
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("UWBuildAndSaveWorld: UWBuildE2EScene failed."));
		World->DestroyWorld(false);
		return false;
	}

	// 2. Serialize: WorldToDocument → DocumentToBuffer
	const FUWWorldDocument Doc = UUWWorldSerializer::WorldToDocument(World);
	World->DestroyWorld(false);

	if (Doc.Actors.Num() == 0)
	{
		UE_LOG(LogUWBuildWorldHelpers, Error,
			TEXT("UWBuildAndSaveWorld: WorldToDocument produced empty actor list."));
		return false;
	}

	TArray<uint8> Buffer;
	if (!UUWWorldSerializer::DocumentToBuffer(Doc, Buffer))
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("UWBuildAndSaveWorld: DocumentToBuffer failed."));
		return false;
	}

	if (Buffer.Num() == 0)
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("UWBuildAndSaveWorld: Buffer is empty after serialization."));
		return false;
	}

	// 3. Ensure parent directory exists and save to disk
	const FString OutDir = FPaths::GetPath(OutPath);
	if (!OutDir.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*OutDir, /*Tree=*/true);
	}

	if (!FFileHelper::SaveArrayToFile(Buffer, *OutPath))
	{
		UE_LOG(LogUWBuildWorldHelpers, Error,
			TEXT("UWBuildAndSaveWorld: Failed to save artifact to %s"), *OutPath);
		return false;
	}

	// 4. Compute SHA-256 and emit machine-parseable sentinel lines
	const FString Sha256 = ComputeSHA256Hex(Buffer.GetData(), static_cast<uint32>(Buffer.Num()));
	if (Sha256.IsEmpty())
	{
		UE_LOG(LogUWBuildWorldHelpers, Error, TEXT("UWBuildAndSaveWorld: SHA-256 computation failed."));
		return false;
	}

	OutSha256 = Sha256;
	OutBytes  = Buffer.Num();

	UE_LOG(LogUWBuildWorldHelpers, Log, TEXT("E2E_UWLD_SHA256=%s"), *OutSha256);
	UE_LOG(LogUWBuildWorldHelpers, Log, TEXT("E2E_UWLD_BYTES=%d"), OutBytes);
	UE_LOG(LogUWBuildWorldHelpers, Log,
		TEXT("UWBuildAndSaveWorld: SUCCESS — %s (%d bytes, sha256=%s)"),
		*OutPath, OutBytes, *OutSha256);

	return true;
}
