// Copyright NALWorlds Team. All Rights Reserved.

#include "Environment/UWHazardVolume.h"
#include "Components/BoxComponent.h"
#include "NiagaraComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "Core/UWGameplayTags.h"
#include "Engine/DamageEvents.h"
#include "Net/UnrealNetwork.h"
#include "UEWorldsGameplay.h"

AUWHazardVolume::AUWHazardVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	HazardBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HazardBox"));
	RootComponent = HazardBox;
	HazardBox->SetBoxExtent(FVector(200.0f, 200.0f, 100.0f));
	HazardBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	HazardBox->SetGenerateOverlapEvents(true);

	HazardVFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("HazardVFX"));
	HazardVFX->SetupAttachment(RootComponent);
	HazardVFX->bAutoActivate = true;
}

void AUWHazardVolume::BeginPlay()
{
	Super::BeginPlay();

	// Auto-set damage tag from hazard type if not explicitly overridden
	if (!DamageTag.IsValid())
	{
		DamageTag = GetDamageTagForHazardType();
	}

	// Auto-set instant kill for Void type
	if (HazardType == EUWHazardType::Void)
	{
		bInstantKill = true;
	}

	HazardBox->OnComponentBeginOverlap.AddDynamic(this, &AUWHazardVolume::HandleBeginOverlap);
	HazardBox->OnComponentEndOverlap.AddDynamic(this, &AUWHazardVolume::HandleEndOverlap);
}

void AUWHazardVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearAllTimers();

	// Restore speeds for any actors still inside
	for (auto& Pair : OriginalSpeeds)
	{
		if (AActor* Actor = Pair.Key.Get())
		{
			RemoveSlowFromActor(Actor);
		}
	}
	OriginalSpeeds.Empty();

	Super::EndPlay(EndPlayReason);
}

void AUWHazardVolume::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || !HasAuthority() || !IsActive())
	{
		return;
	}

	// Don't damage self
	if (OtherActor == this)
	{
		return;
	}

	UE_LOG(LogUWEnvironment, Verbose, TEXT("HazardVolume %s: Actor %s entered"), *GetName(), *OtherActor->GetName());

	// Fire events
	OnActorEnteredHazard.Broadcast(this, OtherActor);
	K2_OnActorEnteredHazard(OtherActor);

	// Apply instant kill if configured
	if (bInstantKill)
	{
		// Apply massive damage via the damageable interface or UE damage
		FUWDamageContext DmgContext;
		DmgContext.Instigator = this;
		DmgContext.DamageCauser = this;
		DmgContext.BaseDamage = 999999.0f;
		DmgContext.DamageType = DamageTag;
		DmgContext.HitLocation = OtherActor->GetActorLocation();

		if (OtherActor->GetClass()->ImplementsInterface(UUWDamageable::StaticClass()))
		{
			IUWDamageable::Execute_ApplyDamage(OtherActor, DmgContext);
		}
		else
		{
			FDamageEvent DamageEvent;
			OtherActor->TakeDamage(DmgContext.BaseDamage, DamageEvent, nullptr, this);
		}

		// Send kill signal
		FUWSignalPayload KillPayload;
		KillPayload.SignalName = FName(TEXT("ActorKilled"));
		KillPayload.RelatedActor = OtherActor;
		KillPayload.Location = OtherActor->GetActorLocation();
		SendSignal(FName(TEXT("ActorKilled")), KillPayload);
		return;
	}

	// Apply entry damage
	if (bDamageOnEnter && EntryDamage > 0.0f)
	{
		FUWDamageContext EntryContext;
		EntryContext.Instigator = this;
		EntryContext.DamageCauser = this;
		EntryContext.BaseDamage = EntryDamage;
		EntryContext.DamageType = DamageTag;
		EntryContext.HitLocation = OtherActor->GetActorLocation();

		if (OtherActor->GetClass()->ImplementsInterface(UUWDamageable::StaticClass()))
		{
			IUWDamageable::Execute_ApplyDamage(OtherActor, EntryContext);
		}
		else
		{
			FDamageEvent DamageEvent;
			OtherActor->TakeDamage(EntryContext.BaseDamage, DamageEvent, nullptr, this);
		}
	}

	// Apply slow
	if (SlowMultiplier < 1.0f)
	{
		ApplySlowToActor(OtherActor);
	}

	// Start periodic damage timer
	TWeakObjectPtr<AActor> WeakActor = OtherActor;
	FTimerHandle TimerHandle;
	FTimerDelegate TimerDelegate;
	TimerDelegate.BindLambda([this, WeakActor]()
	{
		if (AActor* Actor = WeakActor.Get())
		{
			ApplyDamageToActor(Actor);
		}
		else
		{
			// Actor was destroyed, clean up
			if (FTimerHandle* Handle = DamageTimers.Find(WeakActor))
			{
				GetWorld()->GetTimerManager().ClearTimer(*Handle);
				DamageTimers.Remove(WeakActor);
			}
		}
	});

	GetWorld()->GetTimerManager().SetTimer(TimerHandle, TimerDelegate, DamageInterval, true, DamageInterval);
	DamageTimers.Add(WeakActor, TimerHandle);
}

