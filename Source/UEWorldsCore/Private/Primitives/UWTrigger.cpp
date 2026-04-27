// Copyright NALWorlds Team. All Rights Reserved.

#include "Primitives/UWTrigger.h"
#include "Primitives/UWZone.h"
#include "Primitives/UWEvent.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "Core/UWSubsystem.h"
#include "UEWorldsCore.h"
#include "TimerManager.h"

AUWTrigger::AUWTrigger()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AUWTrigger::BeginPlay()
{
	Super::BeginPlay();
	SubscribeToZones();
}

void AUWTrigger::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnsubscribeFromZones();

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(DelayedFireHandle);
	}

	Super::EndPlay(EndPlayReason);
}

bool AUWTrigger::CanFire() const
{
	if (!IsActive())
	{
		return false;
	}

	switch (Mode)
	{
	case EUWTriggerMode::Once:
		return !bHasTriggered;

	case EUWTriggerMode::OncePerActor:
		return true; // Checked per-actor in Fire()

	case EUWTriggerMode::Repeatable:
		return !IsOnCooldown();

	case EUWTriggerMode::Toggle:
		return !IsOnCooldown();

	default:
		return true;
	}
}

bool AUWTrigger::IsOnCooldown() const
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

	const float CurrentTime = World->GetTimeSeconds();
	return (CurrentTime - LastTriggerTime) < Cooldown;
}

bool AUWTrigger::EvaluateConditions(AActor* InstigatorActor)
{
	if (Conditions.Num() == 0)
	{
		return true;
	}

	int32 PassedConditions = 0;

	for (const FUWTriggerConditionDef& Condition : Conditions)
	{
		const bool bPassed = EvaluateCondition(Condition, InstigatorActor);

		if (bPassed)
		{
			PassedConditions++;

			if (!bRequireAllConditions)
			{
				// OR mode: one passed is enough
				return true;
			}
		}
		else
		{
			if (bRequireAllConditions)
			{
				// AND mode: one failure is enough
				return false;
			}
		}
	}

	if (bRequireAllConditions)
	{
		return PassedConditions == Conditions.Num();
	}
	else
	{
		return PassedConditions > 0;
	}
}

bool AUWTrigger::EvaluateCondition(const FUWTriggerConditionDef& Condition, AActor* InstigatorActor)
{
	switch (Condition.Type)
	{
	case EUWTriggerCondition::ZoneEnter:
	case EUWTriggerCondition::ZoneExit:
		// These are handled by zone event subscriptions
		// For manual evaluation, check if instigator is in zone
		if (AUWZone* Zone = Condition.Zone.Get())
		{
			const bool bInZone = Zone->ContainsActor(InstigatorActor);
			return (Condition.Type == EUWTriggerCondition::ZoneEnter) ? bInZone : !bInZone;
		}
		return false;

	case EUWTriggerCondition::ZoneOccupied:
		if (AUWZone* Zone = Condition.Zone.Get())
		{
			return Zone->GetActorCount() >= Condition.MinOccupants;
		}
		return false;

	case EUWTriggerCondition::ZoneEmpty:
		if (AUWZone* Zone = Condition.Zone.Get())
		{
			return Zone->GetActorCount() == 0;
		}
		return false;

	case EUWTriggerCondition::MetricThreshold:
		if (UUWSubsystem* Subsystem = UUWSubsystem::Get(this))
		{
			const float CurrentValue = Subsystem->GetWorldStateFloat(Condition.MetricKey);

			switch (Condition.ComparisonOp)
			{
			case EUWComparisonOp::Equal:
				return FMath::IsNearlyEqual(CurrentValue, Condition.ThresholdValue);
			case EUWComparisonOp::NotEqual:
				return !FMath::IsNearlyEqual(CurrentValue, Condition.ThresholdValue);
			case EUWComparisonOp::Greater:
				return CurrentValue > Condition.ThresholdValue;
			case EUWComparisonOp::GreaterOrEqual:
				return CurrentValue >= Condition.ThresholdValue;
			case EUWComparisonOp::Less:
				return CurrentValue < Condition.ThresholdValue;
			case EUWComparisonOp::LessOrEqual:
				return CurrentValue <= Condition.ThresholdValue;
			}
		}
		return false;

	case EUWTriggerCondition::TimeElapsed:
		if (const UWorld* World = GetWorld())
		{
			return World->GetTimeSeconds() >= Condition.TimeSeconds;
		}
		return false;

	case EUWTriggerCondition::EventReceived:
		// EventReceived is typically handled through event subscriptions
		// For manual evaluation, always return false (event-driven)
		return false;

	case EUWTriggerCondition::PlayerCount:
		if (const UWorld* World = GetWorld())
		{
			int32 PlayerCount = 0;
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				if (It->IsValid())
				{
					PlayerCount++;
				}
			}

			switch (Condition.PlayerCountComparisonOp)
			{
			case EUWComparisonOp::Equal:
				return PlayerCount == Condition.RequiredPlayerCount;
			case EUWComparisonOp::NotEqual:
				return PlayerCount != Condition.RequiredPlayerCount;
			case EUWComparisonOp::Greater:
				return PlayerCount > Condition.RequiredPlayerCount;
			case EUWComparisonOp::GreaterOrEqual:
				return PlayerCount >= Condition.RequiredPlayerCount;
			case EUWComparisonOp::Less:
				return PlayerCount < Condition.RequiredPlayerCount;
			case EUWComparisonOp::LessOrEqual:
				return PlayerCount <= Condition.RequiredPlayerCount;
			}
		}
		return false;

	case EUWTriggerCondition::Custom:
		return EvaluateCustomCondition(Condition, InstigatorActor);

	default:
		return false;
	}
}

