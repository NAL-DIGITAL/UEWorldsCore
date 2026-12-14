// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWSignalDepth.h"

namespace UWSignal
{
	static thread_local int32 GDepthStorage = 0;
	static thread_local TSet<const AActor*> GVisitedSetStorage;
	static thread_local int32 GDispatchCountStorage = 0;

	int32& GetDepth() { return GDepthStorage; }
	TSet<const AActor*>& GetVisitedSet() { return GVisitedSetStorage; }
	int32& GetDispatchCount() { return GDispatchCountStorage; }
}
