// Copyright NALWorlds Team. All Rights Reserved.
#include "PBR/UWPBRClassifier.h"

FGameplayTag FUWPBRClassifier::ClassifyMaterial(const FUWPBRStatistics& S, float& OutConf)
{
    OutConf = 0.f;
    auto Tag = [](const TCHAR* Name) {
        return FGameplayTag::RequestGameplayTag(FName(Name), /*ErrorIfNotFound=*/false);
    };

    // Glass: very low roughness, low metallic.
    if (S.MetallicMean < 0.2f && S.RoughnessMean < 0.15f)
    {
        OutConf = 0.7f;
        return Tag(TEXT("UW.Taxonomy.Material.Glass"));
    }
    // Metal: high metallic.
    if (S.MetallicMean > 0.7f)
    {
        OutConf = 0.85f;
        return Tag(TEXT("UW.Taxonomy.Material.Metal"));
    }
    // Non-metallic branch: discriminate wood vs stone vs fabric via albedo + roughness.
    if (S.MetallicMean < 0.2f)
    {
        const FLinearColor& A = S.AlbedoDominant;
        const float Brownness = A.R - A.B;
        const float MaxChan = FMath::Max3(A.R, A.G, A.B);
        const float MinChan = FMath::Min3(A.R, A.G, A.B);
        const float Grayness = MaxChan > 0.f ? (MinChan / (MaxChan + 1e-4f)) : 0.f;
        if (Brownness > 0.1f && A.R > 0.2f && A.R < 0.6f)
        {
            OutConf = 0.7f;
            return Tag(TEXT("UW.Taxonomy.Material.Wood"));
        }
        if (Grayness > 0.85f && S.RoughnessMean > 0.5f)
        {
            OutConf = 0.65f;
            return Tag(TEXT("UW.Taxonomy.Material.Stone"));
        }
        if (S.RoughnessMean > 0.6f)
        {
            OutConf = 0.5f;
            return Tag(TEXT("UW.Taxonomy.Material.Fabric"));
        }
    }
    return FGameplayTag();
}

bool FUWPBRClassifier::IsLightSource(const FUWPBRStatistics& S)
{
    return S.EmissiveMean > 0.5f;
}
