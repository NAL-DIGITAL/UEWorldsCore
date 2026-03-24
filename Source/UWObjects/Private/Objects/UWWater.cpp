// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWWater.h"
#include "Character/UWCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Types/UWDamageTypes.h"
#include "Core/UWGameplayTags.h"
#include "Components/PostProcessComponent.h"
#include "Components/ShapeComponent.h"
#include "UWObjects.h"

AUWWater::AUWWater()
{
	PrimaryActorTick.bCanEverTick = false;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::Static;
}

void AUWWater::BeginPlay()
{
	Super::BeginPlay();

	OnActorEntered.AddDynamic(this, &AUWWater::HandleActorEntered);
	OnActorExited.AddDynamic(this, &AUWWater::HandleActorExited);

	// Set up the underwater post-process component
	SetupUnderwaterPostProcess();

	// Start a periodic water tick (every 0.1s)
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(
			WaterTickHandle,
			this,
			&AUWWater::WaterTick,
			0.1f,
			true
		);
	}
}

void AUWWater::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(WaterTickHandle);
	}

	// Restore all characters still in the water
	for (auto& Pair : BreathTimers)
	{
		if (AUWCharacter* Character = Pair.Key.Get())
		{
			ExitSwimming(Character);
		}
	}
	BreathTimers.Empty();
	SubmersionState.Empty();

	Super::EndPlay(EndPlayReason);
}

void AUWWater::SetupUnderwaterPostProcess()
{
	if (!bApplyUnderwaterEffects)
	{
		return;
	}

	UnderwaterPostProcessComponent = NewObject<UPostProcessComponent>(this, TEXT("UnderwaterPostProcess"));
	if (UnderwaterPostProcessComponent)
	{
		UnderwaterPostProcessComponent->RegisterComponent();
		UnderwaterPostProcessComponent->bUnbound = true;
		UnderwaterPostProcessComponent->bEnabled = false;
		UnderwaterPostProcessComponent->Priority = 100.0f;

		// Configure the post-process settings for underwater effect
		FPostProcessSettings& PP = UnderwaterPostProcessComponent->Settings;
		PP = UnderwaterPostProcess;

		// TODO [UE 5.7]: VolumetricFogAlbedo and VolumetricFogExtinctionScale were removed
		// from FPostProcessSettings in UE 5.7. Volumetric fog is now controlled via
		// ExponentialHeightFog / VolumetricFog components directly. Re-evaluate if
		// per-post-process fog tinting is needed for the underwater effect.
		// PP.bOverride_VolumetricFogAlbedo = true;
		// PP.VolumetricFogAlbedo = UnderwaterFogColor.ToFColor(true);
		// PP.bOverride_VolumetricFogExtinctionScale = true;
		// PP.VolumetricFogExtinctionScale = UnderwaterFogDensity * 20.0f;

		// Blue-ish tint
		PP.bOverride_SceneColorTint = true;
		PP.SceneColorTint = UnderwaterFogColor;

		// Slight blur for underwater feel
		PP.bOverride_DepthOfFieldFocalDistance = true;
		PP.DepthOfFieldFocalDistance = 200.0f;
		PP.bOverride_DepthOfFieldFstop = true;
		PP.DepthOfFieldFstop = 2.0f;
	}
}

void AUWWater::HandleActorEntered(AUWZone* Zone, AActor* Actor)
{
	AUWCharacter* Character = Cast<AUWCharacter>(Actor);
	if (!Character)
	{
		// Fire generic signal for non-character actors too
		FUWSignalPayload Payload;
		Payload.SignalName = FName("OnActorEnteredWater");
		Payload.RelatedActor = Actor;
		Payload.Location = Actor ? Actor->GetActorLocation() : FVector::ZeroVector;
		SendSignal(FName("OnActorEnteredWater"), Payload);
		OnActorEnteredWater.Broadcast(this, Actor);
		return;
	}

	EnterSwimming(Character);
	BreathTimers.Add(Character, 0.0f);
	SubmersionState.Add(Character, false);

	// Notify the character (pass water properties to avoid circular dependency)
	Character->EnterWater(this, SwimSpeed, OxygenDrainRate);

	UE_LOG(LogUWObjects, Verbose, TEXT("Water %s: Character %s entered water"),
		*GetName(), *Character->GetName());

	K2_OnCharacterEnteredWater(Character);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName("OnActorEnteredWater");
	Payload.RelatedActor = Character;
	Payload.Location = Character->GetActorLocation();
	SendSignal(FName("OnActorEnteredWater"), Payload);
	OnActorEnteredWater.Broadcast(this, Character);
}

