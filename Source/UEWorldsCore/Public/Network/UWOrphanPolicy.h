// UWOrphanPolicy.h
#pragma once

#include "CoreMinimal.h"
#include "UWOrphanPolicy.generated.h"

/** What happens to an actor when its authority owner disconnects (Shared mode only) */
UENUM(BlueprintType)
enum class EUWOrphanPolicy : uint8
{
	/** Actor persists — authority migrates to current host */
	KeepAndMigrate	UMETA(DisplayName = "Keep & Migrate to Host"),

	/** Actor is destroyed when authority owner leaves */
	Destroy			UMETA(DisplayName = "Destroy on Owner Leave")
};
