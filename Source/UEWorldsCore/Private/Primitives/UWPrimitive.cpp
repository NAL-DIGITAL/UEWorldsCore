// Copyright NALWorlds Team. All Rights Reserved.

#include "Primitives/UWPrimitive.h"
#include "Core/UWSubsystem.h"
#include "Core/UWReplicationMacros.h"
#include "Core/UWSignalBus.h"
#include "Core/UWSignalDepth.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "Conditions/UWCondition.h"
#include "UEWorldsCore.h"

// Static trust-check delegate — bound by UWSocial module, consumed here
FUWTrustCheckDelegate AUWPrimitive::OnTrustCheck;

AUWPrimitive::AUWPrimitive()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	CurrentState = EUWPrimitiveState::Inactive;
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

void AUWPrimitive::Deactivate()
{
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

void AUWPrimitive::Reset()
{
	UW_SET_REPLICATED(AUWPrimitive, this, CurrentState, EUWPrimitiveState::Inactive);
	OnStateChanged.Broadcast(this, CurrentState);
	K2_OnPrimitiveReset();

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive reset: %s"), *PrimitiveID.ToString());
}

void AUWPrimitive::Disable()
{
	UW_SET_REPLICATED(AUWPrimitive, this, CurrentState, EUWPrimitiveState::Disabled);
	OnStateChanged.Broadcast(this, CurrentState);

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive disabled: %s"), *PrimitiveID.ToString());
}

void AUWPrimitive::SendSignal(FName SignalName, const FUWSignalPayload& Payload)
{
	if (UWSignal::GVisitedSet.Contains(this) || UWSignal::GDepth >= UWSignal::MaxDepth)
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Signal cycle detected on %s (depth %d). Breaking loop."),
			*PrimitiveID.ToString(), UWSignal::GDepth);
		return;
	}

	UWSignal::GVisitedSet.Add(this);
	UWSignal::GDepth++;

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive %s sending signal: %s"), *PrimitiveID.ToString(), *SignalName.ToString());

	for (AUWPrimitive* ConnectedPrimitive : ConnectedPrimitives)
	{
		if (ConnectedPrimitive)
		{
			ConnectedPrimitive->ReceiveSignal(this, SignalName, Payload);
		}
	}

	// Emit a GameplayMessage so progression systems (quests, achievements)
	// can react to signal events without coupling to UWObjects directly.
	if (UWSignal::GDepth == 1)  // Only emit for top-level signals, not cascaded ones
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

	UWSignal::GDepth--;
	if (UWSignal::GDepth == 0)
	{
		UWSignal::GVisitedSet.Reset();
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

	// If no trust system is bound, log a warning and allow by default
	UE_LOG(LogUEWorldsCore, Warning, TEXT("Trust check requested for %s (MinTrustRank=%d) but no trust delegate is bound. Allowing by default."),
		*PrimitiveClass->GetName(), CDO->MinTrustRank);
	return true;
}
