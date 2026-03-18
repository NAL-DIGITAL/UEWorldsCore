// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AI/UWTacticalComponent.h"
#include "UWBrainModuleData.generated.h"

class URpaiComposerBehavior;

/**
 * UUWBrainModuleData — DataAsset for modular brain configurations.
 *
 * Each module represents a cognitive specialization (CombatBrain, SocialBrain, ExplorerBrain).
 * Modules provide:
 *   - Additional action personality rules for tactical scoring
 *   - Optional RPAI behavior to augment the NPC's base behavior
 *
 * NPCData assets can reference multiple brain modules.
 */
UCLASS(BlueprintType)
class UWAI_API UUWBrainModuleData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Module display name (e.g., "CombatBrain", "SocialBrain"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Brain")
	FName ModuleName;

	/** Human-readable description. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Brain")
	FText Description;

	/** Action personality rules specific to this brain module. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Brain")
	TArray<FUWActionPersonalityRule> ActionRules;

	/** Optional RPAI behavior for this brain module. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Brain")
	TObjectPtr<URpaiComposerBehavior> Behavior;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("BrainModule"), GetFName());
	}
};
