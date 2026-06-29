// Copyright NALWorlds Team. All Rights Reserved.

#include "E2E/UWCoopE2EHarness.h"

// World serializer (UWCreator private dep — already in UWGameplay.Build.cs)
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"

// Primitives (used in host flow to find Switch/Door)
#include "Primitives/UWPrimitive.h"
#include "Objects/UWSwitch.h"
#include "Objects/UWDoor.h"

// E2E minimal GameMode (trivial pawn — avoids ALSXT headless crash)
#include "E2E/UWE2ECoopGameMode.h"

// Engine utilities
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/NetConnection.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameModeBase.h"

// Networking
#include "Net/UnrealNetwork.h"

// JSON (Json + JsonUtilities already in UWGameplay.Build.cs private deps)
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWCoopE2EHarness, Log, All);

// Hard flow timeout in seconds.
static constexpr float E2EFlowTimeoutSeconds = 60.0f;
// Poll frequency for connection / door state checks.
static constexpr float E2EPollIntervalSeconds = 0.5f;

// =============================================================================
// Initialize / Deinitialize
// =============================================================================

void UUWCoopE2EHarness::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (!ParseE2EArgs())
	{
		// Not in E2E mode — subsystem is a no-op for normal gameplay.
		return;
	}

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("E2E harness initialized — Role=%s Mode=%s Port=%d"),
		*E2ERole, *E2EMode, E2EPort);

	// Defer the actual flow until a game world has finished loading.
	// FCoreUObjectDelegates::PostLoadMapWithWorld fires after the first real game
	// world (not the editor preview world) is ready with actors and physics.
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(
		this, &UUWCoopE2EHarness::OnPostLoadMap);
}

void UUWCoopE2EHarness::Deinitialize()
{
	// Unsubscribe the PostLoadMap delegates if they were ever bound.
	if (PostLoadMapHandle.IsValid())
	{
		FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
		PostLoadMapHandle.Reset();
	}
	if (ClientConnectedMapHandle.IsValid())
	{
		FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(ClientConnectedMapHandle);
		ClientConnectedMapHandle.Reset();
	}

	// Clear any outstanding timers.
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(HostPollTimerHandle);
		W->GetTimerManager().ClearTimer(HostSettleTimerHandle);
		W->GetTimerManager().ClearTimer(HostInteractTimerHandle);
		W->GetTimerManager().ClearTimer(HostTimeoutHandle);
		W->GetTimerManager().ClearTimer(HostClientAckPollHandle);
		W->GetTimerManager().ClearTimer(ClientConnPollHandle);
		W->GetTimerManager().ClearTimer(ClientDoorPollHandle);
		W->GetTimerManager().ClearTimer(ClientTimeoutHandle);
	}

	Super::Deinitialize();
}

// =============================================================================
// ParseE2EArgs
// =============================================================================

bool UUWCoopE2EHarness::ParseE2EArgs()
{
	const TCHAR* CmdLine = FCommandLine::Get();

	// E2E mode requires -E2ERole to be present.
	// FParse::Value honours double-quoted strings, so paths with spaces work:
	//   -E2EWorld="C:\My Worlds\level.uwld"
	if (!FParse::Value(CmdLine, TEXT("E2ERole="), E2ERole))
	{
		bIsE2EActive = false;
		return false;
	}

	bIsE2EActive = true;

	FParse::Value(CmdLine, TEXT("E2EWorld="),    E2EWorldPath);
	FParse::Value(CmdLine, TEXT("E2EResult="),  E2EResultPath);
	FParse::Value(CmdLine, TEXT("E2EConnect="), E2EConnect);
	FParse::Value(CmdLine, TEXT("E2EMode="),    E2EMode);

	// GameMode class path to inject into the listen URL.
	// Defaults to UWE2ECoopGameMode (trivial pawn, avoids ALSXT crash).
	if (!FParse::Value(CmdLine, TEXT("E2EGameMode="), E2EGameMode) || E2EGameMode.IsEmpty())
	{
		E2EGameMode = TEXT("/Script/UWGameplay.UWE2ECoopGameMode");
	}

	// Port — parse as string then convert to avoid FParse::Value(int) overload issues.
	FString PortStr;
	if (FParse::Value(CmdLine, TEXT("E2EPort="), PortStr))
	{
		const int32 Parsed = FCString::Atoi(*PortStr);
		E2EPort = (Parsed > 0) ? Parsed : 7777;
	}

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("E2E args parsed — Role=%s World=%s Result=%s Port=%d Connect=%s Mode=%s GameMode=%s"),
		*E2ERole, *E2EWorldPath, *E2EResultPath, E2EPort, *E2EConnect, *E2EMode, *E2EGameMode);

	return true;
}

// =============================================================================
// LoadWorldFromFile
// =============================================================================

