// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/LocalPlayer.h"
#include "UWLocalPlayer.generated.h"

class AUWPlayerController;
class AUWCharacter;

/**
 * Base local player for UW projects.
 */
UCLASS(Config = Game)
class UWCOMMONUI_API UUWLocalPlayer : public ULocalPlayer
{
	GENERATED_BODY()

public:
	UUWLocalPlayer();

	// Get UW player controller
	UFUNCTION(BlueprintCallable, Category = "UW")
	AUWPlayerController* GetUWPlayerController() const;

	// Get currently controlled UW character
	UFUNCTION(BlueprintCallable, Category = "UW")
	AUWCharacter* GetUWCharacter() const;
};
