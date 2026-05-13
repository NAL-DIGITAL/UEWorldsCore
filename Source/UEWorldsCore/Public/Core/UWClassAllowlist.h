// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/UWScriptableTarget.h"

/**
 * Centralised allowlist for class paths reachable from scripted code (Lua / HTTP).
 *
 * The previous policy was a denylist of dangerous class-name prefixes, which is
 * fundamentally unsafe — a third-party plugin or asset pack can introduce a class
 * that bypasses the filter. This namespace inverts the model: only classes that
 * explicitly opt in via IUWScriptableTarget, or live in a narrowly-defined set
 * of modules we own, are permitted.
 */
namespace UWClassAllowlist
{
	/** Module-path prefixes whose classes are unconditionally script-spawnable. */
	inline const TCHAR* const AllowedSpawnPrefixes[] = {
		TEXT("/Script/UWObjects."),
		TEXT("/Script/UEWorldsCore.UW"),
	};

	/** Module-path prefixes whose classes are allowed as a Game Mode override. */
	inline const TCHAR* const AllowedGameModePrefixes[] = {
		TEXT("/Script/UWGameplay.UW"),
		TEXT("/Script/UEWorldsCore.UW"),
	};

	/** Returns true when the given class path starts with any allow-prefix. */
	inline bool MatchesPrefix(const FString& ClassPath, const TCHAR* const* Prefixes, int32 Count)
	{
		for (int32 i = 0; i < Count; ++i)
		{
			if (ClassPath.StartsWith(Prefixes[i]))
			{
				return true;
			}
		}
		return false;
	}

	/** Returns true if the class path is allowed to be spawned by scripts.
	 *  Allowed when the path is in the allowlist or the resolved class implements
	 *  the IUWScriptableTarget marker interface AND derives from AActor. */
	inline bool IsSpawnAllowed(const FString& ClassPath, UClass* ResolvedClass)
	{
		if (MatchesPrefix(ClassPath, AllowedSpawnPrefixes, UE_ARRAY_COUNT(AllowedSpawnPrefixes)))
		{
			return true;
		}
		if (ResolvedClass && ResolvedClass->IsChildOf(AActor::StaticClass())
			&& ResolvedClass->ImplementsInterface(UUWScriptableTarget::StaticClass()))
		{
			return true;
		}
		return false;
	}

	/** Returns true if the class path is allowed as a game-mode override. */
	inline bool IsGameModeAllowed(const FString& ClassPath)
	{
		return MatchesPrefix(ClassPath, AllowedGameModePrefixes, UE_ARRAY_COUNT(AllowedGameModePrefixes));
	}
}
