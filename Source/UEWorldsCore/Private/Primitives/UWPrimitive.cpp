// Copyright NALWorlds Team. All Rights Reserved.

#include "Primitives/UWPrimitive.h"
#include "Core/UWSubsystem.h"
#include "Core/UWReplicationMacros.h"
#include "Net/Core/PushModel/PushModel.h"
#include "Core/UWSignalBus.h"
#include "Core/UWSignalDepth.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "Conditions/UWCondition.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "UEWorldsCore.h"

// =====================================================================================
// Per-PlayerController token-bucket rate limiter for ServerSendSignal RPC.
// Refill 100 tokens/sec, max 200. Static (process-local) to avoid persisting across maps.
// =====================================================================================
namespace UWSignalRateLimit
{
	struct FState
	{
		double LastRefillTime = 0.0;
		float Tokens = 200.0f;
	};

	static constexpr float MaxTokens = 200.0f;
	static constexpr float RefillPerSecond = 100.0f;

	static TMap<TWeakObjectPtr<APlayerController>, FState>& GetStateMap()
	{
		static TMap<TWeakObjectPtr<APlayerController>, FState> Map;
		return Map;
	}

	/** Try to consume 1 token for PC. Returns true on success, false when rate-limited. */
	static bool TryConsume(APlayerController* PC)
	{
		if (!PC) { return true; } // Server-side / unowned: no rate limiting needed.

		auto& Map = GetStateMap();
		FState& S = Map.FindOrAdd(TWeakObjectPtr<APlayerController>(PC));

		const double Now = FPlatformTime::Seconds();
		if (S.LastRefillTime == 0.0)
		{
			S.LastRefillTime = Now;
		}
		const double Elapsed = Now - S.LastRefillTime;
		if (Elapsed > 0.0)
		{
			S.Tokens = FMath::Min(MaxTokens, S.Tokens + static_cast<float>(Elapsed) * RefillPerSecond);
			S.LastRefillTime = Now;
		}

		// Opportunistically prune dead entries when the table gets large.
		if (Map.Num() > 256)
		{
			for (auto It = Map.CreateIterator(); It; ++It)
			{
				if (!It.Key().IsValid()) { It.RemoveCurrent(); }
			}
		}

		if (S.Tokens >= 1.0f)
		{
			S.Tokens -= 1.0f;
			return true;
		}
		return false;
	}
}

// Static trust-check delegate — bound by UWSocial module, consumed here
FUWTrustCheckDelegate AUWPrimitive::OnTrustCheck;

AUWPrimitive::AUWPrimitive()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	CurrentState = EUWPrimitiveState::Inactive;
}

bool AUWPrimitive::ValidateCallerAuthority() const
{
	const UWorld* World = GetWorld();
	const ENetMode NetMode = World ? World->GetNetMode() : NM_Standalone;

	// SECURITY: If no explicit owner / authority is set, behavior must depend on NetMode.
	// Old code returned true unconditionally — that meant in MP, any client could
	// drive any level-placed primitive. We now:
	//   - Allow free use in single-player (NM_Standalone)
	//   - In server contexts, only allow if MinTrustRank == 0 (open primitive).
	//     Trust-gated primitives must go through the spawn flow.
	if (!AuthorityPlayerId.IsValid() && !OwningPlayerId.IsValid())
	{
		if (NetMode == NM_Standalone)
		{
			return true;
		}

		if (NetMode == NM_DedicatedServer || NetMode == NM_ListenServer)
		{
			// Open (non-trust-gated) primitives are still freely controllable on the server.
			if (MinTrustRank <= 0)
			{
				return true;
			}
			// Trust-gated primitive without an owner: deny by default. The owning player
			// must claim authority via UWAuthorityComponent first.
			return false;
		}

		// Net client without ownership info — refuse.
		return false;
	}

	// On the server, resolve the calling client's UniqueNetId from the owning connection.
	// Server RPCs are always executed on the server, and GetOwner() on a replicated actor
	// returns the PlayerController that owns the connection that sent the RPC.
	const AActor* OwnerActor = GetOwner();
	const APlayerController* CallerPC = Cast<APlayerController>(OwnerActor);
	if (!CallerPC)
	{
		// If there's no owning player controller, this is a server-initiated call or
		// the primitive has no owning connection. Allow server-side calls.
		if (NetMode == NM_DedicatedServer || NetMode == NM_ListenServer)
		{
			// No controller = server-side call (e.g., from Lua, HTTP API, or game logic).
			// These are trusted.
			return true;
		}
		return false;
	}

	const APlayerState* CallerPS = CallerPC->GetPlayerState<APlayerState>();
	if (!CallerPS)
	{
		return false;
	}

	const FUniqueNetIdRepl& CallerNetId = CallerPS->GetUniqueId();
	if (!CallerNetId.IsValid())
	{
		return false;
	}

	// AuthorityPlayerId takes precedence (it can be transferred).
	// If it's set, the caller must match it. Otherwise, fall back to OwningPlayerId.
	if (AuthorityPlayerId.IsValid())
	{
		return CallerNetId == AuthorityPlayerId;
	}

	return CallerNetId == OwningPlayerId;
}