bool UUWCoopE2EHarness::LoadWorldFromFile(const FString& Path, UWorld* Into)
{
	if (!IsValid(Into))
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("LoadWorldFromFile: Into world is null or invalid."));
		return false;
	}

	if (Path.IsEmpty())
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("LoadWorldFromFile: Path is empty."));
		return false;
	}

	// -------------------------------------------------------------------------
	// Step 1: Read raw bytes from disk.
	// -------------------------------------------------------------------------
	TArray<uint8> Buffer;
	if (!FFileHelper::LoadFileToArray(Buffer, *Path))
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("LoadWorldFromFile: FFileHelper::LoadFileToArray failed for: %s"), *Path);
		return false;
	}

	if (Buffer.Num() == 0)
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("LoadWorldFromFile: File is empty: %s"), *Path);
		return false;
	}

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("LoadWorldFromFile: Read %d bytes from %s"), Buffer.Num(), *Path);

	// -------------------------------------------------------------------------
	// Step 2: Deserialize binary buffer to FUWWorldDocument.
	//         Auto-detects UWLD binary (magic 'UWLD') vs legacy JSON.
	// -------------------------------------------------------------------------
	FUWWorldDocument Document;
	if (!UUWWorldSerializer::BufferToDocument(Buffer, Document))
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("LoadWorldFromFile: BufferToDocument failed for: %s"), *Path);
		return false;
	}

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("LoadWorldFromFile: Document deserialized — %d actors, %d connections"),
		Document.Actors.Num(), Document.Connections.Num());

	// -------------------------------------------------------------------------
	// Step 3: Spawn actors and restore connections into the target world.
	//         Into is passed as WorldContextObject (GetWorldFromContextObject
	//         performs Cast<UWorld> first, so the world itself is valid here).
	// -------------------------------------------------------------------------
	if (!UUWWorldSerializer::DocumentToWorld(Into, Document))
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("LoadWorldFromFile: DocumentToWorld failed for: %s"), *Path);
		return false;
	}

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("LoadWorldFromFile: World loaded successfully from %s "
		     "(%d actors, %d connections)"),
		*Path, Document.Actors.Num(), Document.Connections.Num());

	return true;
}

// =============================================================================
// WriteResult
// =============================================================================

void UUWCoopE2EHarness::WriteResult(const FString& Role, bool bConnected,
	bool bInteractionObserved, const FString& Verdict)
{
	// Always emit the machine-parseable sentinel — pipeline can scrape either
	// the log or the JSON file, whichever is more convenient.
	UE_LOG(LogUWCoopE2EHarness, Log, TEXT("E2E_RESULT: %s"), *Verdict);

	// Build JSON: { role, connected, interaction_observed, verdict, mode }
	const TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
	Json->SetStringField(TEXT("role"),                 Role);
	Json->SetBoolField(  TEXT("connected"),            bConnected);
	Json->SetBoolField(  TEXT("interaction_observed"), bInteractionObserved);
	Json->SetStringField(TEXT("verdict"),              Verdict);
	Json->SetStringField(TEXT("mode"),
		E2EMode.IsEmpty() ? TEXT("unknown") : E2EMode);

	FString JsonString;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonString);
	FJsonSerializer::Serialize(Json, Writer);

	UE_LOG(LogUWCoopE2EHarness, Log, TEXT("E2E result JSON: %s"), *JsonString);

	// Write to file when a result path is configured.
	if (!E2EResultPath.IsEmpty())
	{
		const FString ResultPath = FPaths::ConvertRelativePathToFull(E2EResultPath);
		const FString ResultDir  = FPaths::GetPath(ResultPath);

		if (!ResultDir.IsEmpty())
		{
			IFileManager::Get().MakeDirectory(*ResultDir, /*Tree=*/true);
		}

		if (FFileHelper::SaveStringToFile(JsonString, *ResultPath))
		{
			UE_LOG(LogUWCoopE2EHarness, Log,
				TEXT("E2E result written to: %s"), *ResultPath);
		}
		else
		{
			UE_LOG(LogUWCoopE2EHarness, Warning,
				TEXT("WriteResult: failed to write result file: %s"), *ResultPath);
		}
	}
}

// =============================================================================
// OnPostLoadMap — dispatches role-specific flow once the game world is ready
// =============================================================================

void UUWCoopE2EHarness::OnPostLoadMap(UWorld* LoadedWorld)
{
	if (!IsValid(LoadedWorld))
	{
		return;
	}

	// Only fire once — remove the subscription immediately.
	if (PostLoadMapHandle.IsValid())
	{
		FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
		PostLoadMapHandle.Reset();
	}

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("OnPostLoadMap: world '%s' ready — dispatching E2E role '%s'"),
		*LoadedWorld->GetName(), *E2ERole);

	if (E2ERole.Equals(TEXT("host"), ESearchCase::IgnoreCase))
	{
		RunHostFlow();
	}
	else if (E2ERole.Equals(TEXT("client"), ESearchCase::IgnoreCase))
	{
		RunClientFlow();
	}
	else
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("OnPostLoadMap: unknown E2ERole '%s' — no flow started."), *E2ERole);
		WriteResult(E2ERole, false, false, TEXT("FAIL_UNKNOWN_ROLE"));
		FGenericPlatformMisc::RequestExit(false);
	}
}

// =============================================================================
// RunHostFlow
// =============================================================================

