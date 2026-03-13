// Copyright NALWorlds Team. All Rights Reserved.

#include "Primitives/UWStateModifier.h"
#include "Core/UWSubsystem.h"
#include "UEWorldsCore.h"

AUWStateModifier::AUWStateModifier()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
}

void AUWStateModifier::BeginPlay()
{
	Super::BeginPlay();

	// Generate StackID from PrimitiveID if not set
	if (StackID.IsNone() && !PrimitiveID.IsNone())
	{
		StackID = PrimitiveID;
	}
}

void AUWStateModifier::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveAll();
	Super::EndPlay(EndPlayReason);
}

void AUWStateModifier::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!IsActive())
	{
		return;
	}

	// Process all active instances
	TArray<TWeakObjectPtr<AActor>> ToRemove;

	for (auto& Pair : ActiveInstances)
	{
		AActor* Target = Pair.Key.Get();
		if (!Target)
		{
			ToRemove.Add(Pair.Key);
			continue;
		}

		FUWModifierInstanceData& Instance = Pair.Value;

		// Check duration expiration
		if (Duration > 0.0f)
		{
			const float ElapsedTime = GetWorld()->GetTimeSeconds() - Instance.StartTime;
			if (ElapsedTime >= Duration)
			{
				ToRemove.Add(Pair.Key);
				continue;
			}
		}

		// Process periodic tick
		Internal_Tick(Target, Instance, DeltaTime);
	}

	// Remove expired/invalid instances
	for (const TWeakObjectPtr<AActor>& Key : ToRemove)
	{
		if (AActor* Target = Key.Get())
		{
			Internal_Remove(Target, true);
		}
		else
		{
			ActiveInstances.Remove(Key);
		}
	}

	// Disable tick if no active instances
	if (ActiveInstances.Num() == 0)
	{
		SetActorTickEnabled(false);
	}
}

int32 AUWStateModifier::GetStackCount(AActor* Target) const
{
	if (!Target)
	{
		return 0;
	}

	const FUWModifierInstanceData* Instance = ActiveInstances.Find(Target);
	return Instance ? Instance->StackCount : 0;
}

float AUWStateModifier::GetRemainingDuration(AActor* Target) const
{
	if (!Target || Duration <= 0.0f)
	{
		return Duration;
	}

	const FUWModifierInstanceData* Instance = ActiveInstances.Find(Target);
	if (!Instance)
	{
		return 0.0f;
	}

	const float ElapsedTime = GetWorld()->GetTimeSeconds() - Instance->StartTime;
	return FMath::Max(0.0f, Duration - ElapsedTime);
}

bool AUWStateModifier::IsActiveOn(AActor* Target) const
{
	if (!Target)
	{
		return false;
	}

	return ActiveInstances.Contains(Target);
}

TArray<AActor*> AUWStateModifier::GetActiveTargets() const
{
	TArray<AActor*> Result;
	for (const auto& Pair : ActiveInstances)
	{
		if (AActor* Target = Pair.Key.Get())
		{
			Result.Add(Target);
		}
	}
	return Result;
}

bool AUWStateModifier::Apply(AActor* Target)
{
	if (!IsActive())
	{
		UE_LOG(LogUEWorldsCore, Verbose, TEXT("Modifier %s: Cannot apply - not active"), *PrimitiveID.ToString());
		return false;
	}

	if (!Target && TargetType == EUWModifierTarget::Actor)
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Modifier %s: Cannot apply to null target"), *PrimitiveID.ToString());
		return false;
	}

	// Handle different target types
	if (TargetType == EUWModifierTarget::World)
	{
		// World modifiers use a null target internally
		Target = nullptr;
	}
	else if (TargetType == EUWModifierTarget::AllPlayers)
	{
		// Apply to all players
		bool bAnyApplied = false;
		if (const UWorld* World = GetWorld())
		{
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				if (APlayerController* PC = It->Get())
				{
					if (APawn* Pawn = PC->GetPawn())
					{
						Internal_Apply(Pawn);
						bAnyApplied = true;
					}
				}
			}
		}
		return bAnyApplied;
	}

	Internal_Apply(Target);
	return true;
}

void AUWStateModifier::Internal_Apply(AActor* Target)
{
	const float CurrentTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;

	FUWModifierInstanceData* Existing = ActiveInstances.Find(Target);

	if (Existing)
	{
		// Handle stacking policy
		switch (StackPolicy)
		{
		case EUWStackPolicy::Stack:
			if (Existing->StackCount < MaxStacks)
			{
				Existing->StackCount++;
				UE_LOG(LogUEWorldsCore, Verbose, TEXT("Modifier %s: Stacked on %s (count: %d)"),
					*PrimitiveID.ToString(), Target ? *Target->GetName() : TEXT("World"), Existing->StackCount);
			}
			break;

		case EUWStackPolicy::Refresh:
			Existing->StartTime = CurrentTime;
			UE_LOG(LogUEWorldsCore, Verbose, TEXT("Modifier %s: Refreshed on %s"),
				*PrimitiveID.ToString(), Target ? *Target->GetName() : TEXT("World"));
			break;

		case EUWStackPolicy::Replace:
			Existing->StartTime = CurrentTime;
			Existing->StackCount = 1;
			UE_LOG(LogUEWorldsCore, Verbose, TEXT("Modifier %s: Replaced on %s"),
				*PrimitiveID.ToString(), Target ? *Target->GetName() : TEXT("World"));
			break;

		case EUWStackPolicy::Ignore:
			UE_LOG(LogUEWorldsCore, Verbose, TEXT("Modifier %s: Ignored (already exists on %s)"),
				*PrimitiveID.ToString(), Target ? *Target->GetName() : TEXT("World"));
			return;
		}
	}
	else
	{
		// New instance
		FUWModifierInstanceData NewInstance;
		NewInstance.StartTime = CurrentTime;
		NewInstance.LastTickTime = CurrentTime;
		NewInstance.StackCount = 1;
		ActiveInstances.Add(Target, NewInstance);

		UE_LOG(LogUEWorldsCore, Verbose, TEXT("Modifier %s: Applied to %s"),
			*PrimitiveID.ToString(), Target ? *Target->GetName() : TEXT("World"));
	}

	// Apply initial effect if configured
	if (bApplyOnStart)
	{
		ApplyEffect(Target);
	}

	// Enable tick for duration/periodic processing
	if (Duration > 0.0f || bPeriodic)
	{
		SetActorTickEnabled(true);
	}

	// Fire events
	OnModifierApplied.Broadcast(this, Target);
	K2_OnModifierApplied(Target);
}

