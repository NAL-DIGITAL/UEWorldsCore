// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "UWGameInstance.generated.h"

class UUWSubsystem;

/**
 * Base game instance for UW projects.
 */
UCLASS(Config = Game)
class UWCOMMONUI_API UUWGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	UUWGameInstance(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	// UGameInstance interface
	virtual void Init() override;
	virtual void Shutdown() override;

	// Get UW Subsystem
	UFUNCTION(BlueprintCallable, Category = "UW")
	UUWSubsystem* GetUWSubsystem() const;

	// Called when a new game world is loaded
	UFUNCTION(BlueprintNativeEvent, Category = "UW")
	void OnWorldLoaded(UWorld* World);

	// Called when world is being torn down
	UFUNCTION(BlueprintNativeEvent, Category = "UW")
	void OnWorldUnloaded(UWorld* World);

protected:
	// World lifecycle handling
	void OnWorldBeginPlay(UWorld* World);
	void OnWorldBeginTearDown(UWorld* World);
};
