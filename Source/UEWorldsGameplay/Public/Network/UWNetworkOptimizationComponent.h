// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Network/UWNetworkPresets.h"
#include "UWNetworkOptimizationComponent.generated.h"

/**
 * Auto-applies network optimization presets to owning actor.
 * Add to any actor to get optimized replication settings.
 * If NetworkPreset is left as Custom, attempts to auto-detect from actor class.
 */
UCLASS(ClassGroup = (UWorlds), meta = (BlueprintSpawnableComponent))
class UEWORLDSGAMEPLAY_API UUWNetworkOptimizationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWNetworkOptimizationComponent();

	/** Network preset to apply. Custom = auto-detect from actor class. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network Optimization")
	EUWNetworkPreset NetworkPreset = EUWNetworkPreset::Custom;

	/** If true, apply preset on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network Optimization")
	bool bApplyOnBeginPlay = true;

	/** Override settings (only used when NetworkPreset is Custom and not auto-detected) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network Optimization", meta = (EditCondition = "NetworkPreset == EUWNetworkPreset::Custom"))
	FUWNetworkSettings CustomSettings;

	/** Apply the current preset */
	UFUNCTION(BlueprintCallable, Category = "Network Optimization")
	void ApplyNetworkPreset();

	/** Get the resolved preset (after auto-detection) */
	UFUNCTION(BlueprintPure, Category = "Network Optimization")
	EUWNetworkPreset GetResolvedPreset() const;

protected:
	virtual void BeginPlay() override;

private:
	/** Auto-detect preset from owner's class */
	EUWNetworkPreset DetectPresetFromOwner() const;
};
