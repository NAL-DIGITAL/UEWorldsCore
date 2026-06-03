// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/AssetUserData.h"
#include "TagProfile/UWTagProfile.h"
#include "UWTagProfileAssetUserData.generated.h"

class UStaticMesh;

UCLASS()
class UWAUTOLABEL_API UUWTagProfileAssetUserData : public UAssetUserData
{
    GENERATED_BODY()

public:
    UPROPERTY()
    FUWTagProfile Profile;

    /** Write profile into mesh's AssetUserData array (replacing existing). */
    static void Write(UStaticMesh* Mesh, const FUWTagProfile& InProfile);

    /** Read profile from mesh. Returns false if no profile attached. */
    static bool Read(const UStaticMesh* Mesh, FUWTagProfile& OutProfile);

    /** Remove profile from mesh if present. */
    static void Clear(UStaticMesh* Mesh);
};
