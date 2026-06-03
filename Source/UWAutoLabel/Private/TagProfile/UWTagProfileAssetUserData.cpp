// Copyright NALWorlds Team. All Rights Reserved.

#include "TagProfile/UWTagProfileAssetUserData.h"
#include "Engine/StaticMesh.h"

void UUWTagProfileAssetUserData::Write(UStaticMesh* Mesh, const FUWTagProfile& InProfile)
{
    if (!Mesh) return;
    Mesh->RemoveUserDataOfClass(UUWTagProfileAssetUserData::StaticClass());
    UUWTagProfileAssetUserData* Data = NewObject<UUWTagProfileAssetUserData>(Mesh);
    Data->Profile = InProfile;
    Mesh->AddAssetUserData(Data);
}

bool UUWTagProfileAssetUserData::Read(const UStaticMesh* Mesh, FUWTagProfile& OutProfile)
{
    if (!Mesh) return false;
    // UStaticMesh::GetAssetUserDataOfClass is non-const in UE 5.7 even though it is logically a read.
    UStaticMesh* MutableMesh = const_cast<UStaticMesh*>(Mesh);
    if (const UAssetUserData* Found = MutableMesh->GetAssetUserDataOfClass(UUWTagProfileAssetUserData::StaticClass()))
    {
        const UUWTagProfileAssetUserData* Typed = Cast<UUWTagProfileAssetUserData>(Found);
        if (Typed)
        {
            OutProfile = Typed->Profile;
            return true;
        }
    }
    return false;
}

void UUWTagProfileAssetUserData::Clear(UStaticMesh* Mesh)
{
    if (!Mesh) return;
    Mesh->RemoveUserDataOfClass(UUWTagProfileAssetUserData::StaticClass());
}
