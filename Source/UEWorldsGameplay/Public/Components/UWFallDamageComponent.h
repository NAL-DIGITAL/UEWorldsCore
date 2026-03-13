// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWFallDamageComponent.generated.h"

class UCurveFloat;

/**
 * Applies damage to the owning character when landing from a fall.
 * Uses velocity thresholds and an optional curve to map fall speed to damage.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UEWORLDSGAMEPLAY_API UUWFallDamageComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWFallDamageComponent();

	/** Minimum fall velocity required to deal any damage */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|FallDamage")
	float MinDamageVelocity = 600.0f;

	/** Fall velocity at which maximum damage is dealt */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|FallDamage")
	float MaxDamageVelocity = 2000.0f;

	/** Maximum damage dealt at MaxDamageVelocity (or above) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|FallDamage")
	float MaxDamage = 100.0f;

	/** If true, fall damage can kill the character */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|FallDamage")
	bool bLethal = true;

	/** Optional curve mapping normalized velocity (0-1) to damage multiplier (0-1).
	 *  If not set, linear interpolation is used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|FallDamage")
	TObjectPtr<UCurveFloat> DamageCurve;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnLanded(const FHitResult& Hit);

	float CalculateDamage(float FallVelocity) const;
};
