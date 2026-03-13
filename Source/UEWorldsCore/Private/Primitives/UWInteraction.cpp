// Copyright NALWorlds Team. All Rights Reserved.

#include "Primitives/UWInteraction.h"
#include "Primitives/UWEvent.h"
#include "Core/UWSubsystem.h"
#include "UEWorldsCore.h"
#include "Components/SphereComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"

AUWInteraction::AUWInteraction()
{
	PrimaryActorTick.bCanEverTick = false;

	// Create interaction volume
	InteractionVolume = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionVolume"));
	InteractionVolume->SetSphereRadius(InteractionDistance);
	InteractionVolume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionVolume->SetGenerateOverlapEvents(true);
	RootComponent = InteractionVolume;
}

void AUWInteraction::BeginPlay()
{
	Super::BeginPlay();

	// Update interaction volume size
	if (InteractionVolume)
	{
		InteractionVolume->SetSphereRadius(InteractionDistance);
	}
}

int32 AUWInteraction::GetRemainingUses() const
{
	if (MaxUses <= 0)
	{
		return -1; // Unlimited
	}

	return FMath::Max(0, MaxUses - UseCount);
}

bool AUWInteraction::IsOnCooldown() const
{
	if (Cooldown <= 0.0f)
	{
		return false;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	return (World->GetTimeSeconds() - LastUseTime) < Cooldown;
}

bool AUWInteraction::CanInteract(APlayerController* Player) const
{
	if (!IsActive())
	{
		return false;
	}

	if (!Player)
	{
		return false;
	}

	// Check single use
	if (bSingleUse && bWasUsed)
	{
		return false;
	}

	// Check max uses
	if (MaxUses > 0 && UseCount >= MaxUses)
	{
		return false;
	}

	// Check cooldown
	if (IsOnCooldown())
	{
		return false;
	}

	// Check range
	if (!IsPlayerInRange(Player))
	{
		return false;
	}

	// Check cost
	if (!CanAffordCost(Player))
	{
		return false;
	}

	// Check required tags
	if (!RequiredPlayerTags.IsEmpty())
	{
		if (APawn* Pawn = Player->GetPawn())
		{
			if (IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Pawn))
			{
				FGameplayTagContainer PawnTags;
				TagInterface->GetOwnedGameplayTags(PawnTags);
				if (!PawnTags.HasAll(RequiredPlayerTags))
				{
					return false;
				}
			}
			else
			{
				return false;
			}
		}
	}

	// Custom check
	return CanInteractCustom(Player);
}

bool AUWInteraction::CanInteractCustom_Implementation(APlayerController* Player) const
{
	return true;
}

bool AUWInteraction::IsPlayerInRange(APlayerController* Player) const
{
	if (!Player)
	{
		return false;
	}

	APawn* Pawn = Player->GetPawn();
	if (!Pawn)
	{
		return false;
	}

	const float Distance = FVector::Dist(GetActorLocation(), Pawn->GetActorLocation());
	return Distance <= InteractionDistance;
}

bool AUWInteraction::CanAffordCost(APlayerController* Player) const
{
	if (CostMetric.IsNone() || CostAmount <= 0.0f)
	{
		return true;
	}

	UUWSubsystem* Subsystem = UUWSubsystem::Get(this);
	if (!Subsystem)
	{
		return true;
	}

	// Check player-specific metric
	if (Player && Player->GetPawn())
	{
		const FName PlayerMetricKey = *FString::Printf(TEXT("%s.%s"), *Player->GetPawn()->GetName(), *CostMetric.ToString());
		const float CurrentValue = Subsystem->GetWorldStateFloat(PlayerMetricKey);
		return CurrentValue >= CostAmount;
	}

	// Fallback to world metric
	const float CurrentValue = Subsystem->GetWorldStateFloat(CostMetric);
	return CurrentValue >= CostAmount;
}

