// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UWAutoLabelSettings.generated.h"

UCLASS(Config=Game, defaultconfig, meta=(DisplayName="UW Auto-Label"))
class UWAUTOLABEL_API UUWAutoLabelSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UUWAutoLabelSettings();

    /** Base URL for vision backend (wan2gp local, or NAL NET cloud). */
    UPROPERTY(Config, EditAnywhere, Category="Backend")
    FString BackendBaseUrl = TEXT("http://localhost:8150");

    /** API key for cloud endpoints (JWT bearer). Leave empty for local dev. */
    UPROPERTY(Config, EditAnywhere, Category="Backend")
    FString ApiKey;

    /** Per-request timeout in seconds. */
    UPROPERTY(Config, EditAnywhere, Category="Backend", meta=(ClampMin="1", ClampMax="600"))
    float RequestTimeoutSeconds = 30.f;

    /** Max in-flight backend requests across all cascades. */
    UPROPERTY(Config, EditAnywhere, Category="Backend", meta=(ClampMin="1", ClampMax="32"))
    int32 MaxConcurrentRequests = 4;

    /** JPEG quality for transferred renders (1-100). */
    UPROPERTY(Config, EditAnywhere, Category="Backend", meta=(ClampMin="1", ClampMax="100"))
    int32 JpegQuality = 90;

    /** Use existing UWVisionTagger (ONNX in-engine) for Stage 1 instead of backend. */
    UPROPERTY(Config, EditAnywhere, Category="Cascade")
    bool bPreferLocalCLIP = true;

    /** Register Stage 2 (rich vision: full body + PBR sub-pipeline) gated on the Function axis. */
    UPROPERTY(Config, EditAnywhere, Category="Cascade|Stages")
    bool bEnableStage2 = true;

    /** Register Stage 3 (part-level affordance sockets) gated on the Affordance axis. */
    UPROPERTY(Config, EditAnywhere, Category="Cascade|Stages")
    bool bEnableStage3 = true;

    UPROPERTY(EditAnywhere, Config, Category = "Cascade|ShareCache")
    bool bEnableShareCache = false;

    UPROPERTY(EditAnywhere, Config, Category = "Cascade|ShareCache")
    FString ShareCacheUrl = TEXT("http://localhost:8000/api/v1/tag-cache");

    /** Per-axis thresholds. Empty = use UWAutoLabelAxes::GetDefaultGateThresholds. */
    UPROPERTY(Config, EditAnywhere, Category="Cascade")
    TMap<FName, float> GateThresholdOverrides;

    /** Bumped on breaking taxonomy changes to invalidate all cached profiles. */
    UPROPERTY(Config, EditAnywhere, Category="Cascade")
    int32 SchemaVersion = 1;

    /** Allow uploading mesh thumbnails to share-cache tier. UGC opt-out. */
    UPROPERTY(Config, EditAnywhere, Category="Privacy")
    bool bAllowShareCache = true;

    virtual FName GetCategoryName() const override { return TEXT("UEWorldsCore"); }
};
