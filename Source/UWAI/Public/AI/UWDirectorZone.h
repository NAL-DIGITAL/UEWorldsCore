// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Volume.h"
#include "UWDirectorZone.generated.h"

class UUWSpawnWaveConfig;
class UCurveFloat;

/**
 * AUWDirectorZone — per-zone AI Director configuration volume.
 *
 * Place in the level to define zone-specific pacing, wave templates,
 * and population limits. The Director discovers zones via overlap
 * and applies zone-specific settings when players enter.
 */
UCLASS(Blueprintable)
class UWAI_API AUWDirectorZone : public AVolume
{
	GENERATED_BODY()

public:
	AUWDirectorZone();

	/** Intensity curve — maps game time (X) to desired intensity 0-1 (Y) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|AI|Director")
	TObjectPtr<UCurveFloat> IntensityCurve = nullptr;

	/** Wave templates available for this zone */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|AI|Director")
	TArray<TObjectPtr<UUWSpawnWaveConfig>> WaveTemplates;

	/** Max NPC population within this zone */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|AI|Director", meta = (ClampMin = "1"))
	int32 MaxPopulation = 50;

	/** Budget regeneration rate override for this zone (points/sec) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|AI|Director", meta = (ClampMin = "0.0"))
	float BudgetRegenRate = 2.0f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
