// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWFireTrap.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "UWObjects.h"

AUWFireTrap::AUWFireTrap()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	FireVFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("FireVFX"));
	FireVFX->SetupAttachment(RootComponent);
	FireVFX->SetAutoActivate(false);
}

void AUWFireTrap::BeginPlay()
{
	Super::BeginPlay();

	OnActorEntered.AddDynamic(this, &AUWFireTrap::HandleActorEntered);
	OnActorExited.AddDynamic(this, &AUWFireTrap::HandleActorExited);

	// Activate VFX
	if (FireVFX)
	{
		if (NiagaraSystem)
		{
			FireVFX->SetAsset(NiagaraSystem);
		}
		FireVFX->Activate(true);
	}
}

void AUWFireTrap::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority())
	{
		return;
	}

	ApplyZoneDamage(DeltaTime);
	UpdateBurnDOT(DeltaTime);
}

void AUWFireTrap::HandleActorEntered(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return;
	}

	InZoneActors.Add(Actor, GetWorld()->GetTimeSeconds());

	// Remove from burning list if re-entering zone
	BurningActors.Remove(Actor);

	OnActorIgnited.Broadcast(this, Actor);
	K2_OnActorIgnited(Actor);

	UE_LOG(LogUWObjects, Verbose, TEXT("FireTrap %s: %s entered fire zone"), *GetName(), *Actor->GetName());
}

void AUWFireTrap::HandleActorExited(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return;
	}

	InZoneActors.Remove(Actor);

	// Start burn DOT if applicable
	if (BurnDuration > 0.0f && BurnDamagePerSecond > 0.0f)
	{
		FBurnState State;
		State.RemainingTime = BurnDuration;
		State.LastTickTime = GetWorld()->GetTimeSeconds();
		BurningActors.Add(Actor, State);

		UE_LOG(LogUWObjects, Verbose, TEXT("FireTrap %s: %s burning for %.1fs"), *GetName(), *Actor->GetName(), BurnDuration);
	}
}

void AUWFireTrap::ApplyZoneDamage(float DeltaTime)
{
	const float CurrentTime = GetWorld()->GetTimeSeconds();
	TArray<TWeakObjectPtr<AActor>> ToRemove;

	for (auto& Pair : InZoneActors)
	{
		AActor* Actor = Pair.Key.Get();
		if (!Actor)
		{
			ToRemove.Add(Pair.Key);
			continue;
		}

		float& LastTickTime = Pair.Value;
		if (CurrentTime - LastTickTime >= DamageTickInterval)
		{
			const float DamageThisTick = DamagePerSecond * DamageTickInterval;
			LastTickTime = CurrentTime;

			DealDamage(Actor, DamageThisTick);
		}
	}

	for (const auto& WeakActor : ToRemove)
	{
		InZoneActors.Remove(WeakActor);
	}
}

void AUWFireTrap::UpdateBurnDOT(float DeltaTime)
{
	const float CurrentTime = GetWorld()->GetTimeSeconds();
	TArray<TWeakObjectPtr<AActor>> ToRemove;

	for (auto& Pair : BurningActors)
	{
		AActor* Actor = Pair.Key.Get();
		if (!Actor)
		{
			ToRemove.Add(Pair.Key);
			continue;
		}

		FBurnState& State = Pair.Value;
		State.RemainingTime -= DeltaTime;

		if (State.RemainingTime <= 0.0f)
		{
			ToRemove.Add(Pair.Key);
			OnActorBurnEnded.Broadcast(this, Actor);
			K2_OnActorBurnEnded(Actor);

			UE_LOG(LogUWObjects, Verbose, TEXT("FireTrap %s: %s burn ended"), *GetName(), *Actor->GetName());
			continue;
		}

		if (CurrentTime - State.LastTickTime >= DamageTickInterval)
		{
			const float DamageThisTick = BurnDamagePerSecond * DamageTickInterval;
			State.LastTickTime = CurrentTime;

			DealDamage(Actor, DamageThisTick);
		}
	}

	for (const auto& WeakActor : ToRemove)
	{
		BurningActors.Remove(WeakActor);
	}
}

void AUWFireTrap::DealDamage(AActor* Actor, float DamageAmount)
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
		Context.DamageType = FireDamageTag;
		Context.HitLocation = Actor->GetActorLocation();

		Damageable->Execute_ApplyDamage(Actor, Context);
	}
}

void AUWFireTrap::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Extinguish")) || SignalName == FName(TEXT("Deactivate")))
	{
		// Clear all burning actors
		for (auto& Pair : BurningActors)
		{
			if (AActor* Actor = Pair.Key.Get())
			{
				OnActorBurnEnded.Broadcast(this, Actor);
				K2_OnActorBurnEnded(Actor);
			}
		}
		BurningActors.Empty();

		if (FireVFX)
		{
			FireVFX->Deactivate();
		}

		Deactivate();
	}
	else if (SignalName == FName(TEXT("Activate")))
	{
		Activate();
		if (FireVFX)
		{
			FireVFX->Activate(true);
		}
	}
}

void AUWFireTrap::Reset()
{
	Super::Reset();

	InZoneActors.Empty();

	for (auto& Pair : BurningActors)
	{
		if (AActor* Actor = Pair.Key.Get())
		{
			OnActorBurnEnded.Broadcast(this, Actor);
		}
	}
	BurningActors.Empty();

	if (FireVFX)
	{
		if (NiagaraSystem)
		{
			FireVFX->SetAsset(NiagaraSystem);
		}
		FireVFX->Activate(true);
	}
}