void AUWHazardVolume::HandleEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!OtherActor || !HasAuthority())
	{
		return;
	}

	TWeakObjectPtr<AActor> WeakActor = OtherActor;

	// Clear damage timer
	if (FTimerHandle* Handle = DamageTimers.Find(WeakActor))
	{
		GetWorld()->GetTimerManager().ClearTimer(*Handle);
		DamageTimers.Remove(WeakActor);
	}

	// Remove slow
	RemoveSlowFromActor(OtherActor);

	UE_LOG(LogUWEnvironment, Verbose, TEXT("HazardVolume %s: Actor %s exited"), *GetName(), *OtherActor->GetName());
}

void AUWHazardVolume::ApplyDamageToActor(AActor* TargetActor)
{
	if (!TargetActor || !IsActive())
	{
		return;
	}

	const float DamageAmount = DamagePerSecond * DamageInterval;

	FUWDamageContext DmgContext;
	DmgContext.Instigator = this;
	DmgContext.DamageCauser = this;
	DmgContext.BaseDamage = DamageAmount;
	DmgContext.DamageType = DamageTag;
	DmgContext.HitLocation = TargetActor->GetActorLocation();

	float ActualDamage = 0.0f;

	if (TargetActor->GetClass()->ImplementsInterface(UUWDamageable::StaticClass()))
	{
		ActualDamage = IUWDamageable::Execute_ApplyDamage(TargetActor, DmgContext);
	}
	else
	{
		FDamageEvent DamageEvent;
		ActualDamage = TargetActor->TakeDamage(DamageAmount, DamageEvent, nullptr, this);
	}

	// Fire damage events
	OnActorDamagedInHazard.Broadcast(this, TargetActor, ActualDamage);
	K2_OnActorDamaged(TargetActor, ActualDamage);

	// Send signal to connected primitives
	FUWSignalPayload DmgPayload;
	DmgPayload.SignalName = FName(TEXT("ActorDamaged"));
	DmgPayload.RelatedActor = TargetActor;
	DmgPayload.Value = ActualDamage;
	DmgPayload.Location = TargetActor->GetActorLocation();
	SendSignal(FName(TEXT("ActorDamaged")), DmgPayload);
}

void AUWHazardVolume::ApplySlowToActor(AActor* TargetActor)
{
	if (!TargetActor)
	{
		return;
	}

	ACharacter* Character = Cast<ACharacter>(TargetActor);
	if (!Character || !Character->GetCharacterMovement())
	{
		return;
	}

	TWeakObjectPtr<AActor> WeakActor = TargetActor;

	// Store original speed if not already stored
	if (!OriginalSpeeds.Contains(WeakActor))
	{
		OriginalSpeeds.Add(WeakActor, Character->GetCharacterMovement()->MaxWalkSpeed);
	}

	Character->GetCharacterMovement()->MaxWalkSpeed *= SlowMultiplier;
}

void AUWHazardVolume::RemoveSlowFromActor(AActor* TargetActor)
{
	if (!TargetActor)
	{
		return;
	}

	TWeakObjectPtr<AActor> WeakActor = TargetActor;

	if (float* OriginalSpeed = OriginalSpeeds.Find(WeakActor))
	{
		ACharacter* Character = Cast<ACharacter>(TargetActor);
		if (Character && Character->GetCharacterMovement())
		{
			Character->GetCharacterMovement()->MaxWalkSpeed = *OriginalSpeed;
		}
		OriginalSpeeds.Remove(WeakActor);
	}
}

FGameplayTag AUWHazardVolume::GetDamageTagForHazardType() const
{
	switch (HazardType)
	{
	case EUWHazardType::Fire:
	case EUWHazardType::Lava:
		return UWTags::Damage_Fire;

	case EUWHazardType::Poison:
		return UWTags::Damage_Poison;

	case EUWHazardType::Electric:
		return UWTags::Damage_Electric;

	case EUWHazardType::Ice:
		return UWTags::Damage_Ice;

	case EUWHazardType::Acid:
		return UWTags::Damage_Acid;

	case EUWHazardType::Spikes:
		return UWTags::Damage_Physical;

	case EUWHazardType::Void:
		return UWTags::Damage_Void;

	case EUWHazardType::Custom:
	default:
		return UWTags::Damage_Environment;
	}
}

TArray<AActor*> AUWHazardVolume::GetActorsInHazard() const
{
	TArray<AActor*> Result;
	for (const auto& Pair : DamageTimers)
	{
		if (AActor* Actor = Pair.Key.Get())
		{
			Result.Add(Actor);
		}
	}
	return Result;
}

void AUWHazardVolume::ClearAllTimers()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (auto& Pair : DamageTimers)
	{
		World->GetTimerManager().ClearTimer(Pair.Value);
	}
	DamageTimers.Empty();
}
