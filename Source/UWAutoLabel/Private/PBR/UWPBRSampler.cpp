// Copyright NALWorlds Team. All Rights Reserved.
#include "PBR/UWPBRSampler.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"

FUWPBRStatistics FUWPBRSampler::ComputeFromMetallicRoughness(
    const TArray<FLinearColor>& Pixels, int32 W, int32 H)
{
    FUWPBRStatistics S;
    const int32 N = Pixels.Num();
    if (N == 0 || W <= 0 || H <= 0) { return S; }
    float Msum = 0.f, Rsum = 0.f, Esum = 0.f;
    FLinearColor ASum(0,0,0,0);
    for (const FLinearColor& P : Pixels)
    {
        Msum += P.R; Rsum += P.G;
        ASum.R += P.B;
        ASum.G += P.A;
        Esum += P.A;
    }
    S.MetallicMean = Msum / N;
    S.RoughnessMean = Rsum / N;
    S.EmissiveMean = Esum / N;
    S.AlbedoDominant = FLinearColor(ASum.R / N, ASum.G / N, 0.f, 1.f);
    float Mvar = 0.f, Rvar = 0.f;
    for (const FLinearColor& P : Pixels)
    {
        Mvar += FMath::Square(P.R - S.MetallicMean);
        Rvar += FMath::Square(P.G - S.RoughnessMean);
    }
    S.MetallicVar = Mvar / N;
    S.RoughnessVar = Rvar / N;
    return S;
}

bool FUWPBRSampler::SampleMaterial(UMaterialInterface* Material, UWorld* /*World*/,
    int32 SampleSize, FUWPBRStatistics& OutStats)
{
    if (!Material) { return false; }
    SampleSize = FMath::Clamp(SampleSize, 4, 256);

    TArray<UTexture*> Textures;
    Material->GetUsedTextures(Textures, EMaterialQualityLevel::High, GMaxRHIShaderPlatform);
    for (UTexture* T : Textures)
    {
        UTexture2D* T2 = Cast<UTexture2D>(T);
        if (!T2) continue;
        FTexturePlatformData* PD = T2->GetPlatformData();
        if (!PD || PD->Mips.Num() == 0) continue;
        FTexture2DMipMap& Mip0 = PD->Mips[0];
        const int32 MipW = static_cast<int32>(Mip0.SizeX);
        const int32 MipH = static_cast<int32>(Mip0.SizeY);
        const int32 W = FMath::Min(MipW, SampleSize);
        const int32 H = FMath::Min(MipH, SampleSize);
        if (W <= 0 || H <= 0) continue;
        const void* Data = Mip0.BulkData.LockReadOnly();
        if (!Data) continue;
        TArray<FLinearColor> Pixels;
        Pixels.Reserve(W * H);
        const FColor* C = static_cast<const FColor*>(Data);
        for (int32 Y = 0; Y < H; ++Y)
        {
            for (int32 X = 0; X < W; ++X)
            {
                Pixels.Add(C[Y * MipW + X].ReinterpretAsLinear());
            }
        }
        Mip0.BulkData.Unlock();
        OutStats = ComputeFromMetallicRoughness(Pixels, W, H);
        return true;
    }
    return false;
}
