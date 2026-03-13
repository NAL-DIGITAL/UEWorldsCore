// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Engine/EngineTypes.h"
#include "UWNetworkPresets.generated.h"

UENUM(BlueprintType)
enum class EUWNetworkPreset : uint8
{
	/** Fully dormant, never replicates updates. For static world geometry. */
	Static,
	/** Dormant when not recently changed. ~2Hz when active. Doors, spawners. */
	LowFrequency,
	/** Dormant when idle. ~10Hz when active. Pickups, platforms, destructibles. */
	MediumFrequency,
	/** Always relevant, ~30Hz. Projectiles, fast-moving objects. */
	HighFrequency,
	/** Push model, high priority, always relevant. Player characters. */
	PlayerControlled,
	/** Manual configuration — preset not applied. */
	Custom
};

USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWNetworkSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network")
	float NetUpdateFrequency = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network")
	float MinNetUpdateFrequency = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network")
	float NetCullDistanceSquared = 225000000.0f; // 15000 units

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network")
	float NetPriority = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network")
	TEnumAsByte<ENetDormancy> NetDormancy = DORM_DormantAll;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network")
	bool bAlwaysRelevant = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network")
	bool bOnlyRelevantToOwner = false;
};

/**
 * Static helper for applying network optimization presets to actors.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWNetworkPresets : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Get default network settings for a preset */
	UFUNCTION(BlueprintPure, Category = "UW Network")
	static FUWNetworkSettings GetSettingsForPreset(EUWNetworkPreset Preset);

	/** Apply a preset to an actor */
	UFUNCTION(BlueprintCallable, Category = "UW Network")
	static void ApplyPresetToActor(AActor* Actor, EUWNetworkPreset Preset);

	/** Apply custom settings to an actor */
	UFUNCTION(BlueprintCallable, Category = "UW Network")
	static void ApplySettingsToActor(AActor* Actor, const FUWNetworkSettings& Settings);
};