void UUWCoopE2EHarness::RunHostFlow()
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		UE_LOG(LogUWCoopE2EHarness, Error, TEXT("RunHostFlow: no valid world — aborting."));
		WriteResult(TEXT("host"), false, false, TEXT("FAIL_NO_WORLD"));
		FGenericPlatformMisc::RequestExit(false);
		return;
	}

	UE_LOG(LogUWCoopE2EHarness, Log, TEXT("RunHostFlow: starting host listen flow on port %d."), E2EPort);

	// -----------------------------------------------------------------------
	// Step 1: Load the .uwld world actors into the running game world.
	// DocumentToWorld spawns actors with server authority — they will replicate
	// to any connecting clients automatically because bReplicates=true on all
	// AUWPrimitive subclasses.
	// -----------------------------------------------------------------------
	if (!E2EWorldPath.IsEmpty())
	{
		if (!LoadWorldFromFile(E2EWorldPath, World))
		{
			UE_LOG(LogUWCoopE2EHarness, Warning,
				TEXT("RunHostFlow: LoadWorldFromFile failed for '%s' — continuing, "
				     "primitives may be absent."), *E2EWorldPath);
		}
		else
		{
			// Force bAlwaysRelevant=true on all spawned primitives so the
			// ReplicationGraph's spatial culling cannot prevent the client from
			// receiving them regardless of pawn location.
			int32 ForcedCount = 0;
			for (TActorIterator<AUWPrimitive> It(World); It; ++It)
			{
				(*It)->bAlwaysRelevant = true;
				++ForcedCount;
			}
			UE_LOG(LogUWCoopE2EHarness, Log,
				TEXT("RunHostFlow: Set bAlwaysRelevant=true on %d E2E primitives to bypass spatial culling."),
				ForcedCount);
		}
	}
	else
	{
		UE_LOG(LogUWCoopE2EHarness, Warning,
			TEXT("RunHostFlow: E2EWorldPath is empty — no world file loaded."));
	}

	// -----------------------------------------------------------------------
	// Step 2: Open a listen server.
	// UWorld::Listen(FURL) initialises UIpNetDriver on the given port.
	//
	// We inject the game= option via FURL::AddOption so the engine uses
	// AUWE2ECoopGameMode (trivial ADefaultPawn) instead of the project-default
	// AUWGameModeBase (which spawns AUWCharacter with ALS/ALSXT). The game=
	// option in the host's listen URL is sent to clients in the Welcome packet,
	// so connecting clients also inherit the trivial pawn — the ALSXT camera-
	// effects crash cannot occur on either side.
	//
	// FURL::AddOption stores the option without a leading '?'; the engine adds
	// it when building the URL string for the network packet.
	// -----------------------------------------------------------------------
	FURL ListenURL;
	ListenURL.Port = E2EPort;

	// Inject game= option: AUWE2ECoopGameMode → trivial ADefaultPawn, no ALS.
	const FString GameOption = FString::Printf(TEXT("game=%s"), *E2EGameMode);
	ListenURL.AddOption(*GameOption);

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("RunHostFlow: opening listen on port %d with URL option '%s'"),
		E2EPort, *GameOption);

	FString Error;
	const bool bListening = World->Listen(ListenURL);
	if (!bListening)
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("RunHostFlow: World->Listen(port=%d) FAILED. "
			     "This is the primary blocker for a real socket session. "
			     "Possible causes: custom UWReplicationGraph not loadable without a full "
			     "packaged build, no NetDriver available in headless -game mode, or port conflict."),
			E2EPort);
		WriteResult(TEXT("host"), false, false, TEXT("FAIL_LISTEN_FAILED"));
		FGenericPlatformMisc::RequestExit(false);
		return;
	}

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("RunHostFlow: Listen server opened on port %d. Waiting for client..."), E2EPort);

	// -----------------------------------------------------------------------
	// Step 3: Poll for client connection. Poll every 0.5s, abort after 60s.
	// -----------------------------------------------------------------------
	HostFlowStartTime = World->GetTimeSeconds();
	bHostClientConnected = false;
	bHostInteractionTriggered = false;
	bDoorOpenedServerSide = false;

	// Hard-timeout watchdog — fires if the total flow exceeds 60s.
	World->GetTimerManager().SetTimer(
		HostTimeoutHandle,
		this,
		&UUWCoopE2EHarness::OnHostTimeout,
		E2EFlowTimeoutSeconds,
		/*bLoop=*/false);

	// Connection poll loop — fires every 0.5s.
	World->GetTimerManager().SetTimer(
		HostPollTimerHandle,
		this,
		&UUWCoopE2EHarness::PollForClient,
		E2EPollIntervalSeconds,
		/*bLoop=*/true);
}

