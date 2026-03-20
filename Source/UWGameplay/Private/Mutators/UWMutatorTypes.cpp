// Copyright NALWorlds Team. All Rights Reserved.

#include "Mutators/UWMutatorTypes.h"
#include "GameModes/UWGameModeBase.h"
#include "Character/UWCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

// ============================================================================
// Low Gravity
// ============================================================================

UUWMutator_LowGravity::UUWMutator_LowGravity()
{
	MutatorTag = UWTags::Gameplay_Mutator_LowGravity;
	DisplayName = NSLOCTEXT("UWMutators", "LowGravity", "Low Gravity");
	Description = NSLOCTEXT("UWMutators", "LowGravityDesc", "Reduces gravity to 25%, enabling higher jumps and floatier movement.");
}

void UUWMutator_LowGravity::OnActivated(AUWGameModeBase* GameMode)
{
	if (!GameMode)
	{
		return;
	}

	UWorld* World = GameMode->GetWorld();
	if (!World)
	{
		return;
	}

	OriginalGravityZ = World->GetGravityZ();
	const float NewGravity = OriginalGravityZ * GravityScale;
	AWorldSettings* Settings = World->GetWorldSettings();
	if (Settings)
	{
		Settings->bWorldGravitySet = true;
		Settings->WorldGravityZ = NewGravity;
	}

	UE_LOG(LogTemp, Log, TEXT("UWMutator_LowGravity: Gravity changed from %.1f to %.1f"),
		OriginalGravityZ, NewGravity);
}

void UUWMutator_LowGravity::OnDeactivated(AUWGameModeBase* GameMode)
{
	if (!GameMode)
	{
		return;
	}

	UWorld* World = GameMode->GetWorld();
	if (!World)
	{
		return;
	}

	AWorldSettings* Settings = World->GetWorldSettings();
	if (Settings)
	{
		Settings->bWorldGravitySet = true;
		Settings->WorldGravityZ = OriginalGravityZ;
	}
}

// ============================================================================
// Instagib
// ============================================================================

UUWMutator_Instagib::UUWMutator_Instagib()
{
	MutatorTag = UWTags::Gameplay_Mutator_Instagib;
	DisplayName = NSLOCTEXT("UWMutators", "Instagib", "Instagib");
	Description = NSLOCTEXT("UWMutators", "InstagibDesc", "All damage is instantly lethal.");
}

void UUWMutator_Instagib::ModifyDamage(float& Damage, const FGameplayTagContainer& DamageTags)
{
	if (Damage > 0.0f)
	{
		Damage = 9999.0f;
	}
}

// ============================================================================
// Double Speed
// ============================================================================

UUWMutator_DoubleSpeed::UUWMutator_DoubleSpeed()
{
	MutatorTag = UWTags::Gameplay_Mutator_DoubleSpeed;
	DisplayName = NSLOCTEXT("UWMutators", "DoubleSpeed", "Double Speed");
	Description = NSLOCTEXT("UWMutators", "DoubleSpeedDesc", "Doubles character movement speed.");
}

void UUWMutator_DoubleSpeed::OnPlayerSpawned(AUWCharacter* Character)
{
	if (!Character)
	{
		return;
	}

	if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
	{
		Movement->MaxWalkSpeed *= SpeedMultiplier;
		Movement->MaxWalkSpeedCrouched *= SpeedMultiplier;
	}
}
