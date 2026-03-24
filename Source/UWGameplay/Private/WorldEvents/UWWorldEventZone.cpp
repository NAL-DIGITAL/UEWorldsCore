// Copyright NALWorlds Team. All Rights Reserved.

#include "WorldEvents/UWWorldEventZone.h"
#include "WorldEvents/UWWorldEventSubsystem.h"
#include "UWGameplay.h"
#include "Components/SphereComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"

AUWWorldEventZone::AUWWorldEventZone()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;

	// Create sphere component for overlap detection
	ZoneSphere = CreateDefaultSubobject<USphereComponent>(TEXT("ZoneSphere"));
	ZoneSphere->SetSphereRadius(ZoneRadius);
	ZoneSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	ZoneSphere->SetGenerateOverlapEvents(true);
	ZoneSphere->SetHiddenInGame(false);

#if WITH_EDITORONLY_DATA
	ZoneSphere->SetLineThickness(2.0f);
#endif

	RootComponent = ZoneSphere;
}

void AUWWorldEventZone::BeginPlay()
{
	Super::BeginPlay();

	// Apply radius
	ZoneSphere->SetSphereRadius(ZoneRadius);

	// Bind overlap events
	ZoneSphere->OnComponentBeginOverlap.AddDynamic(this, &AUWWorldEventZone::OnZoneBeginOverlap);
	ZoneSphere->OnComponentEndOverlap.AddDynamic(this, &AUWWorldEventZone::OnZoneEndOverlap);

	// Cache subsystem
	CachedEventSubsystem = GetEventSubsystem();

	// Bind to subsystem delegates to relay as signals
	if (CachedEventSubsystem)
	{
		CachedEventSubsystem->OnEventStarted.AddDynamic(this, &AUWWorldEventZone::HandleEventStarted);
		CachedEventSubsystem->OnEventCompleted.AddDynamic(this, &AUWWorldEventZone::HandleEventCompleted);

		// Sync zone radius to the event definition if it exists
		TArray<FUWWorldEventDefinition> Defs = CachedEventSubsystem->GetAllDefinitions();
		for (const FUWWorldEventDefinition& Def : Defs)
		{
			if (Def.EventID == EventID && Def.EventRadius > 0.0f)
			{
				ZoneRadius = Def.EventRadius;
				ZoneSphere->SetSphereRadius(ZoneRadius);
				break;
			}
		}
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWWorldEventZone [%s] BeginPlay — EventID=[%s], Radius=%.0f, AutoJoin=%d, AutoStart=%d"),
		*GetName(), *EventID.ToString(), ZoneRadius, bAutoJoinOnEnter, bStartOnEnoughPlayers);
}

void AUWWorldEventZone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (CachedEventSubsystem)
	{
		CachedEventSubsystem->OnEventStarted.RemoveDynamic(this, &AUWWorldEventZone::HandleEventStarted);
		CachedEventSubsystem->OnEventCompleted.RemoveDynamic(this, &AUWWorldEventZone::HandleEventCompleted);
	}

	OverlappingPlayers.Empty();
	Super::EndPlay(EndPlayReason);
}

// ─────────────────────────────────────────────────────────────────────────────
// Signal Interface
// ─────────────────────────────────────────────────────────────────────────────