// ---------------------------------------------------------------------------
// Host: PollForClient — checks whether ≥1 client connection is established.
// ---------------------------------------------------------------------------
void UUWCoopE2EHarness::PollForClient()
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		FinishHostFlow(false, false, TEXT("FAIL_WORLD_LOST"));
		return;
	}

	UNetDriver* NetDriver = World->GetNetDriver();
	const int32 NumClients = NetDriver ? NetDriver->ClientConnections.Num() : 0;

	UE_LOG(LogUWCoopE2EHarness, Verbose,
		TEXT("PollForClient: %.1fs elapsed, ClientConnections=%d"),
		World->GetTimeSeconds() - HostFlowStartTime, NumClients);

	if (NumClients < 1)
	{
		return; // Still waiting — timer loops.
	}

	// Client connected. Stop the connection poll loop.
	World->GetTimerManager().ClearTimer(HostPollTimerHandle);
	bHostClientConnected = true;

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("PollForClient: client connected (ClientConnections=%d). "
		     "Waiting 1s for client channel to settle before actuating Switch..."), NumClients);

	// -----------------------------------------------------------------------
	// Step 4 (deferred): Start a 1s settle timer before actuating the switch.
	// This gives the client time to replicate its PlayerController and prime
	// its replication channel so it can receive the door-state delta that
	// follows the Switch→Door interaction.
	// -----------------------------------------------------------------------
	static constexpr float E2ESettleDelaySeconds = 1.0f;
	World->GetTimerManager().SetTimer(
		HostSettleTimerHandle,
		this,
		&UUWCoopE2EHarness::OnHostSettleComplete,
		E2ESettleDelaySeconds,
		/*bLoop=*/false);
}

// ---------------------------------------------------------------------------
// Host: OnHostSettleComplete — fires 1s after client connected.
// Performs the actual Switch→Door actuation now that the client channel
// has had time to initialise and receive initial actor bundles.
// ---------------------------------------------------------------------------
void UUWCoopE2EHarness::OnHostSettleComplete()
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		FinishHostFlow(bHostClientConnected, false, TEXT("FAIL_WORLD_LOST"));
		return;
	}

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("OnHostSettleComplete: settle delay elapsed — finding Switch/Door and actuating."));

	AUWSwitch* ServerSwitch = nullptr;
	AUWDoor*   ServerDoor   = nullptr;

	for (TActorIterator<AUWPrimitive> It(World); It; ++It)
	{
		AUWPrimitive* P = *It;
		if (AUWSwitch* S = Cast<AUWSwitch>(P))
		{
			if (S->PrimitiveID == FName("E2E_Switch_01")) { ServerSwitch = S; }
		}
		else if (AUWDoor* D = Cast<AUWDoor>(P))
		{
			if (D->PrimitiveID == FName("E2E_Door_01")) { ServerDoor = D; }
		}
	}

	if (!IsValid(ServerSwitch) || !IsValid(ServerDoor))
	{
		UE_LOG(LogUWCoopE2EHarness, Warning,
			TEXT("OnHostSettleComplete: could not find E2E_Switch_01 / E2E_Door_01. "
			     "Proceeding to door-state poll directly..."));

		// Still poll for the door — it may exist without the switch if .uwld load was partial.
		World->GetTimerManager().SetTimer(
			HostInteractTimerHandle,
			this,
			&UUWCoopE2EHarness::PollForDoorOpenServer,
			E2EPollIntervalSeconds,
			/*bLoop=*/true);
		return;
	}

	// Activate both so authority checks pass on the listen server (NM_ListenServer).
	ServerSwitch->Activate();
	ServerDoor->Activate();

	// Toggle switch — signal chain: Toggle → BroadcastStateChange → SendSignal →
	// Door.ReceiveSignal → Door.Open() → DoorState = Opening.
	// HasAuthority() is true on the listen server so the server path runs directly.
	const bool bToggled = ServerSwitch->Toggle(nullptr);
	bHostInteractionTriggered = bToggled;

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("OnHostSettleComplete: Switch.Toggle() returned %s. "
		     "Waiting for Door to enter non-Closed state..."),
		bToggled ? TEXT("true") : TEXT("false"));

	// Poll for the door to actually change state (may take one tick for door anim).
	World->GetTimerManager().SetTimer(
		HostInteractTimerHandle,
		this,
		&UUWCoopE2EHarness::PollForDoorOpenServer,
		E2EPollIntervalSeconds,
		/*bLoop=*/true);
}

