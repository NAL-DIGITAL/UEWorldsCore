// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWFreezeTrap.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "UWObjects.h"

AUWFreezeTrap::AUWFreezeTrap()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
}

void AUWFreezeTrap::BeginPlay()
{
	Super::BeginPlay();

	OnActorEntered.AddDynamic(this, &AUWFreezeTrap::HandleActorEntered);
	OnActorExited.AddDynamic(this, &AUWFreezeTrap::HandleActorExited);
}

void AUWFreezeTrap::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority())
	{
		return;
	}

	UpdateSlowAndFreeze(DeltaTime);
}

float AUWFreezeTrap::GetSlowAccumulation(AActor* Actor) const
{
	if (const FSlowState* State = AffectedActors.Find(Actor))
	{
		return State->Accumulation;
	}
	return 0.0f;
}

bool AUWFreezeTrap::IsActorFrozen(AActor* Actor) const
{
	if (const FSlowState* State = AffectedActors.Find(Actor))
	{
		return State->bFrozen;
	}
	return false;
}

void AUWFreezeTrap::HandleActorEntered(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return;
	}

	FSlowState& State = AffectedActors.FindOrAdd(Actor);
	State.bInZone = true;

	UE_LOG(LogUWObjects, Verbose, TEXT("FreezeTrap %s: %s entered freeze zone"), *GetName(), *Actor->GetName());
}

void AUWFreezeTrap::HandleActorExited(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return;
	}

	if (FSlowState* State = AffectedActors.Find(Actor))
	{
		State->bInZone = false;
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("FreezeTrap %s: %s exited freeze zone"), *GetName(), *Actor->GetName());
}

void AUWFreezeTrap::UpdateSlowAndFreeze(float DeltaTime)
{
	TArray<TWeakObjectPtr<AActor>> ToRemove;

	for (auto& Pair : AffectedActors)
	{
		AActor* Actor = Pair.Key.Get();
		if (!Actor)
		{
			ToRemove.Add(Pair.Key);
			continue;
		}

		FSlowState& State = Pair.Value;

		// Handle frozen state
		if (State.bFrozen)
		{
			State.FreezeTimeRemaining -= DeltaTime;
			if (State.FreezeTimeRemaining <= 0.0f)
			{
				ThawActor(Actor);
				State.bFrozen = false;
				State.Accumulation = 0.0f;

				// If no longer in zone, remove entirely
				if (!State.bInZone)
				{
					RemoveSlowFromActor(Actor);
					ToRemove.Add(Pair.Key);
				}
			}
			continue;
		}

		// Build up or decay slow
		if (State.bInZone)
		{
			State.Accumulation = FMath::Min(1.0f, State.Accumulation + SlowBuildRate * DeltaTime);

			// Apply slow
			const float CurrentSlow = SlowPercent * State.Accumulation;
			ApplySlowToActor(Actor, CurrentSlow);

			// Check freeze threshold
			if (State.Accumulation >= FreezeThreshold)
			{
				FreezeActor(Actor);
				State.bFrozen = true;
				State.FreezeTimeRemaining = FreezeDuration;
			}
		}
		else
		{
			// Decay slow when outside zone
			State.Accumulation = FMath::Max(0.0f, State.Accumulation - SlowDecayRate * DeltaTime);

			if (State.Accumulation > 0.0f)
			{
				const float CurrentSlow = SlowPercent * State.Accumulation;
				ApplySlowToActor(Actor, CurrentSlow);
			}
			else
			{
				// Fully decayed, remove tracking
				RemoveSlowFromActor(Actor);
				ToRemove.Add(Pair.Key);
			}
		}
	}

	for (const auto& WeakActor : ToRemove)
	{
		AffectedActors.Remove(WeakActor);
	}
}

void AUWFreezeTrap::ApplySlowToActor(AActor* Actor, float SlowFactor)
{
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			// Reduce max walk speed proportionally
			const float SpeedMultiplier = FMath::Clamp(1.0f - SlowFactor, 0.0f, 1.0f);
			Movement->MaxWalkSpeed = Movement->GetClass()->GetDefaultObject<UCharacterMovementComponent>()->MaxWalkSpeed * SpeedMultiplier;
		}
	}
}

void AUWFreezeTrap::RemoveSlowFromActor(AActor* Actor)
{
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			// Restore default speed
			Movement->MaxWalkSpeed = Movement->GetClass()->GetDefaultObject<UCharacterMovementComponent>()->MaxWalkSpeed;
		}
	}
}

void AUWFreezeTrap::FreezeActor(AActor* Actor)
{
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->DisableMovement();
		}
	}

	OnActorFrozen.Broadcast(this, Actor);
	K2_OnActorFrozen(Actor);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Frozen"));
	Payload.bBoolValue = true;
	Payload.Value = FreezeDuration;
	Payload.RelatedActor = Actor;
	SendSignal(FName(TEXT("Frozen")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("FreezeTrap %s: %s frozen for %.1fs"),
		*GetName(), *Actor->GetName(), FreezeDuration);
}

void AUWFreezeTrap::ThawActor(AActor* Actor)
{
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->SetMovementMode(MOVE_Walking);
		}
	}

	OnActorThawed.Broadcast(this, Actor);
	K2_OnActorThawed(Actor);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Thawed"));
	Payload.bBoolValue = false;
	Payload.Value = 0.0f;
	Payload.RelatedActor = Actor;
	SendSignal(FName(TEXT("Thawed")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("FreezeTrap %s: %s thawed"), *GetName(), *Actor->GetName());
}

void AUWFreezeTrap::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Deactivate")) || SignalName == FName(TEXT("Thaw")))
	{
		// Thaw all frozen actors and clear tracking
		for (auto& Pair : AffectedActors)
		{
			if (AActor* Actor = Pair.Key.Get())
			{
				if (Pair.Value.bFrozen)
				{
					ThawActor(Actor);
				}
				RemoveSlowFromActor(Actor);
			}
		}
		AffectedActors.Empty();
	}
}

void AUWFreezeTrap::Reset()
{
	Super::Reset();

	for (auto& Pair : AffectedActors)
	{
		if (AActor* Actor = Pair.Key.Get())
		{
			if (Pair.Value.bFrozen)
			{
				ThawActor(Actor);
			}
			RemoveSlowFromActor(Actor);
		}
	}
	AffectedActors.Empty();
}
