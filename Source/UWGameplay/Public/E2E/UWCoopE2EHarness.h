// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWCoopE2EHarness.generated.h"

class UWorld;

/**
 * UUWCoopE2EHarness — co-op E2E test harness (Task 7 skeleton, Task 8 real socket path).
 *
 * Provides the arg-parsing surface, world-loading pipeline, result-writing machinery,
 * and (Task 8) the real two-process listen-server + client socket lifecycle.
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
 *       IMPORTANT: paths containing spaces must be double-quoted on the command
 *       line (FParse::Value honours quotes in the same way the OS shell does).
 *       Example: -E2EWorld="C:\My Worlds\level.uwld"
 *
 *   -E2EResult=<path.json>
 *       Destination for the JSON result file written by WriteResult.
 *       If empty, WriteResult skips the file write but still emits the
 *       E2E_RESULT sentinel log line.
 *       Paths with spaces must also be double-quoted.
 *
 *   -E2EPort=<int>          (default 7777)
 *       Listen port (host) or connect port (client).
 *
 *   -E2EConnect=<ip:port>
 *       Host address for the client role.
 *
 *   -E2EMode=inproc|sockets
 *       Replication mode.  "inproc" = in-proc OnRep callback path (Task 7);
 *       "sockets" = real 2-process UIpNetDriver path (Task 8).
 * -----------------------------------------------------------------------
 *
 * Two-process socket flow (Task 8):
 *
 *   HOST process  (-E2ERole=host  -E2EMode=sockets -E2EWorld=... -E2EPort=7777)
 *     Initialize() → ParseE2EArgs → PostLoadMap → RunHostFlow()
 *       ├─ GetWorld()->Listen(FURL with ?listen)     ← opens UIpNetDriver
 *       ├─ LoadWorldFromFile(E2EWorldPath, World)    ← spawns Switch + Door
 *       ├─ Poll ClientConnections.Num() ≥ 1   (60s timeout → FAIL_NO_CLIENT)
 *       ├─ ServerSwitch->Toggle()             ← door opens server-side
 *       ├─ Poll Door->DoorState != Closed     ← confirms server interaction
 *       └─ WriteResult("host", true, true, "PASS_SOCKET") → FGenericPlatformMisc::RequestExit
 *
 *   CLIENT process  (-E2ERole=client -E2EMode=sockets -E2EConnect=127.0.0.1:7777)
 *     Initialize() → ParseE2EArgs → PostLoadMap → RunClientFlow()
 *       ├─ PlayerController->ClientTravel(E2EConnect)  ← connects to host
 *       ├─ Poll world NetMode != NM_Standalone         ← confirm connected
 *       ├─ Poll Door actor DoorState != Closed         ← receives replicated state
 *       └─ WriteResult("client", true, true, "PASS_SOCKET") → FGenericPlatformMisc::RequestExit
 *
 * -----------------------------------------------------------------------
 *
 * Usage in automation tests (requires a UGameInstance outer — UGameInstanceSubsystem
 * does not accept GetTransientPackage() as its outer):
 *
 *   UGameInstance* GI = UWTest::NewTestGameInstance(GetWorld());
 *   UUWCoopE2EHarness* H = GI->GetSubsystem<UUWCoopE2EHarness>();
 *   UWorld* W = UWorld::CreateWorld(EWorldType::Game, false);
 *   H->LoadWorldFromFile(WorldPath, W);
 *   H->WriteResult("test", false, true, "PASS_ONREP_CALLBACK_PATH");
 *   W->DestroyWorld(false);
 */
UCLASS()
class UWGAMEPLAY_API UUWCoopE2EHarness : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// ========== Subsystem lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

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

	/**
	 * GameMode class path to inject into the host listen URL via ?game=<path>.
	 * Defaults to /Script/UWGameplay.UWE2ECoopGameMode (trivial pawn, no ALS).
	 * Override via -E2EGameMode=<classpath> on the command line.
	 *
	 * The ?game= option in the host's listen URL overrides the project's
	 * GlobalDefaultGameMode for the entire session — connecting clients inherit
	 * the server's GameMode automatically, so they also get the trivial pawn.
	 */
	FString E2EGameMode;

	// ========== Arg Parsing ==========

	/**
	 * Parse E2E command-line arguments from FCommandLine::Get().
	 * Populates all E2E* member fields.
	 *
	 * Uses FParse::Value which honours double-quoted strings, so paths containing
	 * spaces work correctly when the caller wraps them in quotes on the command line.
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

	// ========== Host / Client Flows (Task 8 real socket implementation) ==========

	/**
	 * Host flow — establishes a listen NetDriver on E2EPort, loads world,
	 * waits for a client connection, actuates the Switch, and writes result.
	 *
	 * Called automatically from the PostLoadMap delegate when -E2ERole=host is set.
	 * Bounded by a 60s outer timeout; writes FAIL_NO_CLIENT on timeout.
	 */
	void RunHostFlow();

	/**
	 * Client flow — travels to E2EConnect address, waits for the Door's replicated
	 * DoorState to become non-Closed, and writes result.
	 *
	 * Called automatically from the PostLoadMap delegate when -E2ERole=client is set.
	 * Bounded by a 60s outer timeout; writes FAIL_NO_REPLICATION on timeout.
	 */
	void RunClientFlow();