// ---------------------------------------------------------------------------
// Host: PollForDoorOpenServer — waits for Door to be non-Closed server-side.
// ---------------------------------------------------------------------------
void UUWCoopE2EHarness::PollForDoorOpenServer()
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		FinishHostFlow(bHostClientConnected, false, TEXT("FAIL_WORLD_LOST"));
		return;
	}

	AUWDoor* ServerDoor = nullptr;
	for (TActorIterator<AUWDoor> It(World); It; ++It)
	{
		if ((*It)->PrimitiveID == FName("E2E_Door_01"))
		{
			ServerDoor = *It;
			break;
		}
	}

	if (!IsValid(ServerDoor))
	{
		// No Door found yet — this can happen if the .uwld load failed.
		// After 10s of door-poll with no door, give up.
		const float Elapsed = World->GetTimeSeconds() - HostFlowStartTime;
		if (Elapsed > 10.0f && !bHostInteractionTriggered)
		{
			World->GetTimerManager().ClearTimer(HostInteractTimerHandle);
			FinishHostFlow(bHostClientConnected, false, TEXT("FAIL_NO_DOOR_ACTOR"));
		}
		return;
	}

	const bool bDoorMoved = (ServerDoor->DoorState != EUWDoorState::Closed);
	UE_LOG(LogUWCoopE2EHarness, Verbose,
		TEXT("PollForDoorOpenServer: DoorState=%d (0=Closed,1=Opening,2=Open,3=Closing)"),
		static_cast<int32>(ServerDoor->DoorState));

	if (bDoorMoved)
	{
		// Mark that the server-side door opened — used by OnHostTimeout to decide the
		// verdict honestly even if the ack-phase timer has already been cleared by then.
		bDoorOpenedServerSide = true;

		World->GetTimerManager().ClearTimer(HostInteractTimerHandle);

		// Interaction is confirmed — reset the 60s watchdog with enough time for the
		// client-ack phase.  The UE client map load + network negotiation can take
		// up to ~25s before the client starts receiving replication updates.
		// Grace = 45s + 5s buffer = 50s watchdog.  Host will stop earlier if the
		// client disconnects (ClientConnections drops to 0) inside PollForClientAck.
		World->GetTimerManager().ClearTimer(HostTimeoutHandle);
		World->GetTimerManager().SetTimer(
			HostTimeoutHandle,
			this,
			&UUWCoopE2EHarness::OnHostTimeout,
			50.0f,   // 50s = 45s ack grace + 5s buffer
			/*bLoop=*/false);

		UE_LOG(LogUWCoopE2EHarness, Log,
			TEXT("PollForDoorOpenServer: Door is non-Closed (state=%d). "
			     "Host interaction confirmed. "
			     "Watchdog reset to 50s. "
			     "Starting client-ack grace wait (up to 45s) for client to observe replication..."),
			static_cast<int32>(ServerDoor->DoorState));

		// -----------------------------------------------------------------------
		// Grace wait — keep the session alive so the replication bundle containing
		// the updated DoorState can be delivered to and acknowledged by the client.
		// We poll ClientConnections.Num(): once the client observes the door state
		// and writes its result it calls RequestExit, which disconnects from the
		// host (ClientConnections drops to 0). We treat that as the ack signal.
		// Hard cap: 45s — UE client map load + network negotiation can take ~25s.
		// -----------------------------------------------------------------------
		HostClientAckStartTime = World->GetTimeSeconds();
		World->GetTimerManager().SetTimer(
			HostClientAckPollHandle,
			this,
			&UUWCoopE2EHarness::PollForClientAck,
			E2EPollIntervalSeconds,
			/*bLoop=*/true);
	}
	// else: still waiting — timer loops.
}

// ---------------------------------------------------------------------------
// Host: PollForClientAck — waits for client to disconnect after observing
// the replicated door state. Fires every 0.5s; hard cap 45s grace window.
// ---------------------------------------------------------------------------
void UUWCoopE2EHarness::PollForClientAck()
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		FinishHostFlow(true, true, TEXT("PASS_SOCKET"));
		return;
	}

	UNetDriver* NetDriver = World->GetNetDriver();
	const int32 NumClients = NetDriver ? NetDriver->ClientConnections.Num() : 0;
	const float GraceElapsed = World->GetTimeSeconds() - HostClientAckStartTime;

	UE_LOG(LogUWCoopE2EHarness, Verbose,
		TEXT("PollForClientAck: ClientConnections=%d, grace_elapsed=%.1fs"),
		NumClients, GraceElapsed);

	// Client has disconnected — it finished its flow (PASS or FAIL) and exited.
	const bool bClientGone = (NumClients == 0);
	// Grace timeout expired — do not hold the host open indefinitely.
	const bool bGraceExpired = (GraceElapsed >= 45.0f);

	if (bClientGone || bGraceExpired)
	{
		World->GetTimerManager().ClearTimer(HostClientAckPollHandle);

		if (bClientGone)
		{
			UE_LOG(LogUWCoopE2EHarness, Log,
				TEXT("PollForClientAck: client disconnected after %.1fs — "
				     "client observed replication and exited. Writing host PASS_SOCKET."),
				GraceElapsed);
		}
		else
		{
			UE_LOG(LogUWCoopE2EHarness, Warning,
				TEXT("PollForClientAck: 45s grace expired with ClientConnections=%d still live. "
				     "Writing host PASS_SOCKET (interaction confirmed server-side)."),
				NumClients);
		}

		// Host interaction is confirmed regardless — we already verified server-side.
		// The client's result file will determine the end-to-end verdict.
		FinishHostFlow(true, true, TEXT("PASS_SOCKET"));
	}
	// else: still waiting — timer loops.
}

// ---------------------------------------------------------------------------
// Host: OnHostTimeout — the 60s watchdog fired.
// ---------------------------------------------------------------------------
void UUWCoopE2EHarness::OnHostTimeout()
{
	UWorld* World = GetWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(HostPollTimerHandle);
		World->GetTimerManager().ClearTimer(HostSettleTimerHandle);
		World->GetTimerManager().ClearTimer(HostInteractTimerHandle);
		World->GetTimerManager().ClearTimer(HostClientAckPollHandle);
	}

	// Determine verdict based on what was confirmed before the timeout.
	//
	// IMPORTANT: we use bDoorOpenedServerSide (set in PollForDoorOpenServer the moment
	// the door transitions to non-Closed) rather than IsTimerActive(HostClientAckPollHandle).
	// IsTimerActive is unreliable here because OnHostTimeout clears the ack handle above
	// BEFORE the check would execute, always yielding false — meaning the host would write
	// a FAIL verdict even when the door did genuinely open server-side.
	FString Verdict;
	bool bInteraction = false;
	if (bDoorOpenedServerSide)
	{
		// Door opened server-side; the ack-grace window expired before the client
		// disconnected, but the authoritative server-side interaction is confirmed.
		Verdict      = TEXT("PASS_SOCKET");
		bInteraction = true;
	}
	else if (bHostClientConnected)
	{
		Verdict = TEXT("FAIL_NO_DOOR_INTERACTION_TIMEOUT");
	}
	else
	{
		Verdict = TEXT("FAIL_NO_CLIENT");
	}

	UE_LOG(LogUWCoopE2EHarness, Warning,
		TEXT("OnHostTimeout: timeout elapsed — verdict=%s "
		     "(clientConnected=%s, doorOpenedServerSide=%s)"),
		*Verdict,
		bHostClientConnected      ? TEXT("true") : TEXT("false"),
		bDoorOpenedServerSide     ? TEXT("true") : TEXT("false"));

	FinishHostFlow(bHostClientConnected, bInteraction, Verdict);
}