bool AUWStateModifier::Remove(AActor* Target)
{
	if (!ActiveInstances.Contains(Target))
	{
		return false;
	}

	Internal_Remove(Target, false);
	return true;
}

void AUWStateModifier::Internal_Remove(AActor* Target, bool bExpired)
{
	if (!ActiveInstances.Contains(Target))
	{
		return;
	}

	ActiveInstances.Remove(Target);

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Modifier %s: Removed from %s (expired: %s)"),
		*PrimitiveID.ToString(), Target ? *Target->GetName() : TEXT("World"),
		bExpired ? TEXT("yes") : TEXT("no"));

	// Fire events
	OnModifierRemoved.Broadcast(this, Target);
	K2_OnModifierRemoved(Target);

	// Disable tick if no active instances
	if (ActiveInstances.Num() == 0)
	{
		SetActorTickEnabled(false);
	}
}

void AUWStateModifier::RemoveAll()
{
	TArray<TWeakObjectPtr<AActor>> Keys;
	ActiveInstances.GetKeys(Keys);

	for (const TWeakObjectPtr<AActor>& Key : Keys)
	{
		if (AActor* Target = Key.Get())
		{
			Internal_Remove(Target, false);
		}
	}

	ActiveInstances.Empty();
	SetActorTickEnabled(false);
}

void AUWStateModifier::Reset()
{
	Super::Reset();
	RemoveAll();
}

void AUWStateModifier::Internal_Tick(AActor* Target, FUWModifierInstanceData& Instance, float DeltaTime)
{
	if (!bPeriodic)
	{
		return;
	}

	const float CurrentTime = GetWorld()->GetTimeSeconds();
	const float TimeSinceLastTick = CurrentTime - Instance.LastTickTime;

	if (TimeSinceLastTick >= Period)
	{
		Instance.LastTickTime = CurrentTime;
		ApplyEffect(Target);

		OnModifierTicked.Broadcast(this, Target, DeltaTime);
		K2_OnModifierTick(Target, DeltaTime);
	}
}

void AUWStateModifier::ApplyEffect(AActor* Target)
{
	UUWSubsystem* Subsystem = UUWSubsystem::Get(this);
	if (!Subsystem)
	{
		return;
	}

	if (AffectedMetric.IsNone())
	{
		return;
	}

	// Get current value
	float CurrentValue = 0.0f;

	if (TargetType == EUWModifierTarget::World || Target == nullptr)
	{
		CurrentValue = Subsystem->GetWorldStateFloat(AffectedMetric);
	}
	else
	{
		// For actor-specific metrics, we'd need a different system
		// For now, use world state with actor-prefixed key
		const FName ActorMetricKey = *FString::Printf(TEXT("%s.%s"), *Target->GetName(), *AffectedMetric.ToString());
		CurrentValue = Subsystem->GetWorldStateFloat(ActorMetricKey);
	}

	// Apply modification (considering stack count)
	const FUWModifierInstanceData* Instance = ActiveInstances.Find(Target);
	const int32 Stacks = Instance ? Instance->StackCount : 1;

	float NewValue = CurrentValue;

	for (int32 i = 0; i < Stacks; i++)
	{
		NewValue = ApplyModification(NewValue);
	}

	// Store new value
	if (TargetType == EUWModifierTarget::World || Target == nullptr)
	{
		Subsystem->SetWorldStateFloat(AffectedMetric, NewValue);
		UE_LOG(LogUEWorldsCore, Verbose, TEXT("Modifier %s: World metric %s: %f -> %f"),
			*PrimitiveID.ToString(), *AffectedMetric.ToString(), CurrentValue, NewValue);
	}
	else
	{
		const FName ActorMetricKey = *FString::Printf(TEXT("%s.%s"), *Target->GetName(), *AffectedMetric.ToString());
		Subsystem->SetWorldStateFloat(ActorMetricKey, NewValue);
		UE_LOG(LogUEWorldsCore, Verbose, TEXT("Modifier %s: Actor %s metric %s: %f -> %f"),
			*PrimitiveID.ToString(), *Target->GetName(), *AffectedMetric.ToString(), CurrentValue, NewValue);
	}
}

float AUWStateModifier::ApplyModification(float CurrentValue) const
{
	switch (ModifierType)
	{
	case EUWModifierType::Additive:
		return CurrentValue + Value;

	case EUWModifierType::Multiplicative:
		return CurrentValue * Value;

	case EUWModifierType::Override:
		return Value;

	case EUWModifierType::Clamp:
		return FMath::Clamp(CurrentValue, ClampMin, ClampMax);

	default:
		return CurrentValue;
	}
}
