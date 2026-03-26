// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * Shared signal cycle-detection state.
 *
 * Both UWPrimitive::SendSignal (direct wiring) and UUWSignalBus::Broadcast
 * (tag-channel routing) share the same depth counter and visited set so that
 * mixed chains (direct → bus → direct) cannot create infinite loops.
 *
 * Declared thread_local for safety if signals ever fire from non-game threads
 * (e.g. MassEntity processors, async tasks). Defined once in UWSignalDepth.cpp.
 */
namespace UWSignal
{
	/** Max recursion depth before breaking a signal loop. */
	inline constexpr int32 MaxDepth = 64;

	/** Current recursion depth across SendSignal + Bus::Broadcast calls. */
	extern UEWORLDSCORE_API thread_local int32 GDepth;

	/** Set of primitives already visited in the current signal chain.
	 *  Prevents the same actor from processing a signal more than once per chain. */
	extern UEWORLDSCORE_API thread_local TSet<const AActor*> GVisitedSet;
}