bool AUWInteraction::StartInteraction(APlayerController* Player)
{
	if (!CanInteract(Player))
	{
		UE_LOG(LogUEWorldsCore, Verbose, TEXT("Interaction %s: Cannot interact (CanInteract=false)"), *PrimitiveID.ToString());
		return false;
	}

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Interaction %s: Started by %s"), *PrimitiveID.ToString(), *Player->GetName());

	// Fire events
	OnInteractionStarted.Broadcast(this, Player);
	K2_OnInteractionStarted(Player);

	// Handle different interaction types
	switch (InteractionType)
	{
	case EUWInteractionType::Press:
		// Immediate completion
		CompleteInteraction(Player);
		break;

	case EUWInteractionType::Hold:
		// Start hold timer
		{
			ActiveInteractions.Add(Player, GetWorld()->GetTimeSeconds());

			FTimerHandle& TimerHandle = HoldTimerHandles.FindOrAdd(Player);
			GetWorld()->GetTimerManager().SetTimer(
				TimerHandle,
				FTimerDelegate::CreateWeakLambda(this, [this, Player]()
				{
					if (Player && ActiveInteractions.Contains(Player))
					{
						CompleteInteraction(Player);
					}
				}),
				HoldDuration,
				false
			);
		}
		break;

	case EUWInteractionType::Observe:
		// Start observe timer
		{
			ActiveInteractions.Add(Player, GetWorld()->GetTimeSeconds());

			FTimerHandle& TimerHandle = HoldTimerHandles.FindOrAdd(Player);
			GetWorld()->GetTimerManager().SetTimer(
				TimerHandle,
				FTimerDelegate::CreateWeakLambda(this, [this, Player]()
				{
					if (Player && ActiveInteractions.Contains(Player))
					{
						CompleteInteraction(Player);
					}
				}),
				ObserveDuration,
				false
			);
		}
		break;

	case EUWInteractionType::Commit:
		// Mark as active, awaiting confirmation
		ActiveInteractions.Add(Player, GetWorld()->GetTimeSeconds());
		break;

	case EUWInteractionType::Choice:
		// Mark as active, awaiting choice selection
		ActiveInteractions.Add(Player, GetWorld()->GetTimeSeconds());
		break;
	}

	return true;
}

void AUWInteraction::CompleteInteraction(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	// Clean up active interaction
	ActiveInteractions.Remove(Player);

	FTimerHandle* TimerHandle = HoldTimerHandles.Find(Player);
	if (TimerHandle)
	{
		GetWorld()->GetTimerManager().ClearTimer(*TimerHandle);
		HoldTimerHandles.Remove(Player);
	}

	// Consume cost
	ConsumeCost(Player);

	// Update state
	bWasUsed = true;
	UseCount++;
	LastUseTime = GetWorld()->GetTimeSeconds();

	// Resolve outcome
	FUWInteractionOutcome Outcome = ResolveOutcome();

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Interaction %s: Completed by %s (success: %s)"),
		*PrimitiveID.ToString(), *Player->GetName(), Outcome.bIsSuccess ? TEXT("yes") : TEXT("no"));

	// Execute result
	ExecuteResult(Player, Outcome);

	// Fire events
	OnInteractionCompleted.Broadcast(this, Player, Outcome.bIsSuccess);
	K2_OnInteractionCompleted(Player, Outcome.bIsSuccess);
}

void AUWInteraction::CancelInteraction(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	if (!ActiveInteractions.Contains(Player))
	{
		return;
	}

	// Clean up
	ActiveInteractions.Remove(Player);

	FTimerHandle* TimerHandle = HoldTimerHandles.Find(Player);
	if (TimerHandle)
	{
		GetWorld()->GetTimerManager().ClearTimer(*TimerHandle);
		HoldTimerHandles.Remove(Player);
	}

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Interaction %s: Cancelled by %s"), *PrimitiveID.ToString(), *Player->GetName());

	// Fire events
	OnInteractionCancelled.Broadcast(this, Player);
	K2_OnInteractionCancelled(Player);
}

