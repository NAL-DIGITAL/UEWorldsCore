// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWPoisonCloud.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWPoisonCloud::AUWPoisonCloud()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	CloudVFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("CloudVFX"));
	CloudVFX->SetupAttachment(RootComponent);
	CloudVFX->SetAutoActivate(false);
}

void AUWPoisonCloud::BeginPlay()
{
	Super::BeginPlay();

	OnActorEntered.AddDynamic(this, &AUWPoisonCloud::HandleActorEntered);
	OnActorExited.AddDynamic(this, &AUWPoisonCloud::HandleActorExited);

	if (Duration > 0.0f)
	{
		RemainingDuration = Duration;
	}

	// Activate VFX
	if (CloudVFX)
	{
		if (NiagaraSystem)
		{
			CloudVFX->SetAsset(NiagaraSystem);
		}
		CloudVFX->Activate(true);
	}
}

void AUWPoisonCloud::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bExpired)
	{
		return;
	}

	// Update duration
	if (Duration > 0.0f && HasAuthority())
	{
		RemainingDuration = FMath::Max(0.0f, RemainingDuration - DeltaTime);
		if (RemainingDuration <= 0.0f)
		{
			ExpireCloud();
			return;
		}
	}

	// Apply damage to overlapping actors
	if (HasAuthority())
	{
		ApplyDamageTick(DeltaTime);
	}
}

void AUWPoisonCloud::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWPoisonCloud, RemainingDuration);
}

bool AUWPoisonCloud::IsCloudActive() const
{
	return !bExpired && IsActive() && !IsDisabled();
}

void AUWPoisonCloud::HandleActorEntered(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority() || bExpired)
	{
		return;
	}

	DamagedActors.Add(Actor, GetWorld()->GetTimeSeconds());

	OnActorPoisoned.Broadcast(this, Actor);
	K2_OnActorPoisoned(Actor);

	UE_LOG(LogUWObjects, Verbose, TEXT("PoisonCloud %s: %s entered cloud"), *GetName(), *Actor->GetName());
}

void AUWPoisonCloud::HandleActorExited(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return;
	}

	DamagedActors.Remove(Actor);

	UE_LOG(LogUWObjects, Verbose, TEXT("PoisonCloud %s: %s exited cloud"), *GetName(), *Actor->GetName());
}

void AUWPoisonCloud::ApplyDamageTick(float DeltaTime)
{
	const float CurrentTime = GetWorld()->GetTimeSeconds();

	TArray<TWeakObjectPtr<AActor>> ToRemove;

	for (auto& Pair : DamagedActors)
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

			if (IUWDamageable* Damageable = Cast<IUWDamageable>(Actor))
			{
				FUWDamageContext Context;
				Context.Instigator = this;
				Context.DamageCauser = this;
				Context.BaseDamage = DamageThisTick;
				Context.DamageType = PoisonTag;
				Context.HitLocation = Actor->GetActorLocation();

				Damageable->Execute_ApplyDamage(Actor, Context);
			}
		}
	}

	// Clean up stale references
	for (const auto& WeakActor : ToRemove)
	{
		DamagedActors.Remove(WeakActor);
	}
}

void AUWPoisonCloud::ExpireCloud()
{
	bExpired = true;

	DamagedActors.Empty();

	// Deactivate VFX
	if (CloudVFX)
	{
		CloudVFX->Deactivate();
	}

	OnCloudExpired.Broadcast(this, nullptr);
	K2_OnCloudExpired();

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Expired"));
	Payload.bBoolValue = false;
	Payload.Value = 0.0f;
	SendSignal(FName(TEXT("Expired")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("PoisonCloud %s: Expired"), *GetName());

	SetActorTickEnabled(false);
}

void AUWPoisonCloud::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Expire")) || SignalName == FName(TEXT("Deactivate")))
	{
		if (HasAuthority())
		{
			ExpireCloud();
		}
	}
}

void AUWPoisonCloud::Reset()
{
	Super::Reset();

	bExpired = false;
	DamagedActors.Empty();

	if (Duration > 0.0f)
	{
		RemainingDuration = Duration;
	}

	if (CloudVFX)
	{
		if (NiagaraSystem)
		{
			CloudVFX->SetAsset(NiagaraSystem);
		}
		CloudVFX->Activate(true);
	}

	SetActorTickEnabled(true);
}
