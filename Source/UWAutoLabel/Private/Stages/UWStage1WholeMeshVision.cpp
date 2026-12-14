// Copyright NALWorlds Team. All Rights Reserved.

#include "Stages/UWStage1WholeMeshVision.h"
#include "Backend/UWVisionBackendClient.h"
#include "Backend/UWBackendEndpoints.h"
#include "Capture/UWCaptureCache.h"
#include "Capture/UWJpegEncoder.h"
#include "Stages/UWVisionLocalAdapter.h"
#include "TagProfile/UWAxisDefinitions.h"
#include "UWAutoLabelSettings.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Features/IModularFeatures.h"
#include "Misc/Base64.h"

FUWStageResult UUWStage1WholeMeshVision::Run(FUWTagProfile& InOutProfile, const FUWStageContext& Context)
{
    const UUWAutoLabelSettings* Settings = GetDefault<UUWAutoLabelSettings>();
    const bool bUseLocal = !bForceRemote && Settings && Settings->bPreferLocalCLIP;

    if (bUseLocal)
    {
        UStaticMesh* Mesh = Context.Mesh.Get();
        UWorld* World = Context.World.Get();
        if (!Mesh || !World)
        {
            FUWStageResult R; R.Status = EUWStageStatus::Skipped;
            R.Detail = TEXT("Local CLIP needs Mesh+World"); return R;
        }
        const FName FeatureName = IUWLocalVisionClassifierFeature::GetModularFeatureName();
        IModularFeatures& Features = IModularFeatures::Get();
        if (!Features.IsModularFeatureAvailable(FeatureName))
        {
            FUWStageResult R; R.Status = EUWStageStatus::Skipped;
            R.Detail = TEXT("Vision tagger subsystem missing"); return R;
        }

        const IUWLocalVisionClassifierFeature& LocalClassifier =
            Features.GetModularFeature<IUWLocalVisionClassifierFeature>(FeatureName);

        FUWVisionLocalResult Mapped;
        if (!LocalClassifier.ClassifyMesh(World, Mesh, Mapped))
        {
            FUWStageResult R; R.Status = EUWStageStatus::Skipped;
            R.Detail = TEXT("Vision tagger subsystem missing"); return R;
        }

        const bool bApplied = FUWVisionLocalAdapter::ApplyToProfile(Mapped, InOutProfile);
        if (bApplied && !Mapped.ModelVersion.IsEmpty())
        {
            InOutProfile.ModelVersions.Add(GetStageId(), Mapped.ModelVersion);
        }

        FUWStageResult R;
        R.Status = bApplied ? EUWStageStatus::Updated : EUWStageStatus::NoChange;
        R.Detail = bApplied
            ? FString::Printf(TEXT("Local CLIP path: '%s' -> taxonomy"), *Mapped.Label)
            : FString::Printf(TEXT("Local CLIP path: '%s' has no mapping"), *Mapped.Label);
        return R;
    }

    // Backend branch (same as Task 17)
    UUWVisionBackendClient* Client = GEngine ? GEngine->GetEngineSubsystem<UUWVisionBackendClient>() : nullptr;
    if (!Client) { FUWStageResult R; R.Status = EUWStageStatus::Skipped; R.Detail = TEXT("No backend client"); return R; }

    FUWLabelRequest Req;
    Req.AssetHash = InOutProfile.ContentHash;
    Req.AllowedTags = Context.AllowedTags;
    Req.MinConfidence = 0.5f;
    Req.MaxTagsPerAxis = 3;

    // Pull cached views, JPEG-encode the first one. Fall back to empty.
    if (Context.Captures.IsValid())
    {
        if (const TArray<FUWCachedView>* Views = Context.Captures->Get(InOutProfile.ContentHash))
        {
            for (const FUWCachedView& V : *Views)
            {
                Req.Views.Add(FString::Printf(TEXT("az%dEl%d"),
                    FMath::RoundToInt(V.Azimuth), FMath::RoundToInt(V.Elevation)));
            }
            if (Views->Num() > 0)
            {
                FString B64;
                if (FUWJpegEncoder::EncodeRgbaToBase64(
                        (*Views)[0].RgbaPixels, (*Views)[0].Width, (*Views)[0].Height, 90, B64))
                {
                    Req.ImageBase64 = MoveTemp(B64);
                }
            }
        }
    }
    if (Req.Views.Num() == 0)
    {
        Req.Views = { TEXT("front"), TEXT("back"), TEXT("left"), TEXT("right") };
    }

    FUWStageResult Result; Result.Status = EUWStageStatus::Skipped;
    bool bDone = false;
    Client->CallEndpoint(UWAutoLabelEndpoints::WholeMesh, Req,
        FUWBackendCallback::CreateLambda(
            [&InOutProfile, &Result, &bDone, this](const FUWLabelResponse& Resp, bool bOk, const FString& Err)
            {
                bDone = true;
                if (!bOk) { Result.Status = EUWStageStatus::Failed; Result.Detail = Err; return; }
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
    return Result;
}