void AUWPrimitive::ClearConnections()
{
	if (ConnectedPrimitives.Num() > 0)
	{
		ConnectedPrimitives.Empty();
		MARK_PROPERTY_DIRTY_FROM_NAME(AUWPrimitive, ConnectedPrimitives, this);
	}
}

void AUWPrimitive::BeginPlay()
{
	Super::BeginPlay();

	// Auto-generate PrimitiveID on server if not set by the designer.
	// Two strategies ensure stability and uniqueness:
	//   1. Level-placed actors → deterministic ID from actor label (stable across loads/saves)
	//   2. Runtime-spawned actors → GUID-based ID (unique across PIE, MP, restarts)
	// Only the authority generates IDs; clients receive them via COND_InitialOnly replication.
	if (HasAuthority() && PrimitiveID.IsNone())
	{
		if (bNetStartup)
		{
			// Level-placed actor: deterministic ID from actor FName (stable within a map).
			// bNetStartup is true for actors that existed when the level loaded — exactly
			// the set placed in the editor. Their FName (e.g. "UWDoor_42") is unique
			// per level and stable across loads, PIE restarts, and server reboots.
			PrimitiveID = FName(*FString::Printf(TEXT("UWP_%s_%s"),
				*GetClass()->GetName(), *GetFName().ToString()));
		}
		else
		{
			// Runtime-spawned: full 32-char hex GUID for guaranteed uniqueness across
			// PIE sessions, dedicated servers, and multiplayer.
			const FString GuidStr = FGuid::NewGuid().ToString(EGuidFormats::Digits);
			PrimitiveID = FName(*FString::Printf(TEXT("UWP_%s_%s"),
				*GetClass()->GetName(), *GuidStr));
		}

		MARK_PROPERTY_DIRTY_FROM_NAME(AUWPrimitive, PrimitiveID, this);
	}

	// Register with subsystem
	if (UUWSubsystem* Subsystem = GetSubsystem())
	{
		Subsystem->RegisterPrimitive(this);
	}

	// Auto-subscribe to signal channels via SignalBus
	if (!SignalChannels.IsEmpty())
	{
		if (UWorld* World = GetWorld())
		{
			if (UUWSignalBus* Bus = World->GetSubsystem<UUWSignalBus>())
			{
				for (const FGameplayTag& Tag : SignalChannels)
				{
					Bus->Subscribe(this, Tag);
				}
			}
		}
	}
}

void AUWPrimitive::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Unsubscribe from signal bus
	if (UWorld* World = GetWorld())
	{
		if (UUWSignalBus* Bus = World->GetSubsystem<UUWSignalBus>())
		{
			Bus->UnsubscribeAll(this);
		}
	}

	// Unregister from subsystem
	if (UUWSubsystem* Subsystem = GetSubsystem())
	{
		Subsystem->UnregisterPrimitive(this);
	}

	Super::EndPlay(EndPlayReason);
}

void AUWPrimitive::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	FDoRepLifetimeParams Params;
	Params.bIsPushBased = true;
	Params.Condition = COND_None;
	DOREPLIFETIME_WITH_PARAMS_FAST(AUWPrimitive, CurrentState, Params);
	DOREPLIFETIME_WITH_PARAMS_FAST(AUWPrimitive, OwningPlayerId, Params);
	DOREPLIFETIME_WITH_PARAMS_FAST(AUWPrimitive, AuthorityPlayerId, Params);
	DOREPLIFETIME_WITH_PARAMS_FAST(AUWPrimitive, OrphanPolicy, Params);

	// Identity and signal channels — set at level load, truly immutable at runtime
	FDoRepLifetimeParams InitialOnlyParams;
	InitialOnlyParams.bIsPushBased = true;
	InitialOnlyParams.Condition = COND_InitialOnly;
	DOREPLIFETIME_WITH_PARAMS_FAST(AUWPrimitive, PrimitiveID, InitialOnlyParams);
	DOREPLIFETIME_WITH_PARAMS_FAST(AUWPrimitive, SignalChannels, InitialOnlyParams);

	// Connections can change at runtime (via Lua uw.connect / HTTP API),
	// so they must always replicate to late-joining clients.
	DOREPLIFETIME_WITH_PARAMS_FAST(AUWPrimitive, ConnectedPrimitives, Params);
}