void AUWWorldEventZone::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (!HasAuthority())
	{
		return;
	}

	if (SignalName == FName("TriggerEvent"))
	{
		UUWWorldEventSubsystem* Sub = GetEventSubsystem();
		if (Sub && !EventID.IsNone())
		{
			const bool bStarted = Sub->StartEvent(EventID);
			UE_LOG(LogUWGameplay, Log, TEXT("UWWorldEventZone [%s] received TriggerEvent signal — StartEvent(%s) = %d"),
				*GetName(), *EventID.ToString(), bStarted);
		}
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// Overlap
// ─────────────────────────────────────────────────────────────────────────────

void AUWWorldEventZone::OnZoneBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!HasAuthority() || !OtherActor)
	{
		return;
	}

	// Check if the overlapping actor is a player pawn
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn)
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
	if (!PC)
	{
		return;
	}

	OverlappingPlayers.Add(PC);

	// Auto-join if configured
	if (bAutoJoinOnEnter)
	{
		UUWWorldEventSubsystem* Sub = GetEventSubsystem();
		if (Sub && !EventID.IsNone())
		{
			Sub->JoinEvent(EventID, PC);
		}
	}

	// Try auto-start if configured
	if (bStartOnEnoughPlayers)
	{
		TryStartEventIfReady();
	}
}

void AUWWorldEventZone::OnZoneEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!HasAuthority() || !OtherActor)
	{
		return;
	}

	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn)
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
	if (!PC)
	{
		return;
	}

	OverlappingPlayers.Remove(PC);
}

// ─────────────────────────────────────────────────────────────────────────────
// Event Callbacks
// ─────────────────────────────────────────────────────────────────────────────

void AUWWorldEventZone::HandleEventStarted(FName InEventID)
{
	if (InEventID != EventID)
	{
		return;
	}

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = FName("OnEventStarted");
	Payload.bBoolValue = true;
	SendSignal(FName("OnEventStarted"), Payload);

	K2_OnLinkedEventStarted();

	UE_LOG(LogUWGameplay, Log, TEXT("UWWorldEventZone [%s] — linked event [%s] started, signal sent"),
		*GetName(), *EventID.ToString());
}

void AUWWorldEventZone::HandleEventCompleted(FName InEventID, bool bSuccess)
{
	if (InEventID != EventID)
	{
		return;
	}

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = FName("OnEventCompleted");
	Payload.bBoolValue = bSuccess;
	Payload.Value = bSuccess ? 1.0f : 0.0f;
	SendSignal(FName("OnEventCompleted"), Payload);

	K2_OnLinkedEventCompleted(bSuccess);

	UE_LOG(LogUWGameplay, Log, TEXT("UWWorldEventZone [%s] — linked event [%s] completed (success=%d), signal sent"),
		*GetName(), *EventID.ToString(), bSuccess);
}

void AUWWorldEventZone::TryStartEventIfReady()
{
	UUWWorldEventSubsystem* Sub = GetEventSubsystem();
	if (!Sub || EventID.IsNone())
	{
		return;
	}

	// Only start if the event is not already running
	if (Sub->IsEventActive(EventID))
	{
		return;
	}

	// Count valid overlapping players
	int32 ValidPlayerCount = 0;
	for (auto It = OverlappingPlayers.CreateIterator(); It; ++It)
	{
		if (It->IsValid())
		{
			++ValidPlayerCount;
		}
		else
		{
			It.RemoveCurrent();
		}
	}

	// Check against event definition MinPlayers
	TArray<FUWWorldEventDefinition> Defs = Sub->GetAllDefinitions();
	int32 MinPlayers = 1;
	for (const FUWWorldEventDefinition& Def : Defs)
	{
		if (Def.EventID == EventID)
		{
			MinPlayers = Def.MinPlayers;
			break;
		}
	}

	if (ValidPlayerCount >= MinPlayers)
	{
		const bool bStarted = Sub->StartEvent(EventID);
		UE_LOG(LogUWGameplay, Log, TEXT("UWWorldEventZone [%s] auto-starting event [%s] — %d/%d players present, started=%d"),
			*GetName(), *EventID.ToString(), ValidPlayerCount, MinPlayers, bStarted);
	}
}

UUWWorldEventSubsystem* AUWWorldEventZone::GetEventSubsystem() const
{
	if (CachedEventSubsystem)
	{
		return CachedEventSubsystem;
	}

	const UWorld* World = GetWorld();
	return World ? UUWWorldEventSubsystem::Get(World) : nullptr;
}