private:
	// ── Host flow state ──────────────────────────────────────────────────

	/** Wall-clock start time (seconds) of the current host flow phase. */
	float HostFlowStartTime = 0.0f;

	/** true once a client connection has been confirmed (ClientConnections.Num() >= 1). */
	bool bHostClientConnected = false;

	/** true once the Switch→Door interaction has been triggered server-side. */
	bool bHostInteractionTriggered = false;

	/**
	 * true once PollForDoorOpenServer confirms the Door's DoorState is non-Closed.
	 * Set before the client-ack grace window starts.  Used by OnHostTimeout to decide
	 * the verdict: if the door opened server-side the interaction is real regardless of
	 * whether the ack-phase timer was still active when the watchdog fired.
	 */
	bool bDoorOpenedServerSide = false;

	/** Timer handle for the host connection-wait poll loop. */
	FTimerHandle HostPollTimerHandle;

	/** Timer handle for the 1s settle delay after client connects (before actuation). */
	FTimerHandle HostSettleTimerHandle;

	/** Timer handle for the host interaction-wait loop. */
	FTimerHandle HostInteractTimerHandle;

	/** Timer handle for the hard-timeout watchdog. */
	FTimerHandle HostTimeoutHandle;

	/**
	 * Timer handle for polling client-ack phase.
	 * After door opens server-side the host waits here (up to 20s) for
	 * ClientConnections to drop to 0, indicating the client acknowledged
	 * replication and exited cleanly.
	 */
	FTimerHandle HostClientAckPollHandle;

	/** Wall-clock time when the client-ack wait phase started (for 20s grace timeout). */
	float HostClientAckStartTime = 0.0f;

	// ── Client flow state ────────────────────────────────────────────────

	/** Wall-clock start time (seconds) of the current client flow phase. */
	float ClientFlowStartTime = 0.0f;

	/** true once the client world's NetMode is no longer NM_Standalone. */
	bool bClientConnected = false;

	/** Timer handle for the client connection poll loop. */
	FTimerHandle ClientConnPollHandle;

	/** Timer handle for the client Door-replication poll loop. */
	FTimerHandle ClientDoorPollHandle;

	/**
	 * Tick counter for PollForDoorReplication log throttling (was static local — now a
	 * member so it resets correctly if RunClientFlow is re-entered, e.g. in tests).
	 */
	int32 DoorPollTickCount = 0;

	/** Timer handle for the client hard-timeout watchdog. */
	FTimerHandle ClientTimeoutHandle;

	// ── PostLoadMap delegate ─────────────────────────────────────────────

	/** Handle for the FCoreUObjectDelegates::PostLoadMapWithWorld subscription. */
	FDelegateHandle PostLoadMapHandle;

	/**
	 * Handle for the SECOND PostLoadMapWithWorld subscription — fires once the
	 * server-directed travel world finishes loading on the client.  Re-registered
	 * inside RunClientFlow() after ClientTravel() is called, since the first
	 * subscription is consumed by the standalone map load that fires OnPostLoadMap.
	 * Timers set on the standalone world die when it is destroyed during travel,
	 * so we re-anchor PollForDoorReplication on the new connected world here.
	 */
	FDelegateHandle ClientConnectedMapHandle;

	/** Called once when the first game world finishes loading. Dispatches the role flow. */
	void OnPostLoadMap(UWorld* LoadedWorld);

	/**
	 * Called once when the server-travel world finishes loading on the client.
	 * Starts PollForDoorReplication on the new (connected) world's TimerManager.
	 * This fires for the LoadMap triggered by the NMT_Welcome → ClientTravel sequence.
	 */
	void OnClientConnectedMapLoaded(UWorld* LoadedWorld);

	// ── Internal helpers ─────────────────────────────────────────────────

	/** Host: called on each poll tick while waiting for a client connection. */
	void PollForClient();

	/**
	 * Host: fires 1s after the client first connects.
	 * A short settle gives the client time to replicate its PlayerController
	 * and prime its replication channel before we actuate the Switch→Door chain.
	 */
	void OnHostSettleComplete();

	/** Host: called on each poll tick while waiting for the Door to open server-side. */
	void PollForDoorOpenServer();

	/**
	 * Host: called on each poll tick during the client-ack grace window.
	 * Waits up to 20s for ClientConnections to drop to 0, which signals
	 * that the client observed the replicated door state and exited cleanly.
	 */
	void PollForClientAck();

	/** Host: fires when the total 60s timeout elapses without success. */
	void OnHostTimeout();

	/** Client: called on each poll tick while waiting for net connection. */
	void PollForConnection();

	/** Client: called on each poll tick while watching the Door's replicated state. */
	void PollForDoorReplication();

	/** Client: fires when the total 60s timeout elapses without success. */
	void OnClientTimeout();

	/** Write result, clear all timers for this role, and request process exit. */
	void FinishHostFlow(bool bConnected, bool bInteraction, const FString& Verdict);
	void FinishClientFlow(bool bConnected, bool bInteraction, const FString& Verdict);
};
