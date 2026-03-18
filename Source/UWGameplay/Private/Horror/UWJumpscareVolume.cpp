// Copyright NALWorlds Team. All Rights Reserved.

#include "Horror/UWJumpscareVolume.h"
#include "Horror/UWSanityComponent.h"
#include "UWGameplay.h"
#include "Net/UnrealNetwork.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"

AUWJumpscareVolume::AUWJumpscareVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	TriggerVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerVolume"));
	TriggerVolume->SetupAttachment(SceneRoot);
	TriggerVolume->SetBoxExtent(FVector(150.0f, 150.0f, 150.0f));
	TriggerVolume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	TriggerVolume->SetGenerateOverlapEvents(true);

	TriggerVolume->OnComponentBeginOverlap.AddDynamic(this, &AUWJumpscareVolume::OnOverlapBegin);
}

void AUWJumpscareVolume::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWJumpscareVolume, bHasTriggered);
}

void AUWJumpscareVolume::TriggerScare(APawn* Target)
{
	if (!Target)
	{
		return;
	}

	if (GetLocalRole() != ROLE_Authority)
	{
		return;
	}

	bHasTriggered = true;

	// Play the scare sound at the target's location
	if (ScareSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ScareSound, Target->GetActorLocation(), ScareIntensity);
	}

	// Apply sanity damage if the target has a sanity component
	if (SanityDamage > 0.0f)
	{
		if (UUWSanityComponent* SanityComp = Target->FindComponentByClass<UUWSanityComponent>())
		{
			SanityComp->ModifySanity(-SanityDamage);
		}
	}

	// Broadcast the scare event
	OnScareTriggered.Broadcast(Target, ScareIntensity);

	UE_LOG(LogUWGameplay, Log, TEXT("UWJumpscareVolume: %s scared %s (Intensity: %.2f, SanityDmg: %.1f)"),
		*GetName(), *Target->GetName(), ScareIntensity, SanityDamage);

	// For non-oneshot volumes, start cooldown
	if (!bOneShot)
	{
		bIsOnCooldown = true;
		GetWorldTimerManager().SetTimer(
			CooldownTimerHandle,
			this,
			&AUWJumpscareVolume::OnCooldownExpired,
			CooldownTime,
			false
		);
	}
}

void AUWJumpscareVolume::ResetScare()
{
	if (GetLocalRole() != ROLE_Authority)
	{
		return;
	}

	bHasTriggered = false;
	bIsOnCooldown = false;

	GetWorldTimerManager().ClearTimer(TriggerDelayTimerHandle);
	GetWorldTimerManager().ClearTimer(CooldownTimerHandle);

	OnScareReset.Broadcast();

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWJumpscareVolume: %s reset"), *GetName());
}

bool AUWJumpscareVolume::CanTrigger(APawn* Target) const
{
	if (!Target)
	{
		return false;
	}

	// One-shot check
	if (bOneShot && bHasTriggered)
	{
		return false;
	}

	// Cooldown check (non-oneshot)
	if (!bOneShot && bIsOnCooldown)
	{
		return false;
	}

	// Look direction check
	if (bRequiresLookDirection)
	{
		if (!IsLookingInRequiredDirection(const_cast<APawn*>(Target)))
		{
			return false;
		}
	}

	return true;
}

void AUWJumpscareVolume::OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	bool bFromSweep, const FHitResult& SweepResult)
{
	if (GetLocalRole() != ROLE_Authority)
	{
		return;
	}

	APawn* TargetPawn = Cast<APawn>(OtherActor);
	if (!TargetPawn)
	{
		return;
	}

	// Only trigger for player-controlled pawns
	if (!TargetPawn->IsPlayerControlled())
	{
		return;
	}

	if (!CanTrigger(TargetPawn))
	{
		return;
	}

	if (TriggerDelay > 0.0f)
	{
		// Delayed scare
		FTimerDelegate TimerDelegate;
		TimerDelegate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(AUWJumpscareVolume, TriggerScare), TargetPawn);

		// Use the lambda approach to capture the weak pointer safely
		TWeakObjectPtr<APawn> WeakTarget(TargetPawn);
		FTimerDelegate SafeDelegate;
		SafeDelegate.BindLambda([this, WeakTarget]()
		{
			if (APawn* Pawn = WeakTarget.Get())
			{
				ExecuteDelayedScare(Pawn);
			}
		});

		GetWorldTimerManager().SetTimer(TriggerDelayTimerHandle, SafeDelegate, TriggerDelay, false);
	}
	else
	{
		// Immediate scare
		TriggerScare(TargetPawn);
	}
}

bool AUWJumpscareVolume::IsLookingInRequiredDirection(APawn* Target) const
{
	if (!Target)
	{
		return false;
	}

	// Get the pawn's forward look direction
	FVector PawnForward = Target->GetControlRotation().Vector();
	PawnForward.Normalize();

	FVector RequiredDir = LookDirection.GetSafeNormal();
	if (RequiredDir.IsNearlyZero())
	{
		// Invalid direction, allow trigger
		return true;
	}

	// Calculate angle between pawn's look direction and required direction
	const float DotProduct = FVector::DotProduct(PawnForward, RequiredDir);
	const float AngleDegrees = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(DotProduct, -1.0f, 1.0f)));

	return AngleDegrees <= LookAngleTolerance;
}

void AUWJumpscareVolume::ExecuteDelayedScare(APawn* Target)
{
	if (!Target)
	{
		return;
	}

	// Re-check if we can still trigger (pawn might have left, conditions changed)
	if (bOneShot && bHasTriggered)
	{
		return;
	}

	// For delayed scares, re-check look direction at the moment of execution
	if (bRequiresLookDirection && !IsLookingInRequiredDirection(Target))
	{
		return;
	}

	TriggerScare(Target);
}

void AUWJumpscareVolume::OnCooldownExpired()
{
	bIsOnCooldown = false;

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWJumpscareVolume: %s cooldown expired"), *GetName());
}

void AUWJumpscareVolume::OnRep_bHasTriggered()
{
	// Client-side reaction to trigger state changes
	// UI/VFX can bind to OnScareTriggered or query bHasTriggered
}