void AUWWater::HandleActorExited(AUWZone* Zone, AActor* Actor)
{
	AUWCharacter* Character = Cast<AUWCharacter>(Actor);
	if (!Character)
	{
		FUWSignalPayload Payload;
		Payload.SignalName = FName("OnActorExitedWater");
		Payload.RelatedActor = Actor;
		Payload.Location = Actor ? Actor->GetActorLocation() : FVector::ZeroVector;
		SendSignal(FName("OnActorExitedWater"), Payload);
		OnActorExitedWater.Broadcast(this, Actor);
		return;
	}

	ExitSwimming(Character);
	BreathTimers.Remove(Character);
	SubmersionState.Remove(Character);

	// Notify the character
	Character->ExitWater();

	UE_LOG(LogUWObjects, Verbose, TEXT("Water %s: Character %s exited water"),
		*GetName(), *Character->GetName());

	K2_OnCharacterExitedWater(Character);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName("OnActorExitedWater");
	Payload.RelatedActor = Character;
	Payload.Location = Character->GetActorLocation();
	SendSignal(FName("OnActorExitedWater"), Payload);
	OnActorExitedWater.Broadcast(this, Character);
}

void AUWWater::WaterTick()
{
	if (!IsActive())
	{
		return;
	}

	const float DeltaTime = 0.1f;

	// Clean up invalid references
	TArray<TWeakObjectPtr<AUWCharacter>> ToRemove;
	for (auto& Pair : BreathTimers)
	{
		if (!Pair.Key.IsValid())
		{
			ToRemove.Add(Pair.Key);
			continue;
		}

		AUWCharacter* Character = Pair.Key.Get();
		if (!Character)
		{
			ToRemove.Add(Pair.Key);
			continue;
		}

		// Update breath timer
		Pair.Value += DeltaTime;

		// Apply water forces
		ApplyWaterForces(Character, DeltaTime);

		// Update submersion state (handles underwater effects)
		UpdateSubmersionState(Character);

		// Legacy drowning: use BreathDuration timer for characters without UWSurvivalStatsComponent.
		// Characters WITH UWSurvivalStatsComponent handle oxygen drain/drowning in
		// AUWCharacter::UpdateSwimming() which accesses the component directly.
		if (!Character->HasOxygenSystem() && Pair.Value >= BreathDuration && HasAuthority())
		{
			// Fire drowning started event on first tick past threshold
			if (Pair.Value - DeltaTime < BreathDuration)
			{
				K2_OnDrowningStarted(Character);
			}

			ApplyDrowningDamage(Character, DeltaTime);
		}
	}

	for (const auto& Key : ToRemove)
	{
		BreathTimers.Remove(Key);
		SubmersionState.Remove(Key);
	}
}

void AUWWater::UpdateSubmersionState(AUWCharacter* Character)
{
	if (!Character)
	{
		return;
	}

	const bool bWasSubmerged = SubmersionState.FindRef(Character);
	const bool bNowSubmerged = IsFullySubmerged(Character);

	if (bWasSubmerged != bNowSubmerged)
	{
		SubmersionState.Add(Character, bNowSubmerged);

		if (bNowSubmerged)
		{
			// Just became fully submerged
			Character->SetIsUnderwater(true);

			// Enable underwater post-process for the local player
			if (UnderwaterPostProcessComponent && Character->IsLocallyControlled())
			{
				UnderwaterPostProcessComponent->bEnabled = true;
			}

			K2_OnCharacterSubmerged(Character);

			UE_LOG(LogUWObjects, Verbose, TEXT("Water %s: Character %s fully submerged"),
				*GetName(), *Character->GetName());
		}
		else
		{
			// Just surfaced
			Character->SetIsUnderwater(false);

			// Disable underwater post-process
			if (UnderwaterPostProcessComponent && Character->IsLocallyControlled())
			{
				UnderwaterPostProcessComponent->bEnabled = false;
			}

			K2_OnCharacterSurfaced(Character);

			UE_LOG(LogUWObjects, Verbose, TEXT("Water %s: Character %s surfaced"),
				*GetName(), *Character->GetName());
		}
	}
}

void AUWWater::ApplyWaterForces(AUWCharacter* Character, float DeltaTime)
{
	if (!Character)
	{
		return;
	}

	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (!Movement)
	{
		return;
	}

	// Apply buoyancy force based on water density and submersion depth
	const FVector ComputedBuoyancy = GetBuoyancyForce(Character);
	if (!ComputedBuoyancy.IsNearlyZero())
	{
		Movement->AddForce(ComputedBuoyancy);
	}

	// Apply water current
	if (bHasCurrents && !CurrentDirection.IsNearlyZero() && CurrentStrength > 0.0f)
	{
		const FVector NormalizedDirection = CurrentDirection.GetSafeNormal();
		const FVector CurrentForce = NormalizedDirection * CurrentStrength * DeltaTime;
		Character->AddActorWorldOffset(CurrentForce, true);
	}
}

