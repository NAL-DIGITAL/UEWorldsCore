// Copyright NALWorlds Team. All Rights Reserved.
#include "Stages/UWStage3PartLevel.h"
#include "Probes/UWSittableProbe.h"
#include "Components/UWAffordanceSocketsComponent.h"
#include "TagProfile/UWTagProfile.h"
#include "Cascade/UWStageContext.h"
#include "GameFramework/Actor.h"
#include "Engine/StaticMesh.h"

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
    FUWStageResult R;
    R.Status = Sockets.Num() > 0 ? EUWStageStatus::Updated : EUWStageStatus::NoChange;
    return R;
}