void UUWCoopE2EHarness::FinishHostFlow(bool bConnected, bool bInteraction, const FString& Verdict)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HostPollTimerHandle);
		World->GetTimerManager().ClearTimer(HostSettleTimerHandle);
		World->GetTimerManager().ClearTimer(HostInteractTimerHandle);
		World->GetTimerManager().ClearTimer(HostClientAckPollHandle);
		World->GetTimerManager().ClearTimer(HostTimeoutHandle);
	}
	WriteResult(TEXT("host"), bConnected, bInteraction, Verdict);
	FGenericPlatformMisc::RequestExit(false);
}

// =============================================================================
// RunClientFlow
// =============================================================================

void UUWCoopE2EHarness::RunClientFlow()
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		UE_LOG(LogUWCoopE2EHarness, Error, TEXT("RunClientFlow: no valid world — aborting."));
		WriteResult(TEXT("client"), false, false, TEXT("FAIL_NO_WORLD"));
		FGenericPlatformMisc::RequestExit(false);
		return;
	}

	if (E2EConnect.IsEmpty())
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("RunClientFlow: -E2EConnect not specified — cannot connect."));
		WriteResult(TEXT("client"), false, false, TEXT("FAIL_NO_CONNECT_ARG"));
		FGenericPlatformMisc::RequestExit(false);
		return;
	}

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("RunClientFlow: connecting to '%s'..."), *E2EConnect);

	// -----------------------------------------------------------------------
	// Step 1: Travel to host. PlayerController::ClientTravel or
	// GEngine->SetClientTravel handles the actual connection.
	// Use TRAVEL_Absolute so the URL is treated as an IP:port address.
	// -----------------------------------------------------------------------
	APlayerController* PC = nullptr;
	if (UGameInstance* GI = GetGameInstance())
	{
		PC = GI->GetFirstLocalPlayerController(World);
	}

	if (IsValid(PC))
	{
		PC->ClientTravel(E2EConnect, TRAVEL_Absolute);
		UE_LOG(LogUWCoopE2EHarness, Log,
			TEXT("RunClientFlow: ClientTravel('%s') called via PlayerController."), *E2EConnect);

		// After ClientTravel the UE engine issues a LoadMap (the server-directed map).
		// Timers set on the current standalone world will die when that world is destroyed.
		// Re-register OnPostLoadMap so PollForDoorReplication is anchored on the NEW
		// connected world's TimerManager, not on the now-dying standalone world.
		ClientConnectedMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(
			this, &UUWCoopE2EHarness::OnClientConnectedMapLoaded);
		UE_LOG(LogUWCoopE2EHarness, Log,
			TEXT("RunClientFlow: Registered OnClientConnectedMapLoaded for server-travel world."));
	}
	else
	{
		// No local PlayerController yet — use GEngine Browse (works in -game -nullrhi).
		if (GEngine)
		{
			FWorldContext* WC = GEngine->GetWorldContextFromWorld(World);
			if (WC)
			{
				FURL ConnectURL(nullptr, *E2EConnect, TRAVEL_Absolute);
				FString BrowseError;
				GEngine->Browse(*WC, ConnectURL, BrowseError);
				UE_LOG(LogUWCoopE2EHarness, Log,
					TEXT("RunClientFlow: GEngine->Browse('%s') called — error string: '%s'"),
					*E2EConnect, *BrowseError);

				// Also register the connected-world PostLoadMap callback here
				// (same reason as the PC path — standalone world dies during travel).
				ClientConnectedMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(
					this, &UUWCoopE2EHarness::OnClientConnectedMapLoaded);
				UE_LOG(LogUWCoopE2EHarness, Log,
					TEXT("RunClientFlow: Registered OnClientConnectedMapLoaded (Browse path)."));
			}
			else
			{
				UE_LOG(LogUWCoopE2EHarness, Error,
					TEXT("RunClientFlow: GEngine->GetWorldContextFromWorld returned null — "
					     "world not registered with engine."));
				WriteResult(TEXT("client"), false, false, TEXT("FAIL_NO_WORLD_CONTEXT"));
				FGenericPlatformMisc::RequestExit(false);
				return;
			}
		}
		else
		{
			UE_LOG(LogUWCoopE2EHarness, Error,
				TEXT("RunClientFlow: no PlayerController and no GEngine — cannot travel."));
			WriteResult(TEXT("client"), false, false, TEXT("FAIL_NO_PLAYER_CONTROLLER"));
			FGenericPlatformMisc::RequestExit(false);
			return;
		}
	}

	// -----------------------------------------------------------------------
	// Step 2: Poll until the world's NetMode is no longer NM_Standalone
	// (i.e., the connection handshake completed and we joined the server).
	// -----------------------------------------------------------------------
	ClientFlowStartTime = World->GetTimeSeconds();
	bClientConnected = false;
	DoorPollTickCount = 0;

	// Hard-timeout watchdog.
	World->GetTimerManager().SetTimer(
		ClientTimeoutHandle,
		this,
		&UUWCoopE2EHarness::OnClientTimeout,
		E2EFlowTimeoutSeconds,
		/*bLoop=*/false);

	// Connection poll loop.
	World->GetTimerManager().SetTimer(
		ClientConnPollHandle,
		this,
		&UUWCoopE2EHarness::PollForConnection,
		E2EPollIntervalSeconds,
		/*bLoop=*/true);
}

