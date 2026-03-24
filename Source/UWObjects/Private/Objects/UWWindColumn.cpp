// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWWindColumn.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UWObjects.h"

AUWWindColumn::AUWWindColumn()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
}

void AUWWindColumn::BeginPlay()
{
	Super::BeginPlay();

	OnActorEntered.AddDynamic(this, &AUWWindColumn::HandleActorEntered);
	OnActorExited.AddDynamic(this, &AUWWindColumn::HandleActorExited);
}

void AUWWindColumn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (IsActive() && !IsDisabled())
	{
		ApplyWindForce(DeltaTime);
	}
}

FVector AUWWindColumn::GetCurrentWindDirection() const
{
	FVector Direction = WindDirection.GetSafeNormal();

	if (bOscillating && OscillationPeriod > 0.0f && GetWorld())
	{
		const float Time = GetWorld()->GetTimeSeconds();
		const float OscillationFactor = FMath::Sin(Time * 2.0f * PI / OscillationPeriod);
		Direction *= OscillationFactor;
	}

	return Direction;
}

FVector AUWWindColumn::GetCurrentWindForceVector() const
{
	return GetCurrentWindDirection() * WindForce;
}

void AUWWindColumn::HandleActorEntered(AUWZone* Zone, AActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	WindAffectedActors.Add(Actor);

	OnActorEnteredWind.Broadcast(this, Actor);
	K2_OnActorEnteredWind(Actor);

	UE_LOG(LogUWObjects, Verbose, TEXT("WindColumn %s: %s entered wind zone"), *GetName(), *Actor->GetName());
}

void AUWWindColumn::HandleActorExited(AUWZone* Zone, AActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	WindAffectedActors.Remove(Actor);

	OnActorExitedWind.Broadcast(this, Actor);
	K2_OnActorExitedWind(Actor);

	UE_LOG(LogUWObjects, Verbose, TEXT("WindColumn %s: %s exited wind zone"), *GetName(), *Actor->GetName());
}

void AUWWindColumn::ApplyWindForce(float DeltaTime)
{
	const FVector ForceVector = GetCurrentWindForceVector();

	TArray<TWeakObjectPtr<AActor>> ToRemove;

	for (const TWeakObjectPtr<AActor>& WeakActor : WindAffectedActors)
	{
		AActor* Actor = WeakActor.Get();
		if (!Actor)
		{
			ToRemove.Add(WeakActor);
			continue;
		}

		if (ACharacter* Character = Cast<ACharacter>(Actor))
		{
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				if (bOverrideVelocity)
				{
					// Override velocity in the wind direction
					FVector CurrentVelocity = Movement->Velocity;
					const FVector WindDir = ForceVector.GetSafeNormal();
					// Remove existing velocity in wind direction
					CurrentVelocity -= WindDir * (CurrentVelocity | WindDir);
					// Add wind velocity
					CurrentVelocity += ForceVector * DeltaTime;
					Movement->Velocity = CurrentVelocity;
				}
				else
				{
					// Additive: apply as a launch velocity per frame
					Movement->AddForce(ForceVector);
				}

				// If wind has upward component and character is falling, switch to falling mode
				if (ForceVector.Z > 0.0f && Movement->MovementMode == MOVE_Walking)
				{
					Movement->SetMovementMode(MOVE_Falling);
				}
			}
		}
		else
		{
			// For physics actors
			if (UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Actor->GetRootComponent()))
			{
				if (PrimComp->IsSimulatingPhysics())
				{
					PrimComp->AddForce(ForceVector * PrimComp->GetMass());
				}
			}
		}
	}

	for (const auto& WeakActor : ToRemove)
	{
		WindAffectedActors.Remove(WeakActor);
	}
}

void AUWWindColumn::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("SetDirection")))
	{
		WindDirection = Payload.Location.GetSafeNormal();
		if (WindDirection.IsNearlyZero())
		{
			WindDirection = FVector(0.0f, 0.0f, 1.0f);
		}

		UE_LOG(LogUWObjects, Verbose, TEXT("WindColumn %s: Direction set to %s"),
			*GetName(), *WindDirection.ToString());
	}
	else if (SignalName == FName(TEXT("SetForce")))
	{
		WindForce = FMath::Max(0.0f, Payload.Value);

		UE_LOG(LogUWObjects, Verbose, TEXT("WindColumn %s: Force set to %.1f"),
			*GetName(), WindForce);
	}
	else if (SignalName == FName(TEXT("Deactivate")))
	{
		Deactivate();
	}
	else if (SignalName == FName(TEXT("Activate")))
	{
		Activate();
	}
}

void AUWWindColumn::Reset()
{
	Super::Reset();

	WindAffectedActors.Empty();
}
