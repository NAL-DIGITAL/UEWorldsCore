// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Features/IModularFeature.h"

class UStaticMesh;
class UWorld;
struct FUWCachedView;
struct FUWTagProfile;

/** Lightweight CLIP-style result handed off from a local vision classifier. */
struct UWAUTOLABEL_API FUWVisionLocalResult
{
    FString Label;
    float Score = 0.f;
    FString ModelVersion;
};

/** Optional modular feature implemented by local vision plugins (e.g. proprietary UWVisionTagger)
 *  so open-source UEWorldsCore/UWAutoLabel never depends on closed-source vision plugins. */
class UWAUTOLABEL_API IUWLocalVisionClassifierFeature : public IModularFeature
{
public:
    static FName GetModularFeatureName()
    {
        static const FName FeatureName(TEXT("UWLocalVisionClassifier"));
        return FeatureName;
    }

    virtual ~IUWLocalVisionClassifierFeature() = default;

    /** Classify a static mesh synchronously. Returns false if the local subsystem is unavailable. */
    virtual bool ClassifyMesh(UWorld* World, UStaticMesh* Mesh, FUWVisionLocalResult& OutResult) const = 0;

    /** Capture multi-angle views of a static mesh for downstream vision stages. Returns false if unavailable. */
    virtual bool CaptureMeshViews(UWorld* World, UStaticMesh* Mesh, TArray<FUWCachedView>& OutViews) const
    {
        return false;
    }
};

/** Maps a CLIP-style label string from the local vision tagger into a Taxonomy
 *  gameplay tag and applies it to the supplied FUWTagProfile.
 *
 *  Lookup is case-insensitive against a small allow-list of canonical labels.
 *  Returns false if the label is unknown OR the resolved tag is not registered. */
struct UWAUTOLABEL_API FUWVisionLocalAdapter
{
    static bool ApplyToProfile(const FUWVisionLocalResult& In, FUWTagProfile& Out);
};