void AUWInteraction::SelectChoice(APlayerController* Player, int32 ChoiceIndex)
{
	if (!Player)
	{
		return;
	}

	if (InteractionType != EUWInteractionType::Choice)
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Interaction %s: SelectChoice called on non-choice interaction"), *PrimitiveID.ToString());
		return;
	}

	if (!ActiveInteractions.Contains(Player))
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Interaction %s: SelectChoice called but no active interaction"), *PrimitiveID.ToString());
		return;
	}

	if (!Choices.IsValidIndex(ChoiceIndex))
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Interaction %s: Invalid choice index %d"), *PrimitiveID.ToString(), ChoiceIndex);
		return;
	}

	const FUWInteractionChoice& Choice = Choices[ChoiceIndex];

	// Check if choice is available
	if (!Choice.RequiredMetric.IsNone())
	{
		UUWSubsystem* Subsystem = UUWSubsystem::Get(this);
		if (Subsystem)
		{
			const float CurrentValue = Subsystem->GetWorldStateFloat(Choice.RequiredMetric);
			if (CurrentValue < Choice.RequiredMetricValue)
			{
				UE_LOG(LogUEWorldsCore, Verbose, TEXT("Interaction %s: Choice %d locked (requires %s >= %f, has %f)"),
					*PrimitiveID.ToString(), ChoiceIndex, *Choice.RequiredMetric.ToString(), Choice.RequiredMetricValue, CurrentValue);
				return;
			}
		}
	}

	// Clean up active interaction
	ActiveInteractions.Remove(Player);

	// Consume cost
	ConsumeCost(Player);

	// Update state
	bWasUsed = true;
	UseCount++;
	LastUseTime = GetWorld()->GetTimeSeconds();

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Interaction %s: Choice %d selected by %s"),
		*PrimitiveID.ToString(), ChoiceIndex, *Player->GetName());

	// Execute choice event
	if (AUWEvent* ChoiceEvent = Choice.ChoiceEvent.Get())
	{
		ChoiceEvent->Execute(Player->GetPawn());
	}

	// Fire events
	OnInteractionCompleted.Broadcast(this, Player, true);
	K2_OnInteractionCompleted(Player, true);
}

void AUWInteraction::Reset()
{
	Super::Reset();

	bWasUsed = false;
	UseCount = 0;
	LastUseTime = -9999.0f;

	// Cancel all active interactions
	for (const auto& Pair : ActiveInteractions)
	{
		if (APlayerController* Player = Pair.Key.Get())
		{
			CancelInteraction(Player);
		}
	}

	ActiveInteractions.Empty();

	for (auto& Pair : HoldTimerHandles)
	{
		GetWorld()->GetTimerManager().ClearTimer(Pair.Value);
	}
	HoldTimerHandles.Empty();

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Interaction %s: Reset"), *PrimitiveID.ToString());
}

FUWInteractionOutcome AUWInteraction::ResolveOutcome() const
{
	// If no outcomes defined, use success event
	if (PossibleOutcomes.Num() == 0)
	{
		FUWInteractionOutcome DefaultOutcome;
		DefaultOutcome.Probability = 1.0f;
		DefaultOutcome.ResultEvent = SuccessEvent;
		DefaultOutcome.bIsSuccess = true;
		return DefaultOutcome;
	}

	// Single outcome
	if (PossibleOutcomes.Num() == 1)
	{
		return PossibleOutcomes[0];
	}

	// Weighted random selection
	float TotalWeight = 0.0f;
	for (const FUWInteractionOutcome& Outcome : PossibleOutcomes)
	{
		TotalWeight += Outcome.Probability;
	}

	float Roll = FMath::FRand() * TotalWeight;
	float Accumulator = 0.0f;

	for (const FUWInteractionOutcome& Outcome : PossibleOutcomes)
	{
		Accumulator += Outcome.Probability;
		if (Roll <= Accumulator)
		{
			return Outcome;
		}
	}

	// Fallback to last outcome
	return PossibleOutcomes.Last();
}

void AUWInteraction::ExecuteResult(APlayerController* Player, const FUWInteractionOutcome& Outcome)
{
	if (AUWEvent* ResultEvent = Outcome.ResultEvent.Get())
	{
		AActor* InstigatorActor = Player ? Player->GetPawn() : nullptr;
		ResultEvent->Execute(InstigatorActor);
	}
}

void AUWInteraction::ConsumeCost(APlayerController* Player)
{
	if (CostMetric.IsNone() || CostAmount <= 0.0f)
	{
		return;
	}

	UUWSubsystem* Subsystem = UUWSubsystem::Get(this);
	if (!Subsystem)
	{
		return;
	}

	FName MetricKey = CostMetric;

	// Use player-specific metric if available
	if (Player && Player->GetPawn())
	{
		MetricKey = *FString::Printf(TEXT("%s.%s"), *Player->GetPawn()->GetName(), *CostMetric.ToString());
	}

	const float CurrentValue = Subsystem->GetWorldStateFloat(MetricKey);
	Subsystem->SetWorldStateFloat(MetricKey, CurrentValue - CostAmount);

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Interaction %s: Consumed %f of %s (was: %f, now: %f)"),
		*PrimitiveID.ToString(), CostAmount, *MetricKey.ToString(), CurrentValue, CurrentValue - CostAmount);
}