void AUWPrimitive::Activate()
{
	if (!HasAuthority())
	{
		ServerActivate();
		return;
	}

	if (CurrentState == EUWPrimitiveState::Disabled)
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Cannot activate disabled primitive: %s"), *GetName());
		return;
	}

	if (CurrentState == EUWPrimitiveState::Active)
	{
		return;
	}

	UW_SET_REPLICATED(AUWPrimitive, this, CurrentState, EUWPrimitiveState::Active);
	OnStateChanged.Broadcast(this, CurrentState);
	K2_OnActivated();

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive activated: %s"), *PrimitiveID.ToString());
}

void AUWPrimitive::ServerActivate_Implementation()
{
	if (!ValidateCallerAuthority())
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Unauthorized ServerActivate attempt on %s"), *GetName());
		return;
	}
	Activate();
}

void AUWPrimitive::Deactivate()
{
	if (!HasAuthority())
	{
		ServerDeactivate();
		return;
	}

	if (CurrentState == EUWPrimitiveState::Disabled)
	{
		return;
	}

	if (CurrentState == EUWPrimitiveState::Inactive)
	{
		return;
	}

	UW_SET_REPLICATED(AUWPrimitive, this, CurrentState, EUWPrimitiveState::Inactive);
	OnStateChanged.Broadcast(this, CurrentState);
	K2_OnDeactivated();

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive deactivated: %s"), *PrimitiveID.ToString());
}

void AUWPrimitive::ServerDeactivate_Implementation()
{
	if (!ValidateCallerAuthority())
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Unauthorized ServerDeactivate attempt on %s"), *GetName());
		return;
	}
	Deactivate();
}

void AUWPrimitive::Reset()
{
	if (!HasAuthority())
	{
		ServerReset();
		return;
	}

	UW_SET_REPLICATED(AUWPrimitive, this, CurrentState, EUWPrimitiveState::Inactive);
	OnStateChanged.Broadcast(this, CurrentState);
	K2_OnPrimitiveReset();

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive reset: %s"), *PrimitiveID.ToString());
}

void AUWPrimitive::ServerReset_Implementation()
{
	if (!ValidateCallerAuthority())
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Unauthorized ServerReset attempt on %s"), *GetName());
		return;
	}
	Reset();
}

void AUWPrimitive::Disable()
{
	if (!HasAuthority())
	{
		ServerDisable();
		return;
	}

	UW_SET_REPLICATED(AUWPrimitive, this, CurrentState, EUWPrimitiveState::Disabled);
	OnStateChanged.Broadcast(this, CurrentState);

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive disabled: %s"), *PrimitiveID.ToString());
}

void AUWPrimitive::ServerDisable_Implementation()
{
	if (!ValidateCallerAuthority())
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Unauthorized ServerDisable attempt on %s"), *GetName());
		return;
	}
	Disable();
}

bool AUWPrimitive::AddConnection(AUWPrimitive* Target)
{
	if (!Target || Target == this)
	{
		return false;
	}

	if (!HasAuthority())
	{
		ServerAddConnection(Target);
		return true; // Optimistic — server will validate
	}

	if (ConnectedPrimitives.Contains(Target))
	{
		return false;
	}

	if (MaxConnections > 0 && ConnectedPrimitives.Num() >= MaxConnections)
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("%s: Cannot add connection — max connections (%d) reached"), *GetName(), MaxConnections);
		return false;
	}

	ConnectedPrimitives.Add(Target);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWPrimitive, ConnectedPrimitives, this);
	return true;
}

void AUWPrimitive::ServerAddConnection_Implementation(AUWPrimitive* Target)
{
	if (!ValidateCallerAuthority())
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Unauthorized ServerAddConnection attempt on %s"), *GetName());
		return;
	}
	if (MaxConnections > 0 && ConnectedPrimitives.Num() >= MaxConnections)
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("%s: ServerAddConnection rejected — max connections (%d) reached"), *GetName(), MaxConnections);
		return;
	}
	AddConnection(Target);
}

