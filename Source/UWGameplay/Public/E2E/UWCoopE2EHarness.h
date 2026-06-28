// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWCoopE2EHarness.generated.h"

class UWorld;

/**
 * UUWCoopE2EHarness — co-op E2E test harness skeleton (Task 7 of 10).
 *
 * Provides the arg-parsing surface, world-loading pipeline, and result-writing
 * machinery that all downstream E2E tasks build on.  Task 8 will extend
 * RunHostFlow / RunClientFlow with a real two-process socket path.
 *
 * -----------------------------------------------------------------------
 * Parsed command-line arguments (populated by ParseE2EArgs):
 *
 *   -E2ERole=host|client
 *       Required to activate E2E mode.  ParseE2EArgs returns false (and is a
 *       no-op for normal gameplay) when this flag is absent.
 *
 *   -E2EWorld=<path.uwld>
 *       Absolute path to the .uwld artifact to load via LoadWorldFromFile.
 *
 *   -E2EResult=<path.json>
 *       Destination for the JSON result file written by WriteResult.
 *       If empty, WriteResult skips the file write but still emits the
 *       E2E_RESULT sentinel log line.
 *
 *   -E2EPort=<int>          (default 7777)
 *       Listen port (host) or connect port (client).
 *
 *   -E2EConnect=<ip:port>
 *       Host address for the client role.
 *
 *   -E2EMode=inproc|sockets
 *       Replication mode.  "inproc" = this task's OnRep callback path;
 *       "sockets" = Task 8's real NetDriver path.
 * -----------------------------------------------------------------------
 *
 * Usage in automation tests (without a full GameInstance):
 *
 *   UUWCoopE2EHarness* H = NewObject<UUWCoopE2EHarness>(GetTransientPackage());
 *   UWorld* W = UWorld::CreateWorld(EWorldType::Game, false);
 *   H->LoadWorldFromFile(WorldPath, W);
 *   // ... test logic ...
 *   H->WriteResult("test", false, true, "PASS_ONREP_CALLBACK_PATH");
 *   W->DestroyWorld(false);
 */
UCLASS()
class UWGAMEPLAY_API UUWCoopE2EHarness : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// ========== Parsed E2E Args ==========

	/** true when -E2ERole is present — harness is in active E2E pipeline mode. */
	bool bIsE2EActive = false;

	/** "host" or "client".  Empty when not in E2E mode. */
	FString E2ERole;

	/** Absolute path to the .uwld world artifact. */
	FString E2EWorldPath;

	/** Absolute path for the JSON result file.  Empty = skip file write. */
	FString E2EResultPath;

	/** UDP port for host listen / client connect (default 7777). */
	int32 E2EPort = 7777;

	/** Client connect target (ip:port).  Empty for the host role. */
	FString E2EConnect;

	/** Replication mode identifier ("inproc" or "sockets"). */
	FString E2EMode;

	// ========== Arg Parsing ==========

	/**
	 * Parse E2E command-line arguments from FCommandLine::Get().
	 * Populates all E2E* member fields.
	 *
	 * @return true if -E2ERole is present (E2E pipeline active), false otherwise.
	 *         When false the caller should skip all E2E logic (normal gameplay).
	 */
	bool ParseE2EArgs();

	// ========== World Loading ==========

	/**
	 * Load a .uwld world file into an existing UWorld.
	 *
	 * Pipeline:
	 *   FFileHelper::LoadFileToArray(Path)
	 *   → UUWWorldSerializer::BufferToDocument   (auto-detects UWLD binary / legacy JSON)
	 *   → UUWWorldSerializer::DocumentToWorld(Into, Document)
	 *
	 * The world pointer (Into) serves as the WorldContextObject for DocumentToWorld.
	 * Returns true only when all three steps succeed and at least one actor was spawned.
	 *
	 * @param Path   Absolute path to the .uwld file.
	 * @param Into   Target world.  Must be non-null and valid.
	 * @return true on full success.
	 */
	bool LoadWorldFromFile(const FString& Path, UWorld* Into);

	// ========== Result Writing ==========

	/**
	 * Write a structured JSON result and emit a machine-parseable sentinel log line.
	 *
	 * JSON schema: { role, connected, interaction_observed, verdict, mode }
	 *
	 * Sentinel log line (always emitted, scraped by the pipeline driver):
	 *   E2E_RESULT: <Verdict>
	 *
	 * File write is skipped when E2EResultPath is empty (automation test context
	 * that did not set -E2EResult=).
	 *
	 * @param Role                 Participant label ("host", "client", "test").
	 * @param bConnected           Whether a real network connection was established.
	 * @param bInteractionObserved Whether the cross-player interaction was observed.
	 * @param Verdict              Final verdict string.
	 */
	void WriteResult(const FString& Role, bool bConnected, bool bInteractionObserved,
	                 const FString& Verdict);

	// ========== Host / Client Flows (Task 8 forward-placeholders) ==========
	//
	// NOTE: RunHostFlow and RunClientFlow are INTENTIONAL Task 8 stubs.
	// They are clearly labeled and NOT exercised by Task 7 tests.
	// Task 8 will replace these bodies with the real 2-process socket lifecycle.

	/**
	 * STUB (Task 8): Host flow — will establish a listen NetDriver, load world,
	 * accept client connection, coordinate interaction, and write result.
	 * Currently writes UNIMPLEMENTED_TASK8 to result.
	 */
	void RunHostFlow();

	/**
	 * STUB (Task 8): Client flow — will connect to host, receive world data,
	 * run the client-side interaction, and write result.
	 * Currently writes UNIMPLEMENTED_TASK8 to result.
	 */
	void RunClientFlow();
};
