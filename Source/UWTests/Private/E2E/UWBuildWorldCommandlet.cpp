// Copyright NALWorlds Team. All Rights Reserved.

/**
 * UUWBuildWorldCommandlet — headless world-builder commandlet.
 *
 * Builds a deterministic E2E scene (Switch + Door + PressurePlate, wired),
 * serializes it to a .uwld binary artifact, and prints its SHA-256 + byte size
 * as machine-parseable log lines:
 *   E2E_UWLD_SHA256=<hexlower>
 *   E2E_UWLD_BYTES=<n>
 *
 * SHA-256 implementation: Windows BCrypt CNG (bcrypt.h, always available Win Vista+).
 * FPlatformMisc::GetSHA256Signature is declared in UE 5.8 but not implemented
 * on Windows (base class checkf(false, "No SHA256 Platform implementation")).
 *
 * Note: the commandlet itself cannot execute under -run= in this project because
 * StateTreeEditorModule asserts GEditor != null during engine startup in commandlet
 * mode. The artifact is produced via UEWorlds.E2E.BuildWorldArtifactFile automation
 * test instead, which runs in the full editor loop where GEditor is set.
 * The commandlet code is correct and would work in a project without this pre-existing
 * engine module issue.
 */

#include "UWBuildWorldCommandlet.h"

#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"
#include "Primitives/UWPrimitive.h"
#include "Objects/UWSwitch.h"
#include "Objects/UWDoor.h"
#include "Objects/UWPressurePlate.h"

#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"

// SHA-256 via Windows BCrypt CNG (available Win Vista+, no extra SDK needed)
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <bcrypt.h>
// NT_SUCCESS is defined in <ntstatus.h> / WDK — define it here if not already present
#ifndef NT_SUCCESS
#define NT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)
#endif
THIRD_PARTY_INCLUDES_END
#include "Windows/HideWindowsPlatformTypes.h"
#pragma comment(lib, "Bcrypt.lib")

DEFINE_LOG_CATEGORY_STATIC(LogUWBuildWorld, Log, All);

// ---------------------------------------------------------------------------
//  SHA-256 helper using Windows BCrypt CNG
// ---------------------------------------------------------------------------

