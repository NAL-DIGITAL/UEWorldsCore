// Copyright NALWorlds Team. All Rights Reserved.
#include "Stages/UWStage3PartLevel.h"
#include "Probes/UWSittableProbe.h"
#include "Components/UWAffordanceSocketsComponent.h"
#include "TagProfile/UWTagProfile.h"
#include "Cascade/UWStageContext.h"
#include "GameFramework/Actor.h"
#include "Engine/StaticMesh.h"
#include "Backend/UWVisionBackendClient.h"
#include "Backend/UWBackendContract.h"
#include "Backend/UWBackendEndpoints.h"
#include "Capture/UWCaptureCache.h"
#include "Capture/UWJpegEncoder.h"
#include "Engine/Engine.h"

void UUWStage3PartLevel::MergeSocketsIntoProfile(FUWTagProfile& P,
    const TArray<FUWAffordanceSocket>& Sockets)
{
    if (Sockets.Num() == 0) return;
    FUWAxisProfile A;
    A.Source = FName(TEXT("heuristic"));
    float Sum = 0.f;
    for (const FUWAffordanceSocket& S : Sockets)
    {
        if (S.AffordanceTag.IsValid()) { A.Tags.AddTag(S.AffordanceTag); }
        Sum += S.Confidence;
    }
    A.Confidence = Sockets.Num() > 0 ? (Sum / Sockets.Num()) : 0.f;
    P.SetAxis(FName(TEXT("Affordance")), A, FName(TEXT("Stage3_PartLevel")));
}

FUWStageResult UUWStage3PartLevel::Run(FUWTagProfile& InOut, const FUWStageContext& Ctx)
{
    TArray<FUWAffordanceSocket> Sockets;
    UStaticMesh* Mesh = Ctx.Mesh.Get();
    if (Mesh)
    {
        FUWSittableProbe::ProbeMesh(Mesh, /*FloorZ=*/0.f, Sockets);
    }
    if (AActor* A = Ctx.Actor.Get())
    {
        if (Sockets.Num() > 0)
        {
            UUWAffordanceSocketsComponent* Comp =
                A->FindComponentByClass<UUWAffordanceSocketsComponent>();
            if (!Comp)
            {
                Comp = NewObject<UUWAffordanceSocketsComponent>(A);
                Comp->RegisterComponent();
                A->AddInstanceComponent(Comp);
            }
            for (const FUWAffordanceSocket& S : Sockets) { Comp->AddSocket(S); }
        }
    }
    MergeSocketsIntoProfile(InOut, Sockets);

    // Backend pass — SAM2 via /v1/label/part-seg. Runs regardless of heuristic outcome.
    bool bBackendUpdated = false;
    UUWVisionBackendClient* Client = GEngine
        ? GEngine->GetEngineSubsystem<UUWVisionBackendClient>() : nullptr;
    if (Client && Ctx.Captures.IsValid())
    {
        if (const TArray<FUWCachedView>* Views = Ctx.Captures->Get(InOut.ContentHash))
        {
            if (Views->Num() > 0)
            {
                FUWLabelRequest Req;
                Req.AssetHash = InOut.ContentHash;
                Req.AllowedTags = Ctx.AllowedTags;
                Req.MinConfidence = 0.6f;
                Req.MaxTagsPerAxis = 3;
                FString B64;
                FUWJpegEncoder::EncodeRgbaToBase64(
                    (*Views)[0].RgbaPixels, (*Views)[0].Width, (*Views)[0].Height, 90, B64);
                Req.ImageBase64 = MoveTemp(B64);

                Client->CallEndpoint(UWAutoLabelEndpoints::PartSeg, Req,
                    FUWBackendCallback::CreateLambda(
                        [&InOut, &bBackendUpdated, this](
                            const FUWLabelResponse& R, bool bOk, const FString& /*Err*/)
                        {
                            if (!bOk) return;
                            for (const TPair<FName, FUWLabelAxisResult>& P : R.Axes)
                            {
                                FUWAxisProfile A;
                                A.Confidence = P.Value.Confidence;
                                A.Source = FName(*P.Value.Source);
                                for (const FString& N : P.Value.TagNames)
                                {
                                    const FGameplayTag T = FGameplayTag::RequestGameplayTag(
                                        FName(*N), false);
                                    if (T.IsValid()) { A.Tags.AddTag(T); }
                                }
                                InOut.SetAxis(P.Key, A, GetStageId());
                            }
                            if (!R.ModelVersion.IsEmpty())
                            {
                                InOut.ModelVersions.Add(GetStageId(), R.ModelVersion);
                            }
                            bBackendUpdated = true;
                        }));
            }
        }
    }

    FUWStageResult R;
    R.Status = (Sockets.Num() > 0 || bBackendUpdated)
        ? EUWStageStatus::Updated : EUWStageStatus::NoChange;
    return R;
}
