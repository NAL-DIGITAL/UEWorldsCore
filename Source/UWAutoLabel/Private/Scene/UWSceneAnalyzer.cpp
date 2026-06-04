// Copyright NALWorlds Team. All Rights Reserved.
#include "Scene/UWSceneAnalyzer.h"
#include "Engine/World.h"
#include "Scene/UWSpatialClusterer.h"
#include "Core/UWGameplayTags.h"
#include "Backend/UWVisionBackendClient.h"
#include "Backend/UWBackendContract.h"
#include "Backend/UWBackendEndpoints.h"
#include "Engine/Engine.h"

void UUWSceneAnalyzer::AnalyzeWorld(UWorld* World, FUWSceneTags& Out) const
{
    Out = FUWSceneTags();
    if (!World) return;
    // Sub-analyses wired in subsequent Phase 2 tasks (23-29).
}

void UUWSceneAnalyzer::AnalyzeActorPositions(const TArray<FVector>& Pts,
    float EpsCm, int32 MinPts, FUWSceneTags& Out) const
{
    TArray<int32> Labels;
    const int32 N = FUWSpatialClusterer::DBSCAN(Pts, EpsCm, MinPts, Labels);
    for (int32 c = 0; c < N; ++c)
    {
        FBox B(EForceInit::ForceInit);
        for (int32 i = 0; i < Pts.Num(); ++i)
        {
            if (Labels[i] == c) { B += Pts[i]; }
        }
        FUWSceneRegion R;
        R.Bounds = B;
        R.Tags.AddTag(UWTags::SpatialRegionRoom.GetTag());
        R.Confidence = 0.6f;
        Out.SpatialRegions.Add(R);
    }
}

void UUWSceneAnalyzer::RequestRoomCaption(const FString& B64,
    const TMap<FName, FGameplayTagContainer>& Allowed, FUWSceneTags& InOut) const
{
    UUWVisionBackendClient* Client = GEngine
        ? GEngine->GetEngineSubsystem<UUWVisionBackendClient>() : nullptr;
    if (!Client) return;
    FUWLabelRequest Req;
    Req.AssetHash = TEXT("scene");
    Req.AllowedTags = Allowed;
    Req.ImageBase64 = B64;
    Client->CallEndpoint(UWAutoLabelEndpoints::SceneGraph, Req,
        FUWBackendCallback::CreateLambda(
            [&InOut](const FUWLabelResponse& R, bool bOk, const FString&)
            {
                if (!bOk) return;
                for (const TPair<FName, FUWLabelAxisResult>& P : R.Axes)
                {
                    if (P.Key != FName(TEXT("Spatial"))) continue;
                    for (const FString& N : P.Value.TagNames)
                    {
                        FUWSceneRegion Reg;
                        Reg.Confidence = P.Value.Confidence;
                        Reg.Caption = N;
                        const FGameplayTag T = FGameplayTag::RequestGameplayTag(FName(*N), false);
                        if (T.IsValid()) { Reg.Tags.AddTag(T); }
                        InOut.SpatialRegions.Add(MoveTemp(Reg));
                    }
                }
            }));
}
