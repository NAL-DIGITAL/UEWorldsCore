// Copyright NALWorlds Team. All Rights Reserved.

/**
 * E2E gate: headless serialize → buffer → reload round-trip.
 *
 * Proves the full chain before world-builder commandlet is built on top:
 *   WorldToDocument → DocumentToBuffer → BufferToDocument → DocumentToWorld
 *
 * Design notes:
 *  - World is created with CreateWorld(EWorldType::Game, false) — bare, no NetDriver → NM_Standalone.
 *  - In NM_Standalone all spawned actors have ROLE_Authority, so AddConnection works directly.
 *  - BeginPlay is NOT dispatched in a bare (non-play) world, so PrimitiveID is set explicitly
 *    rather than relying on the auto-generate-in-BeginPlay path.
 *  - EAutomationTestFlags_ApplicationContextMask ensures the test runs headless under -NullRHI.
 *  - Mirrors the flag / macro pattern from Source/UWTests/Private/Creator/SerializerTests.cpp.
 */

#include "Misc/AutomationTest.h"
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"
#include "Primitives/UWPrimitive.h"
#include "Objects/UWSwitch.h"
#include "Objects/UWDoor.h"
#include "EngineUtils.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FE2ESerializeRoundtrip,
	"UEWorlds.E2E.SerializeRoundtrip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FE2ESerializeRoundtrip::RunTest(const FString& Parameters)
{
	// =========================================================
	// PHASE 1 — Build source world: spawn Switch, spawn Door,
	//           set stable IDs, wire Switch ──► Door
	// =========================================================

	UWorld* SourceWorld = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Source world created"), SourceWorld))
	{
		return false;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AUWSwitch* SwitchActor = SourceWorld->SpawnActor<AUWSwitch>(
		AUWSwitch::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);

	if (!TestNotNull(TEXT("AUWSwitch spawned in source world"), SwitchActor))
	{
		SourceWorld->DestroyWorld(false);
		return false;
	}

	AUWDoor* DoorActor = SourceWorld->SpawnActor<AUWDoor>(
		AUWDoor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);

	if (!TestNotNull(TEXT("AUWDoor spawned in source world"), DoorActor))
	{
		SourceWorld->DestroyWorld(false);
		return false;
	}

	// BeginPlay is not dispatched in a bare (non-play) world, so PrimitiveID stays
	// NAME_None unless we set it.  Stable IDs are required for connection lookup.
	SwitchActor->PrimitiveID = FName("Switch_E2E_01");
	DoorActor->PrimitiveID   = FName("Door_E2E_01");

	// Wire the signal connection.  In NM_Standalone HasAuthority() == true, so
	// AddConnection writes to ConnectedPrimitives directly (no RPC routing).
	const bool bConnected = SwitchActor->AddConnection(DoorActor);
	TestTrue(TEXT("AddConnection succeeded"), bConnected);
	TestEqual(TEXT("Switch has 1 connection before serialize"),
		SwitchActor->GetConnectionCount(), 1);

	// =========================================================
	// PHASE 2 — WorldToDocument → DocumentToBuffer → BufferToDocument
	// =========================================================

	// WorldToDocument accepts the UWorld* directly as WorldContextObject;
	// GetWorldFromContextObject performs Cast<UWorld> first, so no GEngine registration needed.
	const FUWWorldDocument Doc = UUWWorldSerializer::WorldToDocument(SourceWorld);

	// Verify the document captured our primitives and the wire.
	const FUWActorRecord* SwitchRecord = Doc.FindActor(TEXT("Switch_E2E_01"));
	const FUWActorRecord* DoorRecord   = Doc.FindActor(TEXT("Door_E2E_01"));
	TestNotNull(TEXT("Doc contains Switch_E2E_01 actor record"), SwitchRecord);
	TestNotNull(TEXT("Doc contains Door_E2E_01 actor record"),   DoorRecord);

	// Only our Switch has connections, so exactly 1 connection record is expected.
	TestEqual(TEXT("Doc has exactly 1 connection record"), Doc.Connections.Num(), 1);
	if (Doc.Connections.Num() > 0)
	{
		TestEqual(TEXT("Connection source ID"),
			Doc.Connections[0].SourceActorID, FString(TEXT("Switch_E2E_01")));
		TestEqual(TEXT("Connection target ID"),
			Doc.Connections[0].TargetActorID, FString(TEXT("Door_E2E_01")));
	}

	// Serialize to binary buffer (UWLD v2 compressed format).
	TArray<uint8> Buffer;
	const bool bToBuffer = UUWWorldSerializer::DocumentToBuffer(Doc, Buffer);
	TestTrue(TEXT("DocumentToBuffer returned true"), bToBuffer);
	TestTrue(TEXT("Binary buffer is non-empty"), Buffer.Num() > 0);

	// Spot-check the UWLD magic bytes.
	if (Buffer.Num() >= 5)
	{
		TestEqual(TEXT("Buffer magic[0]='U'"), Buffer[0], static_cast<uint8>('U'));
		TestEqual(TEXT("Buffer magic[1]='W'"), Buffer[1], static_cast<uint8>('W'));
		TestEqual(TEXT("Buffer magic[2]='L'"), Buffer[2], static_cast<uint8>('L'));
		TestEqual(TEXT("Buffer magic[3]='D'"), Buffer[3], static_cast<uint8>('D'));
		TestEqual(TEXT("Buffer format version = 2"), Buffer[4], static_cast<uint8>(2));
	}

	// Deserialize from binary buffer back to document.
	FUWWorldDocument Doc2;
	const bool bFromBuffer = UUWWorldSerializer::BufferToDocument(Buffer, Doc2);
	TestTrue(TEXT("BufferToDocument returned true"), bFromBuffer);

	// Verify the document survived binary compression/decompression.
	TestNotNull(TEXT("Doc2 contains Switch_E2E_01 after binary round-trip"),
		Doc2.FindActor(TEXT("Switch_E2E_01")));
	TestNotNull(TEXT("Doc2 contains Door_E2E_01 after binary round-trip"),
		Doc2.FindActor(TEXT("Door_E2E_01")));
	TestEqual(TEXT("Doc2 preserves exactly 1 connection"), Doc2.Connections.Num(), 1);

	// =========================================================
	// PHASE 3 — DocumentToWorld: reload into fresh dest world
	// =========================================================

	UWorld* DestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Dest world created"), DestWorld))
	{
		SourceWorld->DestroyWorld(false);
		return false;
	}

	// DocumentToWorld also accepts UWorld* as WorldContextObject.
	const bool bDocToWorld = UUWWorldSerializer::DocumentToWorld(DestWorld, Doc2);
	TestTrue(TEXT("DocumentToWorld returned true"), bDocToWorld);

	// =========================================================
	// PHASE 4 — Verify actors and connections survived the reload
	// =========================================================

	AUWSwitch* ReloadedSwitch = nullptr;
	AUWDoor*   ReloadedDoor   = nullptr;

	// Walk all UWPrimitive actors in DestWorld and match by PrimitiveID.
	for (TActorIterator<AUWPrimitive> It(DestWorld); It; ++It)
	{
		AUWPrimitive* P = *It;
		if (AUWSwitch* S = Cast<AUWSwitch>(P))
		{
			if (S->PrimitiveID == FName("Switch_E2E_01"))
			{
				ReloadedSwitch = S;
			}
		}
		else if (AUWDoor* D = Cast<AUWDoor>(P))
		{
			if (D->PrimitiveID == FName("Door_E2E_01"))
			{
				ReloadedDoor = D;
			}
		}
	}

	// Critical actors: if either failed to spawn the round-trip is broken.
	// Abort rather than silently skipping the connection identity checks below.
	if (!TestNotNull(TEXT("Reloaded AUWSwitch found in dest world (PrimitiveID=Switch_E2E_01)"),
			ReloadedSwitch))
	{
		SourceWorld->DestroyWorld(false);
		DestWorld->DestroyWorld(false);
		return false;
	}

	if (!TestNotNull(TEXT("Reloaded AUWDoor found in dest world (PrimitiveID=Door_E2E_01)"),
			ReloadedDoor))
	{
		SourceWorld->DestroyWorld(false);
		DestWorld->DestroyWorld(false);
		return false;
	}

	// The wire Switch ──► Door must survive the full round-trip.
	// Both actors are confirmed non-null above, so these assertions are unconditional.
	// Note: PrimitiveID restoration relies on the explicit assignment in RecordToActor
	// ("Primitive->PrimitiveID = FName(*Record.ActorID)") which overrides any value
	// that ApplyProperties may have written from the serialized Properties map.
	TestEqual(TEXT("Reloaded Switch has exactly 1 connection (wire survived round-trip)"),
		ReloadedSwitch->GetConnectionCount(), 1);

	TestTrue(TEXT("Reloaded Switch is connected to Reloaded Door"),
		ReloadedSwitch->HasConnection(ReloadedDoor));

	// =========================================================
	// CLEANUP — mirror CollapsibleStructureTests / FogOfWarTests pattern
	// =========================================================

	SourceWorld->DestroyWorld(false);
	DestWorld->DestroyWorld(false);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
