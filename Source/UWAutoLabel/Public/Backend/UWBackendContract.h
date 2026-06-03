// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWBackendContract.generated.h"

USTRUCT()
struct UWAUTOLABEL_API FUWLabelRequest
{
    GENERATED_BODY()

    FString ImageBase64;
    TArray<FString> Views;
    FString AssetHash;
    /** Per-axis white-list. Backend MUST only return tags from these. */
    TMap<FName, FGameplayTagContainer> AllowedTags;
    float MinConfidence = 0.5f;
    int32 MaxTagsPerAxis = 3;
    int32 TimeoutMs = 5000;
};

USTRUCT()
struct UWAUTOLABEL_API FUWLabelAxisResult
{
    GENERATED_BODY()

    TArray<FString> TagNames;
    float Confidence = 0.f;
    FString Source;
};

USTRUCT()
struct UWAUTOLABEL_API FUWLabelResponse
{
    GENERATED_BODY()

    TMap<FName, FUWLabelAxisResult> Axes;
    FString ModelVersion;
    float LatencyMs = 0.f;
};

/** Pure serializer/parser/enforcer. */
struct UWAUTOLABEL_API FUWBackendContract
{
    static FString SerializeRequest(const FUWLabelRequest& Req);

    /** Returns false + Error string if JSON shape is malformed. */
    static bool ParseResponse(const FString& Body, FUWLabelResponse& OutResp, FString& OutError);

    /** Strips tags not in `AllowedTags`. Increments `OutViolations` per dropped tag. */
    static void EnforceSchema(FUWLabelResponse& Resp,
        const TMap<FName, FGameplayTagContainer>& AllowedTags, int32& OutViolations);
};
