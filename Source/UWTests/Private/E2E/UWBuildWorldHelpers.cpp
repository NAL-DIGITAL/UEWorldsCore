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

// Cross-platform RFC 6234 SHA-256 (zero OS library dependencies — compiles cleanly on Win64/Linux/Mac)
DEFINE_LOG_CATEGORY_STATIC(LogUWBuildWorldHelpers, Log, All);

// ---------------------------------------------------------------------------
//  Internal cross-platform RFC 6234 SHA-256 helper
// ---------------------------------------------------------------------------

namespace UWPortableSHA256
{
	static constexpr uint32 K[64] = {
		0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
		0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
		0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
		0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
		0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
		0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
		0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
		0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
	};

	static FORCEINLINE uint32 RotR(uint32 X, uint32 N) { return (X >> N) | (X << (32u - N)); }

	static void TransformBlock(uint32 State[8], const uint8 Block[64])
	{
		uint32 W[64];
		for (int32 i = 0; i < 16; ++i)
		{
			W[i] = (static_cast<uint32>(Block[i * 4]) << 24)
				| (static_cast<uint32>(Block[i * 4 + 1]) << 16)
				| (static_cast<uint32>(Block[i * 4 + 2]) << 8)
				| static_cast<uint32>(Block[i * 4 + 3]);
		}
		for (int32 i = 16; i < 64; ++i)
		{
			const uint32 S0 = RotR(W[i - 15], 7) ^ RotR(W[i - 15], 18) ^ (W[i - 15] >> 3);
			const uint32 S1 = RotR(W[i - 2], 17) ^ RotR(W[i - 2], 19) ^ (W[i - 2] >> 10);
			W[i] = W[i - 16] + S0 + W[i - 7] + S1;
		}

		uint32 A = State[0], B = State[1], C = State[2], D = State[3];
		uint32 E = State[4], F = State[5], G = State[6], H = State[7];

		for (int32 i = 0; i < 64; ++i)
		{
			const uint32 S1 = RotR(E, 6) ^ RotR(E, 11) ^ RotR(E, 25);
			const uint32 Ch = (E & F) ^ ((~E) & G);
			const uint32 Temp1 = H + S1 + Ch + K[i] + W[i];
			const uint32 S0 = RotR(A, 2) ^ RotR(A, 13) ^ RotR(A, 22);
			const uint32 Maj = (A & B) ^ (A & C) ^ (B & C);
			const uint32 Temp2 = S0 + Maj;

			H = G; G = F; F = E; E = D + Temp1;
			D = C; C = B; B = A; A = Temp1 + Temp2;
		}

		State[0] += A; State[1] += B; State[2] += C; State[3] += D;
		State[4] += E; State[5] += F; State[6] += G; State[7] += H;
	}
}

static FString ComputeSHA256Hex(const void* Data, uint32 DataSize)
{
	uint32 State[8] = {
		0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
		0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
	};

	const uint8* Bytes = static_cast<const uint8*>(Data);
	uint32 Offset = 0;
	while (DataSize - Offset >= 64u)
	{
		UWPortableSHA256::TransformBlock(State, Bytes + Offset);
		Offset += 64u;
	}

	uint8 Tail[128];
	FMemory::Memzero(Tail, sizeof(Tail));
	const uint32 Rem = DataSize - Offset;
	if (Rem > 0u && Bytes != nullptr)
	{
		FMemory::Memcpy(Tail, Bytes + Offset, Rem);
	}
	Tail[Rem] = 0x80u;

	const uint32 PadLen = (Rem < 56u) ? 64u : 128u;
	const uint64 BitLen = static_cast<uint64>(DataSize) * 8ull;
	for (int32 i = 0; i < 8; ++i)
	{
		Tail[PadLen - 1u - static_cast<uint32>(i)] = static_cast<uint8>((BitLen >> (i * 8)) & 0xFFu);
	}

	UWPortableSHA256::TransformBlock(State, Tail);
	if (PadLen == 128u)
	{
		UWPortableSHA256::TransformBlock(State, Tail + 64);
	}

	FString Result;
	Result.Reserve(64);
	for (int32 i = 0; i < 8; ++i)
	{
		Result += FString::Printf(TEXT("%08x"), State[i]);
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
