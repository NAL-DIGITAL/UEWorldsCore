// Copyright NALWorlds Team. All Rights Reserved.
#include "Capture/UWJpegEncoder.h"
#include "IImageWrapperModule.h"
#include "IImageWrapper.h"
#include "Modules/ModuleManager.h"
#include "Misc/Base64.h"

bool FUWJpegEncoder::EncodeRgbaToBase64(const TArray<uint8>& Pixels,
    int32 Width, int32 Height, int32 Quality, FString& OutBase64)
{
    OutBase64.Reset();
    if (Pixels.Num() == 0 || Width <= 0 || Height <= 0) { return false; }
    if (Pixels.Num() != Width * Height * 4) { return false; }
    IImageWrapperModule& M = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
    TSharedPtr<IImageWrapper> W = M.CreateImageWrapper(EImageFormat::JPEG);
    if (!W.IsValid()) { return false; }
    if (!W->SetRaw(Pixels.GetData(), Pixels.Num(), Width, Height, ERGBFormat::RGBA, 8)) { return false; }
    const TArray64<uint8>& Compressed = W->GetCompressed(FMath::Clamp(Quality, 1, 100));
    if (Compressed.Num() == 0) { return false; }
    OutBase64 = FBase64::Encode(TArray<uint8>(Compressed.GetData(), Compressed.Num()));
    return true;
}
