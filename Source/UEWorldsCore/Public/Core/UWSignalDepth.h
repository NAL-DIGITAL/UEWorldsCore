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

	/** Max total signal deliveries across a single top-level signal chain.
	 *  Closes exponential DAG fan-out amplification (e.g. depth 10 × fan-out 4). */
	inline constexpr int32 MaxDispatchesPerChain = 1000;

	/** Current recursion depth across SendSignal + Bus::Broadcast calls. */
	/** Accessed via UWSignal::GetDepth() / UWSignal::GetVisitedSet() in UWSignalDepth.cpp */
	UEWORLDSCORE_API int32& GetDepth();
	UEWORLDSCORE_API TSet<const AActor*>& GetVisitedSet();
	UEWORLDSCORE_API int32& GetDispatchCount();

	/**
	 * RAII guard that increments depth on construction and decrements on destruction.
	 * Clears the visited set and total dispatch budget when the outermost frame unwinds (depth returns to 0).
	 * Exception-safe: even if ReceiveSignal crashes, depth is always restored.
	 */
	struct FDepthGuard
	{
		bool bIsOutermost;

		FDepthGuard()
		{
			bIsOutermost = (GetDepth() == 0);
			if (bIsOutermost)
			{
				GetDispatchCount() = 0;
			}
			GetDepth()++;
		}

		~FDepthGuard()
		{
			GetDepth()--;
			if (bIsOutermost && GetDepth() == 0)
			{
				GetVisitedSet().Reset();
				GetDispatchCount() = 0;
			}
		}

		FDepthGuard(const FDepthGuard&) = delete;
		FDepthGuard& operator=(const FDepthGuard&) = delete;
	};
}
