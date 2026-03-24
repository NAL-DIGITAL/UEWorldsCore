// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWQuicksand.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "UWObjects.h"

AUWQuicksand::AUWQuicksand()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
}

void AUWQuicksand::BeginPlay()
{
	Super::BeginPlay();

	OnActorEntered.AddDynamic(this, &AUWQuicksand::HandleActorEntered);
	OnActorExited.AddDynamic(this, &AUWQuicksand::HandleActorExited);
}

void AUWQuicksand::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority())
	{
		return;
	}

	UpdateSinking(DeltaTime);
}

float AUWQuicksand::GetSinkDepth(AActor* Actor) const
{
	if (const FSinkState* State = SinkingActors.Find(Actor))
	{
		return State->CurrentDepth;
	}
	return 0.0f;
}

float AUWQuicksand::GetSinkPercent(AActor* Actor) const
{
	if (const FSinkState* State = SinkingActors.Find(Actor))
	{
		return FMath::Clamp(State->CurrentDepth / MaxSinkDepth, 0.0f, 1.0f);
	}
	return 0.0f;
}

void AUWQuicksand::HandleActorEntered(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return;
	}

	FSinkState State;
	State.EntryLocation = Actor->GetActorLocation();
	State.CurrentDepth = 0.0f;
	State.bSubmerged = false;

	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			State.OriginalWalkSpeed = Movement->MaxWalkSpeed;
		}
	}

	SinkingActors.Add(Actor, State);

	UE_LOG(LogUWObjects, Verbose, TEXT("Quicksand %s: %s entered"), *GetName(), *Actor->GetName());
}

void AUWQuicksand::HandleActorExited(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return;
	}

	if (FSinkState* State = SinkingActors.Find(Actor))
	{
		RestoreMovement(Actor, State->OriginalWalkSpeed);

		OnActorEscaped.Broadcast(this, Actor, State->CurrentDepth);
		K2_OnActorEscaped(Actor);

		// Send signal
		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("ActorEscaped"));
		Payload.RelatedActor = Actor;
		Payload.Value = State->CurrentDepth;
		SendSignal(FName(TEXT("ActorEscaped")), Payload);

		SinkingActors.Remove(Actor);

		UE_LOG(LogUWObjects, Verbose, TEXT("Quicksand %s: %s escaped"), *GetName(), *Actor->GetName());
	}
}

void AUWQuicksand::UpdateSinking(float DeltaTime)
{
	TArray<TWeakObjectPtr<AActor>> ToRemove;

	for (auto& Pair : SinkingActors)
	{
		AActor* Actor = Pair.Key.Get();
		if (!Actor)
		{
			ToRemove.Add(Pair.Key);
			continue;
		}

		FSinkState& State = Pair.Value;

		// Increase sink depth
		const float SinkPercent = FMath::Clamp(State.CurrentDepth / MaxSinkDepth, 0.0f, 1.0f);
		const float EffectiveSinkSpeed = SinkSpeed * (1.0f + SinkPercent); // Sinks faster as you go deeper
		State.CurrentDepth = FMath::Min(State.CurrentDepth + EffectiveSinkSpeed * DeltaTime, MaxSinkDepth);

		// Apply visual sinking by moving actor down
		FVector CurrentLocation = Actor->GetActorLocation();
		CurrentLocation.Z = State.EntryLocation.Z - State.CurrentDepth;
		Actor->SetActorLocation(CurrentLocation);

		// Apply movement slow based on depth
		ApplySinkSlow(Actor, FMath::Clamp(State.CurrentDepth / MaxSinkDepth, 0.0f, 1.0f), State.OriginalWalkSpeed);

		// Broadcast sinking event
		OnActorSinking.Broadcast(this, Actor, State.CurrentDepth);
		K2_OnActorSinking(Actor, State.CurrentDepth);

		// Check submersion
		if (State.CurrentDepth >= MaxSinkDepth && !State.bSubmerged)
		{
			State.bSubmerged = true;
			OnActorSubmerged.Broadcast(this, Actor, State.CurrentDepth);
			K2_OnActorSubmerged(Actor);

			// Send signal
			FUWSignalPayload Payload;
			Payload.SignalName = FName(TEXT("ActorSubmerged"));
			Payload.RelatedActor = Actor;
			Payload.Value = MaxSinkDepth;
			SendSignal(FName(TEXT("ActorSubmerged")), Payload);

			UE_LOG(LogUWObjects, Verbose, TEXT("Quicksand %s: %s fully submerged"), *GetName(), *Actor->GetName());
		}

		// Apply damage at max depth
		if (State.bSubmerged && DamageAtMaxDepth > 0.0f)
		{
			DealSubmersionDamage(Actor, DamageAtMaxDepth * DeltaTime);
		}
	}

	for (const auto& WeakActor : ToRemove)
	{
		SinkingActors.Remove(WeakActor);
	}
}

void AUWQuicksand::ApplySinkSlow(AActor* Actor, float SinkPercent, float OriginalSpeed)
{
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			const float SpeedMultiplier = 1.0f - (MaxSlowFactor * SinkPercent);
			Movement->MaxWalkSpeed = OriginalSpeed * FMath::Max(SpeedMultiplier, 0.1f);
		}
	}
}

void AUWQuicksand::RestoreMovement(AActor* Actor, float OriginalSpeed)
{
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->MaxWalkSpeed = OriginalSpeed;
		}
	}
}

void AUWQuicksand::DealSubmersionDamage(AActor* Actor, float DamageAmount)
{
	if (IUWDamageable* Damageable = Cast<IUWDamageable>(Actor))
	{
		FUWDamageContext Context;
		Context.Instigator = this;
		Context.DamageCauser = this;
		Context.BaseDamage = DamageAmount;
		Context.DamageType = DamageTypeTag;
		Context.HitLocation = Actor->GetActorLocation();

		Damageable->Execute_ApplyDamage(Actor, Context);
	}
}

void AUWQuicksand::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Solidify")) || SignalName == FName(TEXT("Deactivate")))
	{
		// Release all sinking actors
		for (auto& Pair : SinkingActors)
		{
			if (AActor* Actor = Pair.Key.Get())
			{
				RestoreMovement(Actor, Pair.Value.OriginalWalkSpeed);
			}
		}
		SinkingActors.Empty();
		Deactivate();
	}
}

void AUWQuicksand::Reset()
{
	Super::Reset();

	for (auto& Pair : SinkingActors)
	{
		if (AActor* Actor = Pair.Key.Get())
		{
			RestoreMovement(Actor, Pair.Value.OriginalWalkSpeed);

			// Restore to entry position
			FVector Location = Actor->GetActorLocation();
			Location.Z = Pair.Value.EntryLocation.Z;
			Actor->SetActorLocation(Location);
		}
	}
	SinkingActors.Empty();
}
