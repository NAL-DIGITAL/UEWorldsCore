// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWSignalDepth.h"

namespace UWSignal
{
	static thread_local int32 GDepthStorage = 0;
	static thread_local TSet<const AActor*> GVisitedSetStorage;

	int32& GetDepth() { return GDepthStorage; }
	TSet<const AActor*>& GetVisitedSet() { return GVisitedSetStorage; }
}
