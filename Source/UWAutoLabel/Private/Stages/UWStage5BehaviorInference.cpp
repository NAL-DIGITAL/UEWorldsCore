// Copyright NALWorlds Team. All Rights Reserved.

#include "Stages/UWStage5BehaviorInference.h"
#include "TagProfile/UWAxisDefinitions.h"
#include "Heuristics/UWAudioSurfaceMap.h"
#include "Heuristics/UWReactionRules.h"
#include "Heuristics/UWMaterialDensityTable.h"
#include "Engine/StaticMesh.h"

namespace
{
    static void ApplyAxis(FUWTagProfile& P, FName Axis, const FGameplayTagContainer& Tags,
        float Confidence)
    {
        if (Tags.IsEmpty()) return;
        FUWAxisProfile A;
        A.Tags = Tags;
        A.Confidence = Confidence;
        A.Source = TEXT("heuristic");
        P.SetAxis(Axis, A, TEXT("Stage5_BehaviorInference"));
    }
}

FUWStageResult UUWStage5BehaviorInference::Run(FUWTagProfile& InOutProfile, const FUWStageContext& Context)
{
    const FUWAxisProfile* MaterialAxis = InOutProfile.FindAxis(UWAutoLabelAxes::Material);
    if (!MaterialAxis || MaterialAxis->Tags.IsEmpty())
    {
        FUWStageResult R; R.Status = EUWStageStatus::NoChange; return R;
    }

    bool bChanged = false;

    // Audio.Surface
    FGameplayTagContainer SurfaceTags;
    for (const FGameplayTag& MaterialTag : MaterialAxis->Tags)
    {
        const FGameplayTag Surface = UWAutoLabelAudio::GetSurfaceTag(MaterialTag);
        if (Surface.IsValid()) { SurfaceTags.AddTag(Surface); }
    }
    if (!SurfaceTags.IsEmpty())
    {
        ApplyAxis(InOutProfile, UWAutoLabelAxes::AudioSurface, SurfaceTags, 0.8f);
        bChanged = true;
    }

    // Reactions
    const FGameplayTagContainer ReactionTags = UWAutoLabelReactions::ForMaterials(MaterialAxis->Tags);
    if (!ReactionTags.IsEmpty())
    {
        ApplyAxis(InOutProfile, UWAutoLabelAxes::Reaction, ReactionTags, 0.8f);
        bChanged = true;
    }

    // Physics.Mass — only if we have a mesh
    if (UStaticMesh* Mesh = Context.Mesh.Get())
    {
        const FBoxSphereBounds Bounds = Mesh->GetBounds();
        const FVector Extent = Bounds.BoxExtent * 2.f;
        const float VolumeM3 = FMath::Max(0.001f, (Extent.X * Extent.Y * Extent.Z) / 1000000.f); // cm^3 -> m^3
        float DensityKgPerM3 = 1000.f;
        for (const FGameplayTag& MaterialTag : MaterialAxis->Tags)
        {
            DensityKgPerM3 = FMath::Max(DensityKgPerM3, UWAutoLabelMaterials::GetDensityKgPerM3(MaterialTag));
        }
        const float MassKg = VolumeM3 * DensityKgPerM3;

        FGameplayTagContainer PhysicsTags;
        if (MassKg < 1.f)        { PhysicsTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Physics.Mass.Light"), false)); }
        else if (MassKg < 25.f)  { PhysicsTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Physics.Mass.Medium"), false)); }
        else if (MassKg < 250.f) { PhysicsTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Physics.Mass.Heavy"), false)); }
        else                     { PhysicsTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Physics.Mass.Massive"), false)); }
        ApplyAxis(InOutProfile, UWAutoLabelAxes::Physics, PhysicsTags, 0.7f);
        bChanged = true;
    }

    FUWStageResult R;
    R.Status = bChanged ? EUWStageStatus::Updated : EUWStageStatus::NoChange;
    return R;
}
