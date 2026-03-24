// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWSpeedBoostZone.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "UWObjects.h"

AUWSpeedBoostZone::AUWSpeedBoostZone()
{
	bReplicates = true;
}

void AUWSpeedBoostZone::BeginPlay()
{
	Super::BeginPlay();

	OnActorEntered.AddDynamic(this, &AUWSpeedBoostZone::HandleActorEntered);
	OnActorExited.AddDynamic(this, &AUWSpeedBoostZone::HandleActorExited);
}

void AUWSpeedBoostZone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveAllBoosts();
	Super::EndPlay(EndPlayReason);
}

void AUWSpeedBoostZone::HandleActorEntered(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return;
	}

	if (IsDisabled() || !IsActive())
	{
		return;
	}

	if (!IsEligible(Actor))
	{
		return;
	}

	ApplyBoost(Actor);
}

void AUWSpeedBoostZone::HandleActorExited(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return;
	}

	FBoostedActorInfo* Info = BoostedActors.Find(Actor);
	if (!Info)
	{
		return;
	}

	Info->bInsideZone = false;

	if (BoostDuration > 0.0f && GetWorld())
	{
		// Keep boost for BoostDuration after leaving
		TWeakObjectPtr<AActor> WeakActor = Actor;
		GetWorld()->GetTimerManager().SetTimer(
			Info->ExpiryTimer,
			[this, WeakActor]()
			{
				OnBoostExpired(WeakActor);
			},
			BoostDuration,
			false
		);

		UE_LOG(LogUWObjects, Verbose, TEXT("SpeedBoostZone %s: %s left zone, boost expires in %.1f seconds"),
			*GetName(), *Actor->GetName(), BoostDuration);
	}
	else
	{
		// Remove boost immediately
		RemoveBoost(Actor);
	}
}

bool AUWSpeedBoostZone::IsEligible(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		return bAffectsCharacters;
	}

	if (Cast<APawn>(Actor))
	{
		// Non-character pawn => treat as vehicle
		return bAffectsVehicles;
	}

	return false;
}

void AUWSpeedBoostZone::ApplyBoost(AActor* Actor)
{
	if (BoostedActors.Contains(Actor))
	{
		// Already boosted: if re-entering zone, cancel expiry timer
		FBoostedActorInfo& Info = BoostedActors[Actor];
		Info.bInsideZone = true;
		if (GetWorld())
		{
			GetWorld()->GetTimerManager().ClearTimer(Info.ExpiryTimer);
		}
		return;
	}

	FBoostedActorInfo Info;
	Info.Actor = Actor;
	Info.bInsideZone = true;

	// Apply speed multiplier to character movement
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* CMC = Character->GetCharacterMovement())
		{
			Info.OriginalMaxWalkSpeed = CMC->MaxWalkSpeed;
			CMC->MaxWalkSpeed *= SpeedMultiplier;

			// Apply directional boost if specified
			if (!BoostDirection.IsNearlyZero())
			{
				const FVector NormalizedDir = BoostDirection.GetSafeNormal();
				Character->LaunchCharacter(NormalizedDir * CMC->MaxWalkSpeed * 0.5f, false, false);
			}
		}
	}
	else if (APawn* Pawn = Cast<APawn>(Actor))
	{
		// For non-character pawns (vehicles), try physics impulse
		UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Pawn->GetRootComponent());
		if (PrimComp && PrimComp->IsSimulatingPhysics())
		{
			FVector ImpulseDir = BoostDirection.IsNearlyZero() ? Pawn->GetActorForwardVector() : BoostDirection.GetSafeNormal();
			PrimComp->AddImpulse(ImpulseDir * SpeedMultiplier * 1000.0f, NAME_None, true);
			Info.OriginalMaxWalkSpeed = 0.0f; // No walk speed for vehicles
		}
	}

	BoostedActors.Add(Actor, Info);

	OnActorBoosted.Broadcast(this, Actor);
	K2_OnActorBoosted(Actor);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Boosted"));
	Payload.bBoolValue = true;
	Payload.Value = SpeedMultiplier;
	Payload.RelatedActor = Actor;
	Payload.Location = Actor->GetActorLocation();
	SendSignal(FName(TEXT("Boosted")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("SpeedBoostZone %s: Boosted %s (%.1fx speed)"),
		*GetName(), *Actor->GetName(), SpeedMultiplier);
}

void AUWSpeedBoostZone::RemoveBoost(AActor* Actor)
{
	FBoostedActorInfo Info;
	if (!BoostedActors.RemoveAndCopyValue(Actor, Info))
	{
		return;
	}

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(Info.ExpiryTimer);
	}

	// Restore original speed
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* CMC = Character->GetCharacterMovement())
		{
			CMC->MaxWalkSpeed = Info.OriginalMaxWalkSpeed;
		}
	}

	K2_OnBoostExpired(Actor);

	UE_LOG(LogUWObjects, Verbose, TEXT("SpeedBoostZone %s: Removed boost from %s"),
		*GetName(), *Actor->GetName());
}

void AUWSpeedBoostZone::OnBoostExpired(TWeakObjectPtr<AActor> WeakActor)
{
	AActor* Actor = WeakActor.Get();
	if (!Actor)
	{
		BoostedActors.Remove(WeakActor);
		return;
	}

	// Only remove if still outside zone
	FBoostedActorInfo* Info = BoostedActors.Find(Actor);
	if (Info && !Info->bInsideZone)
	{
		RemoveBoost(Actor);
	}
}

void AUWSpeedBoostZone::RemoveAllBoosts()
{
	TArray<TWeakObjectPtr<AActor>> ActorsToClean;
	BoostedActors.GetKeys(ActorsToClean);

	for (const TWeakObjectPtr<AActor>& WeakActor : ActorsToClean)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			RemoveBoost(Actor);
		}
	}

	BoostedActors.Empty();
}

void AUWSpeedBoostZone::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("SetMultiplier")))
	{
		SpeedMultiplier = FMath::Clamp(Payload.Value, 0.1f, 10.0f);
	}
	else if (SignalName == FName(TEXT("SetActive")))
	{
		if (Payload.bBoolValue)
		{
			Activate();
		}
		else
		{
			RemoveAllBoosts();
			Deactivate();
		}
	}
}

void AUWSpeedBoostZone::Reset()
{
	Super::Reset();
	RemoveAllBoosts();
}
