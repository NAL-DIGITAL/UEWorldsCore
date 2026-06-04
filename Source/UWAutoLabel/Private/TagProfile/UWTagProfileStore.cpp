// Copyright NALWorlds Team. All Rights Reserved.

#include "TagProfile/UWTagProfileStore.h"
#include "Engine/StaticMesh.h"
#include "UWAutoLabelSettings.h"

bool UUWTagProfileStore::Get(const FString& AssetPath, FUWTagProfile& OutProfile)
{
    FScopeLock ScopeLock(&Lock);
    if (const FUWTagProfile* Found = InMemory.Find(AssetPath))
    {
        OutProfile = *Found;
        return true;
    }
    return false;
}

bool UUWTagProfileStore::GetForMesh(UStaticMesh* Mesh, FUWTagProfile& OutProfile)
{
    if (!Mesh) return false;
    if (Get(Mesh->GetPathName(), OutProfile))
    {
        return true;
    }
    if (UUWTagProfileAssetUserData::Read(Mesh, OutProfile))
    {
        Put(Mesh->GetPathName(), OutProfile);
        return true;
    }
    return false;
}

void UUWTagProfileStore::Put(const FString& AssetPath, const FUWTagProfile& Profile)
{
    FScopeLock ScopeLock(&Lock);
    InMemory.Add(AssetPath, Profile);
}

void UUWTagProfileStore::PutForMesh(UStaticMesh* Mesh, const FUWTagProfile& Profile)
{
    if (!Mesh) return;
    Put(Mesh->GetPathName(), Profile);
    UUWTagProfileAssetUserData::Write(Mesh, Profile);
}

void UUWTagProfileStore::Clear(const FString& AssetPath)
{
    FScopeLock ScopeLock(&Lock);
    InMemory.Remove(AssetPath);
}

void UUWTagProfileStore::ClearAll()
{
    FScopeLock ScopeLock(&Lock);
    InMemory.Empty();
}

bool UUWTagProfileStore::TryShareCacheLookup(const FString& Hash, FUWTagProfile& Out)
{
    const UUWAutoLabelSettings* S = GetDefault<UUWAutoLabelSettings>();
    if (!S || !S->bEnableShareCache) return false;
    if (MockShareCacheTransport.IsBound())
    {
        bool bFound = false;
        MockShareCacheTransport.Execute(Hash, Out, bFound);
        return bFound;
    }
    // Real HTTP path: out of scope for this task; mock is the contract.
    return false;
}

void UUWTagProfileStore::PushShareCache(const FUWTagProfile& /*Profile*/)
{
    // No-op in mock build. Real PUT body comes in a follow-up task.
}