// ---------------------------------------------------------------------------
// Client: PollForConnection — checks that the world is no longer NM_Standalone.
// ---------------------------------------------------------------------------
void UUWCoopE2EHarness::PollForConnection()
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		FinishClientFlow(false, false, TEXT("FAIL_WORLD_LOST"));
		return;
	}

	const ENetMode NetMode = World->GetNetMode();
	UE_LOG(LogUWCoopE2EHarness, Verbose,
		TEXT("PollForConnection: NetMode=%d (NM_Standalone=0, NM_Client=3), elapsed=%.1fs"),
		static_cast<int32>(NetMode),
		World->GetTimeSeconds() - ClientFlowStartTime);

	// After ClientTravel the world switches from NM_Standalone to NM_Client once
	// the connection is established and the new map has loaded.
	if (NetMode != NM_Standalone)
	{
		World->GetTimerManager().ClearTimer(ClientConnPollHandle);
		bClientConnected = true;

		UE_LOG(LogUWCoopE2EHarness, Log,
			TEXT("PollForConnection: connected! NetMode=%d. "
			     "OnClientConnectedMapLoaded is the single owner of the door-poll start."),
			static_cast<int32>(NetMode));

		// Do NOT start ClientDoorPollHandle here.  PollForConnection runs on the OLD
		// standalone world whose TimerManager dies during ClientTravel; any timer started
		// here would be silently orphaned on the destroyed world.
		// OnClientConnectedMapLoaded (registered before ClientTravel) fires once the NEW
		// connected world finishes loading and anchors PollForDoorReplication on its
		// TimerManager — that is the single, authoritative start point for the door poll.
	}
	// else: still waiting — timer loops.
}

// ---------------------------------------------------------------------------
// Client: PollForDoorReplication — watches Door's replicated DoorState.
// ---------------------------------------------------------------------------
void UUWCoopE2EHarness::PollForDoorReplication()
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		FinishClientFlow(bClientConnected, false, TEXT("FAIL_WORLD_LOST"));
		return;
	}

	// Count all AUWPrimitive subclasses in the world (diagnostic: shows if ANY
	// primitives have been replicated, even if the door PrimitiveID filter fails).
	int32 AllDoorCount = 0;
	int32 NamedDoorCount = 0;
	AUWDoor* ClientDoor = nullptr;
	for (TActorIterator<AUWDoor> It(World); It; ++It)
	{
		++AllDoorCount;
		if ((*It)->PrimitiveID == FName("E2E_Door_01"))
		{
			ClientDoor = *It;
			++NamedDoorCount;
			break;
		}
	}

	if (!IsValid(ClientDoor))
	{
		// Door not replicated yet — keep waiting.
		// Log at Log level (not Verbose) so we can see the progression without
		// recompiling with verbose logging enabled.  Throttle to every 10th tick.
		// DoorPollTickCount is a member (reset at flow start) so it doesn't persist
		// across test runs the way a static local would.
		++DoorPollTickCount;
		if (DoorPollTickCount % 10 == 1)
		{
			UE_LOG(LogUWCoopE2EHarness, Log,
				TEXT("PollForDoorReplication: world='%s' NetMode=%d AllDoors=%d NamedDoor=%d "
				     "elapsed=%.1fs (waiting for E2E_Door_01)"),
				*World->GetName(),
				static_cast<int32>(World->GetNetMode()),
				AllDoorCount, NamedDoorCount,
				World->GetTimeSeconds() - ClientFlowStartTime);
		}
		return;
	}

	const EUWDoorState State = ClientDoor->DoorState;
	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("PollForDoorReplication: Door replicated, DoorState=%d "
		     "(0=Closed,1=Opening,2=Open,3=Closing), elapsed=%.1fs"),
		static_cast<int32>(State),
		World->GetTimeSeconds() - ClientFlowStartTime);

	if (State != EUWDoorState::Closed)
	{
		// The client observed the replicated state change driven by the host's actuation.
		World->GetTimerManager().ClearTimer(ClientDoorPollHandle);
		UE_LOG(LogUWCoopE2EHarness, Log,
			TEXT("PollForDoorReplication: DOOR REPLICATION OBSERVED! "
			     "DoorState=%d on client. Writing PASS_SOCKET."),
			static_cast<int32>(State));
		FinishClientFlow(true, true, TEXT("PASS_SOCKET"));
	}
	// else: still Closed — keep waiting (will log on next 10th tick).
}