bool AUWTrigger::EvaluateCustomCondition_Implementation(const FUWTriggerConditionDef& Condition, AActor* InstigatorActor)
{
	// Default implementation returns false
	// Override in Blueprint or C++ subclass
	return false;
}

void AUWTrigger::Fire(AActor* InstigatorActor)
{
	if (!CanFire())
	{
		return;
	}

	// Check OncePerActor mode
	if (Mode == EUWTriggerMode::OncePerActor && InstigatorActor)
	{
		if (TriggeredByActors.Contains(InstigatorActor))
		{
			return;
		}
	}

	// Handle delay
	if (Delay > 0.0f)
	{
		PendingInstigator = InstigatorActor;

		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(
				DelayedFireHandle,
				FTimerDelegate::CreateWeakLambda(this, [this]()
				{
					AActor* DelayedInstigator = PendingInstigator.Get();
					// PendingInstigator may have been destroyed during delay — safe to pass nullptr
					Internal_Fire(DelayedInstigator);
				}),
				Delay,
				false
			);
		}
	}
	else
	{
		Internal_Fire(InstigatorActor);
	}
}

void AUWTrigger::Internal_Fire(AActor* InstigatorActor)
{
	if (!IsActive())
	{
		return;
	}

	// Update state
	bHasTriggered = true;
	TriggerCount++;

	if (const UWorld* World = GetWorld())
	{
		LastTriggerTime = World->GetTimeSeconds();
	}

	// Track actor for OncePerActor mode
	if (Mode == EUWTriggerMode::OncePerActor && InstigatorActor)
	{
		TriggeredByActors.Add(InstigatorActor);
	}

	// Handle toggle mode
	if (Mode == EUWTriggerMode::Toggle)
	{
		bToggleState = !bToggleState;
	}

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Trigger %s fired (count: %d)"), *PrimitiveID.ToString(), TriggerCount);

	// Broadcast event
	if (!OutputEventID.IsNone())
	{
		if (UUWGameplayMessageSubsystem* MsgSys = UUWGameplayMessageSubsystem::Get(this))
		{
			FGameplayTag Channel = FGameplayTag::RequestGameplayTag(OutputEventID, false);
			if (Channel.IsValid())
			{
				FUWGameplayMessage Msg;
				Msg.Source = this;
				Msg.Target = InstigatorActor;
				Msg.Location = GetActorLocation();
				MsgSys->BroadcastMessage(Channel, Msg);
			}
		}
	}

	// Execute linked events
	for (const TSoftObjectPtr<AUWEvent>& EventRef : LinkedEvents)
	{
		if (AUWEvent* Event = EventRef.Get())
		{
			Event->Execute(InstigatorActor);
		}
	}

	// Fire delegates
	OnTriggerFired.Broadcast(this, InstigatorActor);
	K2_OnTriggerFired(InstigatorActor);  // Parameter renamed to TriggerInstigator in header for UHT
}

