// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWTagProfile.generated.h"

USTRUCT(BlueprintType)
struct UWAUTOLABEL_API FUWAxisProfile
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    FGameplayTagContainer Tags;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    float Confidence = 0.f;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    FName Source = NAME_None;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    bool bHumanOverride = false;
};

USTRUCT(BlueprintType)
struct UWAUTOLABEL_API FUWStageProvenance
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    FName Stage = NAME_None;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    FName Axis = NAME_None;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    FName Source = NAME_None;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    float Confidence = 0.f;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    FDateTime Timestamp = FDateTime(0);
};

USTRUCT(BlueprintType)
struct UWAUTOLABEL_API FUWTagProfile
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    TMap<FName, FUWAxisProfile> Axes;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    FString AssetPath;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    FString ContentHash;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    TArray<FUWStageProvenance> Provenance;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    TMap<FName, FString> ModelVersions;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    FDateTime LastUpdated = FDateTime(0);

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    int32 SchemaVersion = 0;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    bool bRequiresReview = false;

    /** Merge an axis result from a stage. Returns false if rejected (human override).
     *  Replaces existing axis if NewProfile.Confidence > existing OR existing is empty. */
    bool SetAxis(FName Axis, const FUWAxisProfile& NewProfile, FName Stage);

    const FUWAxisProfile* FindAxis(FName Axis) const;

    /** Mark bRequiresReview = true if any non-empty axis confidence is below threshold. */
    void RecomputeReviewFlag(float ReviewThreshold);

    /** Get all tags across all axes as a single container. */
    FGameplayTagContainer GetAllTags() const;
};