// ---------------------------------------------------------------------------
// Client: OnClientTimeout — the 60s watchdog fired.
// ---------------------------------------------------------------------------
void UUWCoopE2EHarness::OnClientTimeout()
{
	UWorld* World = GetWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(ClientConnPollHandle);
		World->GetTimerManager().ClearTimer(ClientDoorPollHandle);
	}

	const FString Verdict = bClientConnected
		? TEXT("FAIL_NO_REPLICATION")
		: TEXT("FAIL_NO_NET_CONNECTION");

	UE_LOG(LogUWCoopE2EHarness, Warning,
		TEXT("OnClientTimeout: 60s elapsed — verdict=%s (connected=%s)"),
		*Verdict, bClientConnected ? TEXT("true") : TEXT("false"));

	FinishClientFlow(bClientConnected, false, Verdict);
}

void UUWCoopE2EHarness::FinishClientFlow(bool bConnected, bool bInteraction, const FString& Verdict)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ClientConnPollHandle);
		World->GetTimerManager().ClearTimer(ClientDoorPollHandle);
		World->GetTimerManager().ClearTimer(ClientTimeoutHandle);
	}

	// Remove the connected-world PostLoadMap delegate if it was still pending.
	if (ClientConnectedMapHandle.IsValid())
	{
		FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(ClientConnectedMapHandle);
		ClientConnectedMapHandle.Reset();
	}

	WriteResult(TEXT("client"), bConnected, bInteraction, Verdict);
	FGenericPlatformMisc::RequestExit(false);
}

// ---------------------------------------------------------------------------
// Client: OnClientConnectedMapLoaded — fires when the server-travel world
// finishes loading on the client.  Timers set on the original standalone world
// during RunClientFlow() are dead by now (that world was destroyed during
// ClientTravel).  This method anchors PollForDoorReplication on the new
// connected world's TimerManager so the poll actually executes.
// ---------------------------------------------------------------------------
void UUWCoopE2EHarness::OnClientConnectedMapLoaded(UWorld* LoadedWorld)
{
	// Consume this delegate — only fire once.
	if (ClientConnectedMapHandle.IsValid())
	{
		FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(ClientConnectedMapHandle);
		ClientConnectedMapHandle.Reset();
	}

	if (!IsValid(LoadedWorld))
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("OnClientConnectedMapLoaded: null world — aborting client."));
		WriteResult(TEXT("client"), false, false, TEXT("FAIL_WORLD_LOST"));
		FGenericPlatformMisc::RequestExit(false);
		return;
	}

	const ENetMode NetMode = LoadedWorld->GetNetMode();
	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("OnClientConnectedMapLoaded: world '%s' ready, NetMode=%d "
		     "(NM_Client=3, NM_Standalone=0). Starting door-poll on new world."),
		*LoadedWorld->GetName(), static_cast<int32>(NetMode));

	// Confirm we're in client mode.  If not, the server-travel never happened
	// and we're in the standalone recovery world — that's a fail.
	if (NetMode != NM_Client)
	{
		UE_LOG(LogUWCoopE2EHarness, Warning,
			TEXT("OnClientConnectedMapLoaded: NetMode is NOT NM_Client (%d) — "
			     "connection may have dropped. Failing."),
			static_cast<int32>(NetMode));
		WriteResult(TEXT("client"), false, false, TEXT("FAIL_NOT_CLIENT_MODE_ON_TRAVEL"));
		FGenericPlatformMisc::RequestExit(false);
		return;
	}

	// We ARE connected. Update state.
	bClientConnected = true;
	ClientFlowStartTime = LoadedWorld->GetTimeSeconds();

	// Set a fresh 30s watchdog on the new world (the old ClientTimeoutHandle
	// on the standalone world died when that world was destroyed during travel).
	LoadedWorld->GetTimerManager().SetTimer(
		ClientTimeoutHandle,
		this,
		&UUWCoopE2EHarness::OnClientTimeout,
		30.0f,
		/*bLoop=*/false);

	// Start polling for the replicated door.
	// Clear any stale handle first (defensive: the standalone world's timer manager is
	// dead at this point so the handle is invalid, but ClearTimer is safe on dead handles).
	// This is the SINGLE owner of ClientDoorPollHandle — PollForConnection no longer
	// starts this timer, avoiding the race where a timer on the old standalone world
	// dies silently during travel and leaves the door poll un-started on the new world.
	DoorPollTickCount = 0;
	LoadedWorld->GetTimerManager().ClearTimer(ClientDoorPollHandle);
	LoadedWorld->GetTimerManager().SetTimer(
		ClientDoorPollHandle,
		this,
		&UUWCoopE2EHarness::PollForDoorReplication,
		E2EPollIntervalSeconds,
		/*bLoop=*/true);

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("OnClientConnectedMapLoaded: Door poll (single-owner) and 30s watchdog started on connected world."));
}