void AUWTrigger::Reset()
{
	Super::Reset();

	bHasTriggered = false;
	bToggleState = false;
	TriggerCount = 0;
	LastTriggerTime = -9999.0f;
	TriggeredByActors.Empty();
	PendingInstigator.Reset();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DelayedFireHandle);
	}

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Trigger %s reset"), *PrimitiveID.ToString());
}

void AUWTrigger::SubscribeToZones()
{
	for (const FUWTriggerConditionDef& Condition : Conditions)
	{
		if (Condition.Type == EUWTriggerCondition::ZoneEnter ||
			Condition.Type == EUWTriggerCondition::ZoneExit ||
			Condition.Type == EUWTriggerCondition::ZoneOccupied ||
			Condition.Type == EUWTriggerCondition::ZoneEmpty)
		{
			if (AUWZone* Zone = Condition.Zone.Get())
			{
				// Subscribe to enter events
				if (!ZoneEnterHandles.Contains(Zone))
				{
					Zone->OnActorEntered.AddDynamic(this, &AUWTrigger::OnZoneActorEntered);
					ZoneEnterHandles.Add(Zone, FDelegateHandle());
				}

				// Subscribe to exit events
				if (!ZoneExitHandles.Contains(Zone))
				{
					Zone->OnActorExited.AddDynamic(this, &AUWTrigger::OnZoneActorExited);
					ZoneExitHandles.Add(Zone, FDelegateHandle());
				}
			}
		}
	}
}

void AUWTrigger::UnsubscribeFromZones()
{
	for (auto& Pair : ZoneEnterHandles)
	{
		if (AUWZone* Zone = Pair.Key.Get())
		{
			Zone->OnActorEntered.RemoveDynamic(this, &AUWTrigger::OnZoneActorEntered);
		}
	}
	ZoneEnterHandles.Empty();

	for (auto& Pair : ZoneExitHandles)
	{
		if (AUWZone* Zone = Pair.Key.Get())
		{
			Zone->OnActorExited.RemoveDynamic(this, &AUWTrigger::OnZoneActorExited);
		}
	}
	ZoneExitHandles.Empty();
}

void AUWTrigger::OnZoneActorEntered(AUWZone* Zone, AActor* Actor)
{
	if (!IsActive())
	{
		return;
	}

	// Check if any condition matches this zone enter
	bool bShouldFire = false;

	for (const FUWTriggerConditionDef& Condition : Conditions)
	{
		if (Condition.Zone.Get() == Zone)
		{
			if (Condition.Type == EUWTriggerCondition::ZoneEnter)
			{
				if (bRequireAllConditions)
				{
					// Need to check all conditions
					if (EvaluateConditions(Actor))
					{
						bShouldFire = true;
					}
				}
				else
				{
					// OR mode: this condition alone is enough
					bShouldFire = true;
				}
				break;
			}
			else if (Condition.Type == EUWTriggerCondition::ZoneOccupied)
			{
				if (Zone->GetActorCount() >= Condition.MinOccupants)
				{
					if (bRequireAllConditions)
					{
						if (EvaluateConditions(Actor))
						{
							bShouldFire = true;
						}
					}
					else
					{
						bShouldFire = true;
					}
				}
				break;
			}
		}
	}

	if (bShouldFire)
	{
		Fire(Actor);
	}
}

void AUWTrigger::OnZoneActorExited(AUWZone* Zone, AActor* Actor)
{
	if (!IsActive())
	{
		return;
	}

	// Check if any condition matches this zone exit
	bool bShouldFire = false;

	for (const FUWTriggerConditionDef& Condition : Conditions)
	{
		if (Condition.Zone.Get() == Zone)
		{
			if (Condition.Type == EUWTriggerCondition::ZoneExit)
			{
				if (bRequireAllConditions)
				{
					if (EvaluateConditions(Actor))
					{
						bShouldFire = true;
					}
				}
				else
				{
					bShouldFire = true;
				}
				break;
			}
			else if (Condition.Type == EUWTriggerCondition::ZoneEmpty)
			{
				if (Zone->GetActorCount() == 0)
				{
					if (bRequireAllConditions)
					{
						if (EvaluateConditions(Actor))
						{
							bShouldFire = true;
						}
					}
					else
					{
						bShouldFire = true;
					}
				}
				break;
			}
		}
	}

	if (bShouldFire)
	{
		Fire(Actor);
	}
}