bool AUWPrimitive::RemoveConnection(AUWPrimitive* Target)
{
	if (!Target)
	{
		return false;
	}

	if (!HasAuthority())
	{
		ServerRemoveConnection(Target);
		return true; // Optimistic
	}

	const int32 Removed = ConnectedPrimitives.Remove(Target);
	if (Removed > 0)
	{
		MARK_PROPERTY_DIRTY_FROM_NAME(AUWPrimitive, ConnectedPrimitives, this);
		return true;
	}
	return false;
}

void AUWPrimitive::ServerRemoveConnection_Implementation(AUWPrimitive* Target)
{
	if (!ValidateCallerAuthority())
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Unauthorized ServerRemoveConnection attempt on %s"), *GetName());
		return;
	}
	RemoveConnection(Target);
}

bool AUWPrimitive::HasConnection(AUWPrimitive* Target) const
{
	return Target && ConnectedPrimitives.Contains(Target);
}

void AUWPrimitive::SendSignal(FName SignalName, const FUWSignalPayload& Payload)
{
	// Signals must only fire on the authority (server/standalone).
	// Clients request signal dispatch via Server RPC including all payload fields.
	if (!HasAuthority())
	{
		// Convert TMap to parallel arrays for RPC (UHT does not support TMap in RPCs)
		TArray<FName> FloatKeys;
		TArray<float> FloatValues;
		for (const auto& Pair : Payload.CustomFloats)
		{
			FloatKeys.Add(Pair.Key);
			FloatValues.Add(Pair.Value);
		}
		TArray<FName> StringKeys;
		TArray<FString> StringValues;
		for (const auto& Pair : Payload.CustomStrings)
		{
			StringKeys.Add(Pair.Key);
			StringValues.Add(Pair.Value);
		}
		ServerSendSignal(SignalName, Payload.Value, Payload.bBoolValue, Payload.Location,
			Payload.RelatedActor, Payload.Tags, FloatKeys, FloatValues, StringKeys, StringValues);
		return;
	}

	if (UWSignal::GetVisitedSet().Contains(this) || UWSignal::GetDepth() >= UWSignal::MaxDepth)
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Signal cycle detected on %s (depth %d). Breaking loop."),
			*PrimitiveID.ToString(), UWSignal::GetDepth());
		return;
	}

	UWSignal::GetVisitedSet().Add(this);

	// RAII guard: increments depth, decrements + clears visited set on destruction.
	// Exception-safe — if any ReceiveSignal handler crashes, depth is always restored.
	UWSignal::FDepthGuard DepthGuard;

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive %s sending signal: %s"), *PrimitiveID.ToString(), *SignalName.ToString());

	for (AUWPrimitive* ConnectedPrimitive : ConnectedPrimitives)
	{
		if (ConnectedPrimitive)
		{
			if (UWSignal::GetDispatchCount() >= UWSignal::MaxDispatchesPerChain)
			{
				UE_LOG(LogUEWorldsCore, Warning,
					TEXT("Primitive %s: signal dispatch budget exhausted (%d/%d). Throttling fan-out."),
					*PrimitiveID.ToString(), UWSignal::GetDispatchCount(), UWSignal::MaxDispatchesPerChain);
				break;
			}
			UWSignal::GetDispatchCount()++;
			ConnectedPrimitive->ReceiveSignal(this, SignalName, Payload);
		}
	}

	// Emit a GameplayMessage so progression systems (quests, achievements)
	// can react to signal events without coupling to UWObjects directly.
	if (UWSignal::GetDepth() == 1)  // Only emit for top-level signals, not cascaded ones
	{
		if (UUWGameplayMessageSubsystem* MsgSys = UUWGameplayMessageSubsystem::Get(this))
		{
			FString ChannelStr = FString::Printf(TEXT("UW.Signal.%s"), *SignalName.ToString());
			FGameplayTag Channel = FGameplayTag::RequestGameplayTag(FName(*ChannelStr), false);
			if (Channel.IsValid())
			{
				FUWGameplayMessage Msg;
				Msg.Source = this;
				Msg.Target = Payload.RelatedActor;
				Msg.Value = Payload.Value;
				Msg.bFlag = Payload.bBoolValue;
				Msg.Location = Payload.Location;
				MsgSys->BroadcastMessage(Channel, Msg);
			}
		}
	}
}

void AUWPrimitive::BroadcastOnChannel(FGameplayTag Channel, const FUWSignalPayload& Payload)
{
	if (!Channel.IsValid())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (UUWSignalBus* Bus = World->GetSubsystem<UUWSignalBus>())
	{
		Bus->Broadcast(Channel, Payload);
	}
}

