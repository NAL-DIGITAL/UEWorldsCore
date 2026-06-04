// Copyright NALWorlds Team. All Rights Reserved.
#include "Capture/UWCaptureCache.h"

void FUWCaptureCache::Put(const FString& K, TArray<FUWCachedView>&& V) { Map.Add(K, MoveTemp(V)); }
const TArray<FUWCachedView>* FUWCaptureCache::Get(const FString& K) const { return Map.Find(K); }
void FUWCaptureCache::Clear() { Map.Empty(); }
