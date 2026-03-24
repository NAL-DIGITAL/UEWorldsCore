// Copyright NALWorlds Team. All Rights Reserved.

#include "Tutorial/UWHintVolume.h"
#include "Components/BoxComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UWGameplay.h"

AUWHintVolume::AUWHintVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
	TriggerBox->SetupAttachment(Root);
	TriggerBox->SetBoxExtent(FVector(200.0f, 200.0f, 150.0f));
	TriggerBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	TriggerBox->SetGenerateOverlapEvents(true);
}

void AUWHintVolume::BeginPlay()
{
	Super::BeginPlay();

	if (TriggerBox)
	{
		TriggerBox->OnComponentBeginOverlap.AddDynamic(this, &AUWHintVolume::OnTriggerBeginOverlap);
		TriggerBox->OnComponentEndOverlap.AddDynamic(this, &AUWHintVolume::OnTriggerEndOverlap);
	}
}

void AUWHintVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Clear all duration timers
	if (UWorld* World = GetWorld())
	{
		for (auto& Pair : DurationTimers)
		{
			World->GetTimerManager().ClearTimer(Pair.Value);
		}
	}
	DurationTimers.Empty();
	ActivePlayers.Empty();

	Super::EndPlay(EndPlayReason);
}

void AUWHintVolume::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
}

// ============================================================================
// State Queries
// ============================================================================

int32 AUWHintVolume::GetShowCount(APlayerController* Player) const
{
	if (!Player)
	{
		return 0;
	}

	const FString Key = GetPlayerKey(Player);
	const int32* Count = PlayerShowCounts.Find(Key);
	return Count ? *Count : 0;
}

bool AUWHintVolume::IsHintVisibleTo(APlayerController* Player) const
{
	if (!Player)
	{
		return false;
	}

	for (const TWeakObjectPtr<APlayerController>& WeakPC : ActivePlayers)
	{
		if (WeakPC.Get() == Player)
		{
			return true;
		}
	}
	return false;
}

// ============================================================================
// Manual Control
// ============================================================================

void AUWHintVolume::ShowHint(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	ShowHintInternal(Player);
}

void AUWHintVolume::HideHint(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	HideHintInternal(Player);
}

void AUWHintVolume::ResetShowCounts()
{
	PlayerShowCounts.Empty();

	UE_LOG(LogUWGameplay, Verbose, TEXT("HintVolume %s: Show counts reset"), *GetName());
}

// ============================================================================
// Primitive Overrides
// ============================================================================

void AUWHintVolume::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("ShowHint")))
	{
		// Force show to all currently overlapping players or the payload's related actor
		if (APlayerController* PC = GetPlayerControllerFromActor(Payload.RelatedActor))
		{
			ShowHintInternal(PC);
		}
	}
	else if (SignalName == FName(TEXT("HideHint")))
	{
		if (APlayerController* PC = GetPlayerControllerFromActor(Payload.RelatedActor))
		{
			HideHintInternal(PC);
		}
		else
		{
			// Hide for all active players
			TArray<TWeakObjectPtr<APlayerController>> ActiveCopy(ActivePlayers.Array());
			for (const TWeakObjectPtr<APlayerController>& WeakPC : ActiveCopy)
			{
				if (APlayerController* ActivePC = WeakPC.Get())
				{
					HideHintInternal(ActivePC);
				}
			}
		}
	}
	else if (SignalName == FName(TEXT("ResetHintCount")))
	{
		ResetShowCounts();
	}
}

void AUWHintVolume::Reset()
{
	Super::Reset();

	// Dismiss all active hints
	TArray<TWeakObjectPtr<APlayerController>> ActiveCopy(ActivePlayers.Array());
	for (const TWeakObjectPtr<APlayerController>& WeakPC : ActiveCopy)
	{
		if (APlayerController* PC = WeakPC.Get())
		{
			HideHintInternal(PC);
		}
	}

	PlayerShowCounts.Empty();
	ActivePlayers.Empty();
}

// ============================================================================
// Internal Logic
// ============================================================================

FString AUWHintVolume::GetPlayerKey(APlayerController* PC)
{
	if (!PC)
	{
		return FString();
	}

	// Use the PlayerState UniqueId if available, otherwise fall back to the object name
	if (PC->PlayerState)
	{
		return PC->PlayerState->GetUniqueId().ToString();
	}

	return PC->GetName();
}

