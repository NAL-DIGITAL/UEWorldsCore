// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWLavaPool.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UWObjects.h"

AUWLavaPool::AUWLavaPool()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	LavaVFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("LavaVFX"));
	LavaVFX->SetupAttachment(RootComponent);
	LavaVFX->SetAutoActivate(false);
}

void AUWLavaPool::BeginPlay()
{
	Super::BeginPlay();

	OnActorEntered.AddDynamic(this, &AUWLavaPool::HandleActorEntered);
	OnActorExited.AddDynamic(this, &AUWLavaPool::HandleActorExited);

	if (LavaVFX)
	{
		if (NiagaraSystem)
		{
			LavaVFX->SetAsset(NiagaraSystem);
		}
		LavaVFX->Activate(true);
	}
}

void AUWLavaPool::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority())
	{
		return;
	}

	ApplyLavaEffects(DeltaTime);
}

void AUWLavaPool::HandleActorEntered(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return;
	}

	ActorsInLava.Add(Actor, GetWorld()->GetTimeSeconds());

	OnActorEnteredLava.Broadcast(this, Actor);
	K2_OnActorEnteredLava(Actor);
	K2_OnLavaSplash(Actor, Actor->GetActorLocation());

	// Instant kill
	if (bInstantKill)
	{
		DealDamage(Actor, 99999.0f);
	}

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("ActorEnteredLava"));
	Payload.RelatedActor = Actor;
	Payload.Location = Actor->GetActorLocation();
	SendSignal(FName(TEXT("ActorEnteredLava")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("LavaPool %s: %s entered lava"), *GetName(), *Actor->GetName());
}

void AUWLavaPool::HandleActorExited(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return;
	}

	ActorsInLava.Remove(Actor);

	UE_LOG(LogUWObjects, Verbose, TEXT("LavaPool %s: %s exited lava"), *GetName(), *Actor->GetName());
}

void AUWLavaPool::ApplyLavaEffects(float DeltaTime)
{
	const float CurrentTime = GetWorld()->GetTimeSeconds();
	TArray<TWeakObjectPtr<AActor>> ToRemove;

	for (auto& Pair : ActorsInLava)
	{
		AActor* Actor = Pair.Key.Get();
		if (!Actor)
		{
			ToRemove.Add(Pair.Key);
			continue;
		}

		float& LastTickTime = Pair.Value;

		// Apply damage on interval
		if (CurrentTime - LastTickTime >= DamageTickInterval)
		{
			const float DamageThisTick = DamagePerSecond * DamageTickInterval;
			LastTickTime = CurrentTime;

			DealDamage(Actor, DamageThisTick);
		}

		// Apply buoyancy every frame
		if (BuoyancyForce > 0.0f)
		{
			ApplyBuoyancy(Actor, DeltaTime);
		}
	}

	for (const auto& WeakActor : ToRemove)
	{
		ActorsInLava.Remove(WeakActor);
	}
}

void AUWLavaPool::DealDamage(AActor* Actor, float DamageAmount)
{
	if (!Actor)
	{
		return;
	}

	if (IUWDamageable* Damageable = Cast<IUWDamageable>(Actor))
	{
		FUWDamageContext Context;
		Context.Instigator = this;
		Context.DamageCauser = this;
		Context.BaseDamage = DamageAmount;
		Context.DamageType = LavaDamageTag;
		Context.HitLocation = Actor->GetActorLocation();
		Context.HitNormal = FVector::UpVector;

		Damageable->Execute_ApplyDamage(Actor, Context);
	}
}

void AUWLavaPool::ApplyBuoyancy(AActor* Actor, float DeltaTime)
{
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			// Apply upward force via velocity modification
			FVector CurrentVelocity = Movement->Velocity;
			CurrentVelocity.Z = FMath::Max(CurrentVelocity.Z, BuoyancyForce);
			Movement->Velocity = CurrentVelocity;
		}
	}
	else
	{
		// For physics actors, apply impulse
		if (UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Actor->GetRootComponent()))
		{
			if (PrimComp->IsSimulatingPhysics())
			{
				PrimComp->AddForce(FVector(0.0f, 0.0f, BuoyancyForce * PrimComp->GetMass()));
			}
		}
	}
}

void AUWLavaPool::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Deactivate")) || SignalName == FName(TEXT("Cool")))
	{
		Deactivate();
		if (LavaVFX)
		{
			LavaVFX->Deactivate();
		}
	}
	else if (SignalName == FName(TEXT("Activate")) || SignalName == FName(TEXT("Heat")))
	{
		Activate();
		if (LavaVFX)
		{
			LavaVFX->Activate(true);
		}
	}
}

void AUWLavaPool::Reset()
{
	Super::Reset();

	ActorsInLava.Empty();

	if (LavaVFX)
	{
		if (NiagaraSystem)
		{
			LavaVFX->SetAsset(NiagaraSystem);
		}
		LavaVFX->Activate(true);
	}
}
