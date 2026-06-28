// Copyright NALWorlds Team. All Rights Reserved.

/**
 * E2E gate: UWBuildWorld commandlet artifact test.
 *
 * Two tests:
 *   UEWorlds.E2E.BuildWorldArtifact      — unit/integration: scene + round-trip (no I/O)
 *   UEWorlds.E2E.BuildWorldArtifactFile  — writes real .uwld to disk + logs SHA-256/bytes
 *
 * The second test produces the artifact needed by downstream pipeline tasks. It is
 * the fallback for environments where `-run=UWBuildWorld` crashes due to the pre-existing
 * StateTreeEditorModule/GEditor assertion in UE 5.8 commandlet mode.
 *
 * TDD order:
 *   Step 1 — this test fails (BuildE2EScene undefined)
 *   Step 2 — implement commandlet, rebuild → test passes
 *
 * Test: UEWorlds.E2E.BuildWorldArtifact
 * Test: UEWorlds.E2E.BuildWorldArtifactFile
 */

#include "Misc/AutomationTest.h"
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"
#include "Primitives/UWPrimitive.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// Include the commandlet header — both helpers are declared there
// and defined in UWBuildWorldCommandlet.cpp (same UWTests module).
#include "UWBuildWorldCommandlet.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWBuildWorldTest, Log, All);

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBuildWorldArtifact,
	"UEWorlds.E2E.BuildWorldArtifact",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWBuildWorldArtifact::RunTest(const FString& Parameters)
{
	// =====================================================================
	// PHASE 1 — Build scene into an isolated world
	// =====================================================================

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("World created"), World))
	{
		return false;
	}

	const bool bBuilt = UWBuildE2EScene(World);
	TestTrue(TEXT("BuildE2EScene returned true"), bBuilt);

	// =====================================================================
	// PHASE 2 — Serialize to document
	// =====================================================================

	const FUWWorldDocument Doc = UUWWorldSerializer::WorldToDocument(World);

	// Expect exactly 3 actor records: Switch, Door, PressurePlate
	TestTrue(TEXT("Document has >= 3 actor records"), Doc.Actors.Num() >= 3);

	// PressurePlate->Door connection and Switch->Door connection = 2 connections
	TestTrue(TEXT("Document has >= 2 connection records"), Doc.Connections.Num() >= 2);

	// =====================================================================
	// PHASE 3 — Binary round-trip: DocumentToBuffer → BufferToDocument
	// =====================================================================

	TArray<uint8> Buffer;
	const bool bToBuffer = UUWWorldSerializer::DocumentToBuffer(Doc, Buffer);
	TestTrue(TEXT("DocumentToBuffer returned true"), bToBuffer);
	TestTrue(TEXT("Buffer is non-empty"), Buffer.Num() > 0);

	// Spot-check UWLD magic header
	if (Buffer.Num() >= 5)
	{
		TestEqual(TEXT("Buffer magic[0]='U'"), Buffer[0], static_cast<uint8>('U'));
		TestEqual(TEXT("Buffer magic[1]='W'"), Buffer[1], static_cast<uint8>('W'));
		TestEqual(TEXT("Buffer magic[2]='L'"), Buffer[2], static_cast<uint8>('L'));
		TestEqual(TEXT("Buffer magic[3]='D'"), Buffer[3], static_cast<uint8>('D'));
		TestEqual(TEXT("Buffer format version = 2"), Buffer[4], static_cast<uint8>(2));
	}

	FUWWorldDocument Doc2;
	const bool bFromBuffer = UUWWorldSerializer::BufferToDocument(Buffer, Doc2);
	TestTrue(TEXT("BufferToDocument returned true"), bFromBuffer);

	// After round-trip we must still have >= 3 actors
	TestTrue(TEXT("Doc2 has >= 3 actor records after binary round-trip"), Doc2.Actors.Num() >= 3);

	// =====================================================================
	// CLEANUP
	// =====================================================================

	World->DestroyWorld(false);
	return true;
}

// ---------------------------------------------------------------------------
// UEWorlds.E2E.BuildWorldArtifactFile
//
// Writes the real .uwld artifact to disk and logs SHA-256 + byte size.
// This is the automation-runner equivalent of `UWBuildWorldCommandlet::Main`
// for environments where -run=UWBuildWorld cannot execute (StateTreeEditorModule
// startup crash in UE 5.8 commandlet mode).
//
// Output path: artifacts/e2e/world.uwld (relative to project root).
// Log lines (machine-parseable):
//   E2E_UWLD_SHA256=<hexlower>
//   E2E_UWLD_BYTES=<n>
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWBuildWorldArtifactFile,
	"UEWorlds.E2E.BuildWorldArtifactFile",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWBuildWorldArtifactFile::RunTest(const FString& Parameters)
{
	// =====================================================================
	// PHASE 1 — Build scene
	// =====================================================================

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("World created"), World))
	{
		return false;
	}

	if (!TestTrue(TEXT("BuildE2EScene succeeded"), UWBuildE2EScene(World)))
	{
		World->DestroyWorld(false);
		return false;
	}

	// =====================================================================
	// PHASE 2 — Serialize to binary buffer
	// =====================================================================

	const FUWWorldDocument Doc = UUWWorldSerializer::WorldToDocument(World);
	TestTrue(TEXT("Document has >= 3 actors"), Doc.Actors.Num() >= 3);

	TArray<uint8> Buffer;
	if (!TestTrue(TEXT("DocumentToBuffer succeeded"),
			UUWWorldSerializer::DocumentToBuffer(Doc, Buffer)))
	{
		World->DestroyWorld(false);
		return false;
	}

	if (!TestTrue(TEXT("Buffer is non-empty"), Buffer.Num() > 0))
	{
		World->DestroyWorld(false);
		return false;
	}

	// =====================================================================
	// PHASE 3 — Write artifact to disk
	// =====================================================================

	// Resolve output path: <ProjectDir>/../artifacts/e2e/world.uwld
	// FPaths::ProjectDir() = .../NALWorlds/NALWorlds/ (project is inside NALWorlds/ subfolder)
	// One level up lands at .../NALWorlds/ which contains the artifacts/ directory.
	const FString OutPath = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(FPaths::ProjectDir(), TEXT("../artifacts/e2e/world.uwld")));

	const FString OutDir = FPaths::GetPath(OutPath);
	IFileManager::Get().MakeDirectory(*OutDir, /*Tree=*/true);

	const bool bSaved = FFileHelper::SaveArrayToFile(Buffer, *OutPath);
	TestTrue(TEXT("Artifact saved to disk"), bSaved);

	if (bSaved)
	{
		// =====================================================================
		// PHASE 4 — SHA-256 (Windows BCrypt CNG) and sentinel log lines
		// =====================================================================

		const FString Sha256Lower = UWComputeSHA256HexFromBuffer(Buffer);
		TestFalse(TEXT("SHA-256 hex is non-empty"), Sha256Lower.IsEmpty());

		if (!Sha256Lower.IsEmpty())
		{
			// Machine-parseable sentinel lines (same format as commandlet)
			UE_LOG(LogUWBuildWorldTest, Log, TEXT("E2E_UWLD_SHA256=%s"), *Sha256Lower);
			UE_LOG(LogUWBuildWorldTest, Log, TEXT("E2E_UWLD_BYTES=%d"), Buffer.Num());
			UE_LOG(LogUWBuildWorldTest, Log,
				TEXT("Artifact written: %s (%d bytes, sha256=%s)"),
				*OutPath, Buffer.Num(), *Sha256Lower);
		}
	}

	// =====================================================================
	// CLEANUP
	// =====================================================================

	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
