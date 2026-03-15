// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWWater.h"
#include "Character/UWCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Types/UWDamageTypes.h"
#include "Core/UWGameplayTags.h"
#include "UEWorldsGameplay.h"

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

	Super::EndPlay(EndPlayReason);
}

void AUWWater::HandleActorEntered(AUWZone* Zone, AActor* Actor)
{
	AUWCharacter* Character = Cast<AUWCharacter>(Actor);
	if (!Character)
	{
		return;
	}

	EnterSwimming(Character);
	BreathTimers.Add(Character, 0.0f);

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Water %s: Character %s entered water"),
		*GetName(), *Character->GetName());

	K2_OnCharacterEnteredWater(Character);
}

void AUWWater::HandleActorExited(AUWZone* Zone, AActor* Actor)
{
	AUWCharacter* Character = Cast<AUWCharacter>(Actor);
	if (!Character)
	{
		return;
	}

	ExitSwimming(Character);
	BreathTimers.Remove(Character);

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Water %s: Character %s exited water"),
		*GetName(), *Character->GetName());

	K2_OnCharacterExitedWater(Character);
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

		// Check for drowning
		if (Pair.Value >= BreathDuration && HasAuthority())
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

	// Apply buoyancy force (upward)
	if (BuoyancyForce > 0.0f)
	{
		const FVector BuoyancyImpulse = FVector::UpVector * BuoyancyForce * DeltaTime;
		Movement->AddForce(BuoyancyImpulse);
	}

	// Apply water current
	if (!CurrentDirection.IsNearlyZero())
	{
		const FVector CurrentForce = CurrentDirection * DeltaTime;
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

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Water %s: Drowning damage %.1f to %s"),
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
