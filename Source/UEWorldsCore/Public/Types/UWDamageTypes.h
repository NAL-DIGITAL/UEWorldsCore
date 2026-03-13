// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWDamageTypes.generated.h"

/**
 * Context for a damage event
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWDamageContext
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	TWeakObjectPtr<AActor> Instigator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	TWeakObjectPtr<AActor> DamageCauser;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float BaseDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	FGameplayTag DamageType;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	FGameplayTagContainer DamageTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	FName HitBone = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	FVector HitLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	FVector HitNormal = FVector::UpVector;
};

/**
 * Context for a death event
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWDeathContext
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Death")
	TWeakObjectPtr<AActor> Killer;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Death")
	FGameplayTag DamageType;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Death")
	FGameplayTag WeaponType;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Death")
	FName HitBone = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Death")
	float FinalDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Death")
	FGameplayTagContainer DeathTags;
};