void AUWWater::ApplyDrowningDamage(AUWCharacter* Character, float DeltaTime)
{
	if (!Character || DrowningDamagePerSecond <= 0.0f)
	{
		return;
	}

	const float DamageThisTick = DrowningDamagePerSecond * DeltaTime;

	Character->ModifyMetric(TEXT("Health"), -DamageThisTick, this, true);

	UE_LOG(LogUWObjects, Verbose, TEXT("Water %s: Drowning damage %.1f to %s"),
		*GetName(), DamageThisTick, *Character->GetName());
}

void AUWWater::EnterSwimming(AUWCharacter* Character)
{
	if (!Character)
	{
		return;
	}

	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (!Movement)
	{
		return;
	}

	Movement->SetMovementMode(MOVE_Swimming);

	if (SwimSpeed > 0.0f)
	{
		Movement->MaxSwimSpeed = SwimSpeed;
	}
}

void AUWWater::ExitSwimming(AUWCharacter* Character)
{
	if (!Character)
	{
		return;
	}

	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (!Movement)
	{
		return;
	}

	// Only switch from swimming - don't override other movement modes
	if (Movement->MovementMode == MOVE_Swimming)
	{
		Movement->SetMovementMode(MOVE_Walking);
	}

	// Disable underwater effects when leaving water
	if (UnderwaterPostProcessComponent && Character->IsLocallyControlled())
	{
		UnderwaterPostProcessComponent->bEnabled = false;
	}

	// Clear underwater state
	Character->SetIsUnderwater(false);
}

float AUWWater::GetWaterSurfaceZ(FVector Location) const
{
	// The water surface is the top of the zone volume's bounding box
	FVector Origin;
	FVector BoxExtentVec;
	GetActorBounds(false, Origin, BoxExtentVec);

	return Origin.Z + BoxExtentVec.Z;
}

bool AUWWater::IsFullySubmerged(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	// Consider fully submerged when the actor's head area is below water surface
	// For characters, use a point offset upward from center to approximate head position
	FVector ActorLocation = Actor->GetActorLocation();

	if (const ACharacter* AsCharacter = Cast<ACharacter>(Actor))
	{
		// Offset upward by 70% of the capsule half-height to approximate the head
		if (const UCapsuleComponent* Capsule = AsCharacter->GetCapsuleComponent())
		{
			ActorLocation.Z += Capsule->GetScaledCapsuleHalfHeight() * 0.7f;
		}
	}

	const float SurfaceZ = GetWaterSurfaceZ(ActorLocation);
	return ActorLocation.Z < SurfaceZ;
}

FVector AUWWater::GetBuoyancyForce(AActor* Actor) const
{
	if (!Actor)
	{
		return FVector::ZeroVector;
	}

	const float SurfaceZ = GetWaterSurfaceZ(Actor->GetActorLocation());
	const float ActorZ = Actor->GetActorLocation().Z;

	// Calculate submersion ratio (0 = at surface, 1 = deeply submerged)
	// Use a depth range relative to actor bounds
	FVector ActorOrigin;
	FVector ActorExtent;
	Actor->GetActorBounds(false, ActorOrigin, ActorExtent);
	const float ActorHeight = ActorExtent.Z * 2.0f;
	const float DepthRange = FMath::Max(ActorHeight, 100.0f);

	const float DepthBelowSurface = SurfaceZ - ActorZ;
	const float SubmersionRatio = FMath::Clamp(DepthBelowSurface / DepthRange, 0.0f, 1.0f);

	// Buoyancy force scales with water density and submersion depth
	const float EffectiveBuoyancy = BuoyancyForce * WaterDensity * SubmersionRatio;

	return FVector::UpVector * EffectiveBuoyancy;
}

float AUWWater::GetRemainingBreath(AUWCharacter* Character) const
{
	if (!Character)
	{
		return BreathDuration;
	}

	const float* ElapsedTime = BreathTimers.Find(Character);
	if (!ElapsedTime)
	{
		return BreathDuration;
	}

	return FMath::Max(BreathDuration - *ElapsedTime, 0.0f);
}

bool AUWWater::IsDrowning(AUWCharacter* Character) const
{
	if (!Character)
	{
		return false;
	}

	const float* ElapsedTime = BreathTimers.Find(Character);
	if (!ElapsedTime)
	{
		return false;
	}

	return *ElapsedTime >= BreathDuration;
}
