// Copyright NALWorlds Team. All Rights Reserved.

#include "Stages/UWStage1WholeMeshVision.h"
#include "Backend/UWVisionBackendClient.h"
#include "Backend/UWBackendEndpoints.h"
#include "TagProfile/UWAxisDefinitions.h"
#include "UWAutoLabelSettings.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Misc/Base64.h"

FUWStageResult UUWStage1WholeMeshVision::Run(FUWTagProfile& InOutProfile, const FUWStageContext& Context)
{
    UUWVisionBackendClient* Client = GEngine ? GEngine->GetEngineSubsystem<UUWVisionBackendClient>() : nullptr;
    if (!Client)
    {
        FUWStageResult R; R.Status = EUWStageStatus::Skipped; R.Detail = TEXT("No backend client"); return R;
    }

    FUWLabelRequest Req;
    Req.AssetHash = InOutProfile.ContentHash;
    Req.AllowedTags = Context.AllowedTags;
    Req.MinConfidence = 0.5f;
    Req.MaxTagsPerAxis = 3;
    Req.ImageBase64 = TEXT("");  // Phase 1: empty payload — real capture wired in later commit
    Req.Views = { TEXT("front"), TEXT("back"), TEXT("left"), TEXT("right") };

    FUWStageResult Result;
    Result.Status = EUWStageStatus::Skipped;
    bool bDone = false;
    Client->CallEndpoint(UWAutoLabelEndpoints::WholeMesh, Req,
        FUWBackendCallback::CreateLambda(
            [&InOutProfile, &Result, &bDone, this](const FUWLabelResponse& Resp, bool bOk, const FString& Err)
            {
                bDone = true;
                if (!bOk)
                {
                    Result.Status = EUWStageStatus::Failed;
                    Result.Detail = Err;
                    return;
                }
                for (const TPair<FName, FUWLabelAxisResult>& Pair : Resp.Axes)
                {
                    FUWAxisProfile Axis;
                    Axis.Confidence = Pair.Value.Confidence;
                    Axis.Source = FName(*Pair.Value.Source);
                    for (const FString& TagStr : Pair.Value.TagNames)
                    {
                        const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*TagStr), false);
                        if (Tag.IsValid()) { Axis.Tags.AddTag(Tag); }
                    }
                    InOutProfile.SetAxis(Pair.Key, Axis, GetStageId());
                }
                if (!Resp.ModelVersion.IsEmpty())
                {
                    InOutProfile.ModelVersions.Add(GetStageId(), Resp.ModelVersion);
                }
                Result.Status = EUWStageStatus::Updated;
                Result.LatencyMs = Resp.LatencyMs;
            }));

    if (!bDone)
    {
        Result.Status = EUWStageStatus::Skipped;
        Result.Detail = TEXT("Async — not implemented in Phase 1 sync run");
    }
    return Result;
}