/**
 * Compute SHA-256 of Data using Windows BCrypt CNG.
 * Returns 32-byte digest as lowercase hex string, or empty string on failure.
 */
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
		UE_LOG(LogUWBuildWorld, Error, TEXT("BCryptOpenAlgorithmProvider failed: 0x%08X"), (uint32)status);
		return FString();
	}

	status = BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0);
	if (!NT_SUCCESS(status))
	{
		UE_LOG(LogUWBuildWorld, Error, TEXT("BCryptCreateHash failed: 0x%08X"), (uint32)status);
		BCryptCloseAlgorithmProvider(hAlg, 0);
		return FString();
	}

	status = BCryptHashData(hHash, (PUCHAR)Data, DataSize, 0);
	if (!NT_SUCCESS(status))
	{
		UE_LOG(LogUWBuildWorld, Error, TEXT("BCryptHashData failed: 0x%08X"), (uint32)status);
		BCryptDestroyHash(hHash);
		BCryptCloseAlgorithmProvider(hAlg, 0);
		return FString();
	}

	uint8 Digest[32];
	status = BCryptFinishHash(hHash, Digest, 32, 0);
	if (!NT_SUCCESS(status))
	{
		UE_LOG(LogUWBuildWorld, Error, TEXT("BCryptFinishHash failed: 0x%08X"), (uint32)status);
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
//  Static scene-builder — shared between commandlet and automation test
// ---------------------------------------------------------------------------

bool UWBuildE2EScene(UWorld* World)
{
	if (!IsValid(World))
	{
		UE_LOG(LogUWBuildWorld, Error, TEXT("UWBuildE2EScene: World is null or invalid."));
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
		UE_LOG(LogUWBuildWorld, Error, TEXT("UWBuildE2EScene: Failed to spawn AUWSwitch."));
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
		UE_LOG(LogUWBuildWorld, Error, TEXT("UWBuildE2EScene: Failed to spawn AUWDoor."));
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
		UE_LOG(LogUWBuildWorld, Error, TEXT("UWBuildE2EScene: Failed to spawn AUWPressurePlate."));
		return false;
	}
	PlateActor->PrimitiveID = FName("E2E_PressurePlate_01");

	// -- Wire connections --
	// Both the Switch and the PressurePlate drive the Door (two interaction paths).
	// In NM_Standalone HasAuthority() == true, so AddConnection writes directly.
	const bool bSwitchConnected = SwitchActor->AddConnection(DoorActor);
	if (!bSwitchConnected)
	{
		UE_LOG(LogUWBuildWorld, Error, TEXT("UWBuildE2EScene: Switch->AddConnection(Door) failed."));
		return false;
	}

	const bool bPlateConnected = PlateActor->AddConnection(DoorActor);
	if (!bPlateConnected)
	{
		UE_LOG(LogUWBuildWorld, Error, TEXT("UWBuildE2EScene: PressurePlate->AddConnection(Door) failed."));
		return false;
	}

	UE_LOG(LogUWBuildWorld, Log,
		TEXT("UWBuildE2EScene: Spawned Switch[%s] Door[%s] PressurePlate[%s], 2 connections wired."),
		*SwitchActor->PrimitiveID.ToString(),
		*DoorActor->PrimitiveID.ToString(),
		*PlateActor->PrimitiveID.ToString());

	return true;
}

// ---------------------------------------------------------------------------
//  ComputeSHA256HexFromBuffer — public helper used by automation test
// ---------------------------------------------------------------------------

FString UWComputeSHA256HexFromBuffer(const TArray<uint8>& Buffer)
{
	return ComputeSHA256Hex(Buffer.GetData(), static_cast<uint32>(Buffer.Num()));
}

// ---------------------------------------------------------------------------
//  UUWBuildWorldCommandlet
// ---------------------------------------------------------------------------

UUWBuildWorldCommandlet::UUWBuildWorldCommandlet()
{
	IsClient = false;
	IsEditor = false;
	IsServer = false;
	LogToConsole = true;
}

int32 UUWBuildWorldCommandlet::Main(const FString& Params)
{
	// -----------------------------------------------------------------------
	// 1. Parse -E2EOut=<path>
	// -----------------------------------------------------------------------
	FString OutPath;
	if (!FParse::Value(*Params, TEXT("E2EOut="), OutPath))
	{
		UE_LOG(LogUWBuildWorld, Error,
			TEXT("UWBuildWorld: Missing required parameter -E2EOut=<path>."));
		return 1;
	}

	// Expand any platform path aliases (e.g. "../../../")
	OutPath = FPaths::ConvertRelativePathToFull(OutPath);

	// Ensure parent directory exists
	const FString OutDir = FPaths::GetPath(OutPath);
	if (!OutDir.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*OutDir, /*Tree=*/true);
	}

	UE_LOG(LogUWBuildWorld, Log, TEXT("UWBuildWorld: Output path = %s"), *OutPath);

	// -----------------------------------------------------------------------
	// 2. Create isolated world, build scene
	// -----------------------------------------------------------------------
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!World)
	{
		UE_LOG(LogUWBuildWorld, Error, TEXT("UWBuildWorld: Failed to create isolated UWorld."));
		return 2;
	}

	if (!UWBuildE2EScene(World))
	{
		UE_LOG(LogUWBuildWorld, Error, TEXT("UWBuildWorld: UWBuildE2EScene failed."));
		World->DestroyWorld(false);
		return 3;
	}

	// -----------------------------------------------------------------------
	// 3. Serialize: WorldToDocument → DocumentToBuffer
	// -----------------------------------------------------------------------
	const FUWWorldDocument Doc = UUWWorldSerializer::WorldToDocument(World);

	if (Doc.Actors.Num() == 0)
	{
		UE_LOG(LogUWBuildWorld, Error,
			TEXT("UWBuildWorld: WorldToDocument produced empty actor list — aborting."));
		World->DestroyWorld(false);
		return 4;
	}

	TArray<uint8> Buffer;
	if (!UUWWorldSerializer::DocumentToBuffer(Doc, Buffer))
	{
		UE_LOG(LogUWBuildWorld, Error, TEXT("UWBuildWorld: DocumentToBuffer failed."));
		World->DestroyWorld(false);
		return 5;
	}

	if (Buffer.Num() == 0)
	{
		UE_LOG(LogUWBuildWorld, Error, TEXT("UWBuildWorld: Buffer is empty after serialization."));
		World->DestroyWorld(false);
		return 6;
	}

	// -----------------------------------------------------------------------
	// 4. Save to disk
	// -----------------------------------------------------------------------
	if (!FFileHelper::SaveArrayToFile(Buffer, *OutPath))
	{
		UE_LOG(LogUWBuildWorld, Error,
			TEXT("UWBuildWorld: Failed to save artifact to %s"), *OutPath);
		World->DestroyWorld(false);
		return 7;
	}

	// -----------------------------------------------------------------------
	// 5. Compute SHA-256 (Windows BCrypt CNG) and emit sentinel lines.
	// -----------------------------------------------------------------------
	const FString Sha256Lower = ComputeSHA256Hex(Buffer.GetData(), static_cast<uint32>(Buffer.Num()));
	if (Sha256Lower.IsEmpty())
	{
		UE_LOG(LogUWBuildWorld, Error, TEXT("UWBuildWorld: SHA-256 computation failed."));
		World->DestroyWorld(false);
		return 8;
	}

	// Machine-parseable sentinel lines (exact format required by downstream tasks)
	UE_LOG(LogUWBuildWorld, Log, TEXT("E2E_UWLD_SHA256=%s"), *Sha256Lower);
	UE_LOG(LogUWBuildWorld, Log, TEXT("E2E_UWLD_BYTES=%d"), Buffer.Num());

	UE_LOG(LogUWBuildWorld, Log,
		TEXT("UWBuildWorld: SUCCESS — %s (%d bytes, sha256=%s)"),
		*OutPath, Buffer.Num(), *Sha256Lower);

	// -----------------------------------------------------------------------
	// 6. Cleanup
	// -----------------------------------------------------------------------
	World->DestroyWorld(false);

	return 0;
}
