// Copyright NALWorlds Team. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWAffordanceSocket.generated.h"

USTRUCT(BlueprintType)
struct UWAUTOLABEL_API FUWAffordanceSocket
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AutoLabel")
    FName Name;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AutoLabel")
    FTransform LocalTransform;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AutoLabel")
    float Confidence = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AutoLabel")
    FName Source;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AutoLabel")
    FGameplayTag AffordanceTag;
};
