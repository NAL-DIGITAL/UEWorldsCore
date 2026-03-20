// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Mutators/UWMutator.h"
#include "Mutators/UWMutatorTags.h"
#include "UWMutatorTypes.generated.h"

// ============================================================================
// Low Gravity — reduces world gravity to 25%
// ============================================================================

UCLASS(DisplayName = "Low Gravity")
class UWGAMEPLAY_API UUWMutator_LowGravity : public UUWMutator
{
	GENERATED_BODY()

public:
	UUWMutator_LowGravity();

	UPROPERTY(EditDefaultsOnly, Category = "Mutator", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float GravityScale = 0.25f;

	virtual void OnActivated(AUWGameModeBase* GameMode) override;
	virtual void OnDeactivated(AUWGameModeBase* GameMode) override;

private:
	float OriginalGravityZ = 0.0f;
};

// ============================================================================
// Instagib — all damage is lethal (9999 damage)
// ============================================================================

UCLASS(DisplayName = "Instagib")
class UWGAMEPLAY_API UUWMutator_Instagib : public UUWMutator
{
	GENERATED_BODY()

public:
	UUWMutator_Instagib();

	virtual void ModifyDamage(float& Damage, const FGameplayTagContainer& DamageTags) override;
};

// ============================================================================
// Double Speed — doubles character movement speed
// ============================================================================

UCLASS(DisplayName = "Double Speed")
class UWGAMEPLAY_API UUWMutator_DoubleSpeed : public UUWMutator
{
	GENERATED_BODY()

public:
	UUWMutator_DoubleSpeed();

	UPROPERTY(EditDefaultsOnly, Category = "Mutator", meta = (ClampMin = "1.0"))
	float SpeedMultiplier = 2.0f;

	virtual void OnPlayerSpawned(AUWCharacter* Character) override;
};
