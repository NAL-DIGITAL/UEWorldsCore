// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/EngineSubsystem.h"
#include "TagProfile/UWTagProfile.h"
#include "TagProfile/UWTagProfileAssetUserData.h"
#include "UWTagProfileStore.generated.h"

class UStaticMesh;

DECLARE_DELEGATE_ThreeParams(FUWShareCacheTransport,
    const FString& /*Hash*/, FUWTagProfile& /*Out*/, bool& /*bFound*/);

UCLASS()
class UWAUTOLABEL_API UUWTagProfileStore : public UEngineSubsystem
{
    GENERATED_BODY()

public:
    /** In-memory + AssetUserData lookup by asset path. */
    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    bool Get(const FString& AssetPath, FUWTagProfile& OutProfile);

    /** Convenience: lookup by mesh, falls back to AssetUserData. */
    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    bool GetForMesh(UStaticMesh* Mesh, FUWTagProfile& OutProfile);

    /** Insert / replace by asset path (in-memory only). */
    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    void Put(const FString& AssetPath, const FUWTagProfile& Profile);

    /** Persist to AssetUserData on the given mesh, plus in-memory cache. */
    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    void PutForMesh(UStaticMesh* Mesh, const FUWTagProfile& Profile);

    /** Remove from in-memory cache (does not touch AssetUserData). */
    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    void Clear(const FString& AssetPath);

    /** Invalidate everything (for SchemaVersion bumps). */
    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    void ClearAll();

    /** Try to fetch a cached profile from worlds-service. Mock-injectable for tests.
     *  Returns true if share-cache is enabled AND a profile was found. */
    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    bool TryShareCacheLookup(const FString& ContentHash, FUWTagProfile& OutProfile);

    /** Push a profile to the share-cache (no-op in mock build for now). */
    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    void PushShareCache(const FUWTagProfile& Profile);

    void SetMockShareCacheTransportForTests(const FUWShareCacheTransport& Mock)
    { MockShareCacheTransport = Mock; }

    void ClearMockShareCacheTransportForTests()
    { MockShareCacheTransport.Unbind(); }

private:
    TMap<FString, FUWTagProfile> InMemory;
    FCriticalSection Lock;

    FUWShareCacheTransport MockShareCacheTransport;
};
