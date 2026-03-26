// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWSignalDepth.h"

namespace UWSignal
{
	thread_local int32 GDepth = 0;
	thread_local TSet<const AActor*> GVisitedSet;
}
