// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWStageStatus.generated.h"

UENUM(BlueprintType)
enum class EUWStageStatus : uint8
{
    /** Stage ran and updated profile. */
    Updated,
    /** Stage ran but did not need to update profile (already good). */
    NoChange,
    /** Stage was skipped (gate said no, or feature off). */
    Skipped,
    /** Stage failed (backend down, timeout). Profile not updated; safe to retry. */
    Failed,
    /** Stage failed with a permanent error (schema violation). Don't retry. */
    Rejected
};

USTRUCT(BlueprintType)
struct UWAUTOLABEL_API FUWStageResult
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    EUWStageStatus Status = EUWStageStatus::Skipped;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    FString Detail;

    UPROPERTY(BlueprintReadOnly, Category="AutoLabel")
    float LatencyMs = 0.f;
};