void AUWHintVolume::ShowHintInternal(APlayerController* Player)
{
	if (!Player || IsDisabled())
	{
		return;
	}

	// Already showing to this player
	if (IsHintVisibleTo(Player))
	{
		return;
	}

	const FString Key = GetPlayerKey(Player);

	// Check show count limit
	if (MaxShowCount > 0)
	{
		const int32 CurrentCount = PlayerShowCounts.FindOrAdd(Key, 0);
		if (CurrentCount >= MaxShowCount)
		{
			UE_LOG(LogUWGameplay, Verbose, TEXT("HintVolume %s: Show count exceeded for player %s (%d/%d)"),
				*GetName(), *Key, CurrentCount, MaxShowCount);
			return;
		}
	}

	// Check bShowOnce from hint data
	if (HintData.bShowOnce)
	{
		const int32 CurrentCount = PlayerShowCounts.FindOrAdd(Key, 0);
		if (CurrentCount > 0)
		{
			return;
		}
	}

	// Mark as active
	ActivePlayers.Add(Player);
	PlayerShowCounts.FindOrAdd(Key, 0)++;

	// Broadcast events
	OnHintShown.Broadcast(this, Player);
	K2_OnHintShown(Player);

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("OnHintShown"));
	Payload.RelatedActor = Player->GetPawn();
	Payload.bBoolValue = true;
	SendSignal(FName(TEXT("OnHintShown")), Payload);

	UE_LOG(LogUWGameplay, Verbose, TEXT("HintVolume %s: Hint shown to player %s (count: %d)"),
		*GetName(), *Key, PlayerShowCounts[Key]);

	// Set up duration timer if the hint has a non-zero duration
	if (HintData.Duration > 0.0f)
	{
		FTimerHandle& TimerHandle = DurationTimers.FindOrAdd(Key);
		if (UWorld* World = GetWorld())
		{
			// Clear any existing timer for this player
			World->GetTimerManager().ClearTimer(TimerHandle);

			FTimerDelegate TimerDel;
			TWeakObjectPtr<APlayerController> WeakPC = Player;
			TWeakObjectPtr<AUWHintVolume> WeakSelf = this;
			TimerDel.BindLambda([WeakSelf, WeakPC]()
			{
				if (AUWHintVolume* Self = WeakSelf.Get())
				{
					if (APlayerController* PC = WeakPC.Get())
					{
						Self->HideHintInternal(PC);
					}
				}
			});
			World->GetTimerManager().SetTimer(TimerHandle, TimerDel, HintData.Duration, false);
		}
	}
}

void AUWHintVolume::HideHintInternal(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	if (!IsHintVisibleTo(Player))
	{
		return;
	}

	ActivePlayers.Remove(Player);

	// Cancel any duration timer for this player
	const FString Key = GetPlayerKey(Player);
	if (FTimerHandle* TimerHandle = DurationTimers.Find(Key))
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(*TimerHandle);
		}
		DurationTimers.Remove(Key);
	}

	// Broadcast events
	OnHintDismissed.Broadcast(this, Player);
	K2_OnHintDismissed(Player);

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("OnHintDismissed"));
	Payload.RelatedActor = Player->GetPawn();
	Payload.bBoolValue = false;
	SendSignal(FName(TEXT("OnHintDismissed")), Payload);

	UE_LOG(LogUWGameplay, Verbose, TEXT("HintVolume %s: Hint dismissed for player %s"), *GetName(), *Key);
}

APlayerController* AUWHintVolume::GetPlayerControllerFromActor(AActor* Actor) const
{
	if (!Actor)
	{
		return nullptr;
	}

	// Direct controller
	if (APlayerController* PC = Cast<APlayerController>(Actor))
	{
		return PC;
	}

	// Pawn → Controller
	if (APawn* Pawn = Cast<APawn>(Actor))
	{
		return Cast<APlayerController>(Pawn->GetController());
	}

	return nullptr;
}

// ============================================================================
// Overlap Callbacks
// ============================================================================

void AUWHintVolume::OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!IsActive() || !bShowOnEntry)
	{
		return;
	}

	APlayerController* PC = GetPlayerControllerFromActor(OtherActor);
	if (!PC)
	{
		return;
	}

	ShowHintInternal(PC);
}

void AUWHintVolume::OnTriggerEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!bDismissOnExit)
	{
		return;
	}

	APlayerController* PC = GetPlayerControllerFromActor(OtherActor);
	if (!PC)
	{
		return;
	}

	HideHintInternal(PC);
}