void AUWPrimitive::ServerSendSignal_Implementation(FName SignalName, float Value, bool bBoolValue, FVector Location,
	AActor* RelatedActor, FGameplayTagContainer SignalTags,
	const TArray<FName>& CustomFloatKeys, const TArray<float>& CustomFloatValues,
	const TArray<FName>& CustomStringKeys, const TArray<FString>& CustomStringValues)
{
	if (!ValidateCallerAuthority())
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Unauthorized ServerSendSignal attempt on %s"), *GetName());
		return;
	}

	// Per-player rate limit (token bucket: 100 tokens/sec, burst 200).
	// Caller PC == owning connection in a Server RPC.
	APlayerController* CallerPC = Cast<APlayerController>(GetOwner());
	if (!UWSignalRateLimit::TryConsume(CallerPC))
	{
		UE_LOG(LogUEWorldsCore, Verbose, TEXT("ServerSendSignal rate-limited for %s on %s"),
			CallerPC ? *CallerPC->GetName() : TEXT("<no PC>"), *GetName());
		return;
	}

	FUWSignalPayload Payload;
	Payload.SignalName = SignalName;
	Payload.Value = Value;
	Payload.bBoolValue = bBoolValue;
	Payload.Location = Location;
	Payload.RelatedActor = RelatedActor;
	Payload.Tags = SignalTags;
	// Reconstruct TMaps from parallel arrays
	const int32 NumFloats = FMath::Min(CustomFloatKeys.Num(), CustomFloatValues.Num());
	for (int32 i = 0; i < NumFloats; ++i)
	{
		Payload.CustomFloats.Add(CustomFloatKeys[i], CustomFloatValues[i]);
	}
	const int32 NumStrings = FMath::Min(CustomStringKeys.Num(), CustomStringValues.Num());
	for (int32 i = 0; i < NumStrings; ++i)
	{
		Payload.CustomStrings.Add(CustomStringKeys[i], CustomStringValues[i]);
	}
	SendSignal(SignalName, Payload);
}

void AUWPrimitive::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	// Gate on conditions: if conditions exist and not met, reject the signal
	if (ActiveConditions.Num() > 0 && !AreConditionsMet(Payload.RelatedActor))
	{
		UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive %s rejected signal %s — conditions not met"),
			*PrimitiveID.ToString(), *SignalName.ToString());
		return;
	}

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive %s received signal %s from %s"),
		*PrimitiveID.ToString(),
		*SignalName.ToString(),
		Sender ? *Sender->PrimitiveID.ToString() : TEXT("NULL"));

	OnSignalReceived.Broadcast(Sender, SignalName, Payload);
	K2_OnSignalReceived(Sender, SignalName, Payload);
}

bool AUWPrimitive::AreConditionsMet(AActor* Context) const
{
	for (const UUWCondition* Condition : ActiveConditions)
	{
		if (Condition && !Condition->Evaluate(Context))
		{
			return false;
		}
	}
	return true; // Empty conditions = always true
}

void AUWPrimitive::OnRep_CurrentState()
{
	OnStateChanged.Broadcast(this, CurrentState);
}

UUWSubsystem* AUWPrimitive::GetSubsystem()
{
	if (!CachedSubsystem)
	{
		CachedSubsystem = UUWSubsystem::Get(this);
	}
	return CachedSubsystem;
}

bool AUWPrimitive::CanPlayerSpawnPrimitive(const UWorld* World, const FUniqueNetIdRepl& PlayerID, TSubclassOf<AUWPrimitive> PrimitiveClass)
{
	if (!World || !PrimitiveClass)
	{
		return false;
	}

	// No restriction in single player
	if (World->GetNetMode() == NM_Standalone)
	{
		return true;
	}

	// Get default object to read MinTrustRank
	const AUWPrimitive* CDO = PrimitiveClass->GetDefaultObject<AUWPrimitive>();
	if (!CDO || CDO->MinTrustRank <= 0)
	{
		return true;
	}

	// Use the cross-module trust delegate if bound (by UWSocial)
	if (OnTrustCheck.IsBound())
	{
		return OnTrustCheck.Execute(PlayerID, CDO->MinTrustRank);
	}

	// If no trust system is bound, fail-closed (DENY) to prevent privilege escalation.
	// UWSocial module must be loaded and must bind OnTrustCheck for trust-gated spawns to work.
	UE_LOG(LogUEWorldsCore, Warning, TEXT("Trust check requested for %s (MinTrustRank=%d) but no trust delegate is bound. Denying by default (fail-closed)."),
		*PrimitiveClass->GetName(), CDO->MinTrustRank);
	return false;
}
