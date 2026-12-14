// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UWDestructionProfile.generated.h"

/**
 * Resolved destruction behavior for an object, across the three taxonomy axes:
 *  - Pattern   (Affordance): how it breaks    — UW.Taxonomy.Function.Destructible.*
 *  - Integrity (Property):   how tough it is  — UW.Taxonomy.Destruction.Integrity.*
 *  - NetTier   (Property):   sync significance — UW.Taxonomy.Destruction.Net.*
 *
 * This is the data the DestructibleObject primitive (and the auto-wrapper) reads to
 * decide which destruction tech family to drive: cosmetic Chaos debris, networked
 * state-swap, voxel carve, etc.
 */
USTRUCT(BlueprintType)
struct UWTAXONOMY_API FUWDestructionProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destruction")
	FGameplayTag Pattern;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destruction")
	FGameplayTag Integrity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destruction")
	FGameplayTag NetTier;

	bool IsValid() const { return Pattern.IsValid(); }
};

/**
 * Maps a material taxonomy tag (UW.Taxonomy.Material.*) to its default destruction
 * profile. This is the "material-driven destruction" table (R6 Siege RealBlast style):
 * the material an object is made of decides how it breaks.
 */
UCLASS()
class UWTAXONOMY_API UUWDestructionProfileLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Returns the default destruction profile for a given material tag. */
	UFUNCTION(BlueprintCallable, Category = "UW|Destruction")
	static FUWDestructionProfile GetDefaultDestructionProfile(const FGameplayTag& MaterialTag);
};
