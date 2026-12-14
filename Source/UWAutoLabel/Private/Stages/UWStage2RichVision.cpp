// Copyright NALWorlds Team. All Rights Reserved.

#include "Stages/UWStage2RichVision.h"
#include "UWAutoLabel.h"   // LogUWAutoLabel
#include "Backend/UWVisionBackendClient.h"
#include "Backend/UWBackendEndpoints.h"
#include "Backend/UWBackendContract.h"
#include "Capture/UWCaptureCache.h"
#include "Capture/UWJpegEncoder.h"
#include "PBR/UWPBRClassifier.h"
#include "PBR/UWPBRStatistics.h"
#include "PBR/UWPBRSampler.h"
#include "TagProfile/UWTagProfile.h"
#include "TagProfile/UWAxisDefinitions.h"
#include "Cascade/UWStageContext.h"
#include "GameplayTagContainer.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/Actor.h"
#include "Engine/Engine.h"

FUWStageResult UUWStage2RichVision::Run(FUWTagProfile& InOutProfile, const FUWStageContext& Context)
{
    UUWVisionBackendClient* Client = GEngine
        ? GEngine->GetEngineSubsystem<UUWVisionBackendClient>() : nullptr;
    if (!Client)
    {
        FUWStageResult R; R.Status = EUWStageStatus::Skipped;
        R.Detail = TEXT("no backend client");
        return R;
    }

    FUWLabelRequest Req;
    Req.AssetHash = InOutProfile.ContentHash;
    Req.AllowedTags = Context.AllowedTags;
    Req.MinConfidence = 0.6f;
    Req.MaxTagsPerAxis = 3;
    if (Context.Captures.IsValid())
    {
        if (const TArray<FUWCachedView>* Views = Context.Captures->Get(InOutProfile.ContentHash))
        {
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
    Req.Views = { TEXT("front"), TEXT("threequarter"), TEXT("top") };

    FUWStageResult Result; Result.Status = EUWStageStatus::Skipped;

    // The stage contract is synchronous — Run returns FUWStageResult by value —
    // but CallEndpoint is asynchronous. Capturing InOutProfile and Result by
    // reference is only safe while this frame is still on the stack, which is
    // the case for the mock transport (it answers inline) and is NOT the case
    // for a real backend: that reply arrived seconds later and wrote into a
    // destroyed stack frame. That was the EXCEPTION_ACCESS_VIOLATION in
    // UnrealEditor-HTTP.dll which killed every long headless test run.
    //
    // This flag makes a late reply a no-op instead of memory corruption. It does
    // not make late results usable — applying them needs an asynchronous stage
    // contract, which is a design decision, not a bug fix. See
    // UWLife/docs/DUPLICATES_AND_OWNERSHIP.md §5a.
    TSharedRef<bool> bFrameAlive = MakeShared<bool>(true);

    Client->CallEndpoint(UWAutoLabelEndpoints::RichVision, Req,
        FUWBackendCallback::CreateLambda(
            [&InOutProfile, &Result, bFrameAlive, this](const FUWLabelResponse& Resp, bool bOk, const FString& Err)
            {
                if (!*bFrameAlive)
                {
                    UE_LOG(LogUWAutoLabel, Warning,
                        TEXT("Stage2_RichVision: backend replied after the stage returned; "
                             "result discarded. The stage runs synchronously while the client is async."));
                    return;
                }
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

    // PBR sub-pipeline — applies even if backend skipped this asset.
    if (AActor* Act = Context.Actor.Get())
    {
        TArray<UStaticMeshComponent*> Comps;
        Act->GetComponents<UStaticMeshComponent>(Comps);
        for (UStaticMeshComponent* SMC : Comps)
        {
            const int32 NumMats = SMC ? SMC->GetNumMaterials() : 0;
            for (int32 i = 0; i < NumMats; ++i)
            {
                if (UMaterialInterface* M = SMC->GetMaterial(i))
                {
                    FUWPBRStatistics Stats;
                    if (FUWPBRSampler::SampleMaterial(M, Context.World.Get(), 64, Stats))
                    {
                        ApplyPBRStatsToProfile(InOutProfile, Stats);
                    }
                }
            }
        }
    }

    // Any reply arriving from here on must not touch this frame.
    *bFrameAlive = false;
    return Result;
}

void UUWStage2RichVision::ApplyPBRStatsToProfile(FUWTagProfile& P, const FUWPBRStatistics& S)
{
    float Conf = 0.f;
    const FGameplayTag Tag = FUWPBRClassifier::ClassifyMaterial(S, Conf);
    if (Tag.IsValid())
    {
        FUWAxisProfile A;
        A.Source = FName(TEXT("pbr-heuristic"));
        A.Confidence = Conf;
        A.Tags.AddTag(Tag);
        P.SetAxis(FName(TEXT("Material")), A, FName(TEXT("Stage2_RichVision")));
    }
    if (FUWPBRClassifier::IsLightSource(S))
    {
        FUWAxisProfile Fn;
        Fn.Source = FName(TEXT("pbr-heuristic"));
        Fn.Confidence = 0.7f;
        Fn.Tags.AddTag(FGameplayTag::RequestGameplayTag(
            TEXT("UW.Taxonomy.Function.LightSource"), false));
        P.SetAxis(FName(TEXT("Function")), Fn, FName(TEXT("Stage2_RichVision")));
    }
}
