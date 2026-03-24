// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWSpikeTrap.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWSpikeTrap::AUWSpikeTrap()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	TrapMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TrapMesh"));
	TrapMesh->SetupAttachment(Root);
	TrapMesh->SetCollisionProfileName(TEXT("BlockAll"));

	DamageZone = CreateDefaultSubobject<UBoxComponent>(TEXT("DamageZone"));
	DamageZone->SetupAttachment(Root);
	DamageZone->SetBoxExtent(FVector(100.0f, 100.0f, 50.0f));
	DamageZone->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	DamageZone->SetGenerateOverlapEvents(true);
}

void AUWSpikeTrap::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority() && !bTriggeredBySignal && bAutoActivate)
	{
		StartAutoCycle();
	}
}

void AUWSpikeTrap::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWSpikeTrap, bIsExtended);
}

void AUWSpikeTrap::OnRep_IsExtended()
{
	OnSpikesChanged.Broadcast(this, bIsExtended);
}

void AUWSpikeTrap::Trigger()
{
	if (!HasAuthority())
	{
		return;
	}

	if (IsDisabled() || !IsActive())
	{
		return;
	}

	if (bIsExtended || bOnCooldown)
	{
		return;
	}

	if (ActivationDelay > 0.0f)
	{
		GetWorldTimerManager().SetTimer(ActivationTimerHandle, this, &AUWSpikeTrap::ExtendSpikes, ActivationDelay, false);
	}
	else
	{
		ExtendSpikes();
	}
}

void AUWSpikeTrap::Retract()
{
	if (!HasAuthority())
	{
		return;
	}

	if (!bIsExtended)
	{
		return;
	}

	RetractSpikes();
}

void AUWSpikeTrap::ExtendSpikes()
{
	bIsExtended = true;

	ApplyDamageToOverlapping();

	OnSpikesChanged.Broadcast(this, true);
	K2_OnSpikesExtended();

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Activated"));
	Payload.bBoolValue = true;
	Payload.Value = Damage;
	SendSignal(FName(TEXT("Activated")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("SpikeTrap %s: Spikes extended"), *GetName());

	// Schedule retract
	GetWorldTimerManager().SetTimer(RetractTimerHandle, this, &AUWSpikeTrap::RetractSpikes, RetractDelay, false);
}

void AUWSpikeTrap::RetractSpikes()
{
	bIsExtended = false;

	GetWorldTimerManager().ClearTimer(RetractTimerHandle);

	OnSpikesChanged.Broadcast(this, false);
	K2_OnSpikesRetracted();

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Deactivated"));
	Payload.bBoolValue = false;
	Payload.Value = 0.0f;
	SendSignal(FName(TEXT("Deactivated")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("SpikeTrap %s: Spikes retracted"), *GetName());

	// Start cooldown
	if (Cooldown > 0.0f)
	{
		bOnCooldown = true;
		GetWorldTimerManager().SetTimer(CooldownTimerHandle, this, &AUWSpikeTrap::CooldownExpired, Cooldown, false);
	}
	else
	{
		CooldownExpired();
	}
}

void AUWSpikeTrap::CooldownExpired()
{
	bOnCooldown = false;

	// Restart cycle if auto-activating
	if (!bTriggeredBySignal && bAutoActivate && HasAuthority() && IsActive() && !IsDisabled())
	{
		Trigger();
	}
}

void AUWSpikeTrap::ApplyDamageToOverlapping()
{
	if (!HasAuthority() || !DamageZone)
	{
		return;
	}

	TArray<AActor*> OverlappingActors;
	DamageZone->GetOverlappingActors(OverlappingActors);

	for (AActor* Actor : OverlappingActors)
	{
		if (!Actor || Actor == this)
		{
			continue;
		}

		if (IUWDamageable* Damageable = Cast<IUWDamageable>(Actor))
		{
			FUWDamageContext Context;
			Context.Instigator = this;
			Context.DamageCauser = this;
			Context.BaseDamage = Damage;
			Context.DamageType = DamageTypeTag;
			Context.HitLocation = Actor->GetActorLocation();
			Context.HitNormal = FVector::UpVector;

			Damageable->Execute_ApplyDamage(Actor, Context);

			UE_LOG(LogUWObjects, Verbose, TEXT("SpikeTrap %s: Dealt %.1f damage to %s"),
				*GetName(), Damage, *Actor->GetName());
		}
	}
}

void AUWSpikeTrap::StartAutoCycle()
{
	Trigger();
}

void AUWSpikeTrap::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Activate")) || SignalName == FName(TEXT("Trigger")))
	{
		Trigger();
	}
	else if (SignalName == FName(TEXT("Deactivate")) || SignalName == FName(TEXT("Retract")))
	{
		Retract();
	}
}

void AUWSpikeTrap::Reset()
{
	Super::Reset();

	bIsExtended = false;
	bOnCooldown = false;
	GetWorldTimerManager().ClearTimer(ActivationTimerHandle);
	GetWorldTimerManager().ClearTimer(RetractTimerHandle);
	GetWorldTimerManager().ClearTimer(CooldownTimerHandle);
	OnSpikesChanged.Broadcast(this, false);

	if (HasAuthority() && !bTriggeredBySignal && bAutoActivate)
	{
		StartAutoCycle();
	}
}
