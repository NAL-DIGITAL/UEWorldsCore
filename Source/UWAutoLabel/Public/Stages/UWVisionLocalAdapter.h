// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

struct FUWTagProfile;

/** Lightweight CLIP-style result handed off from UWVisionTaggerSubsystem. */
struct UWAUTOLABEL_API FUWVisionLocalResult
{
    FString Label;
    float Score = 0.f;
    FString ModelVersion;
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
