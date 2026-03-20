// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "UWAction.generated.h"

/**
 * Base class for composable actions.
 * Executed against an actor context (the "instigator" or "subject").
 * Subclasses override Execute_Implementation with their logic.
 */
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, BlueprintType, Blueprintable)
class UEWORLDSCORE_API UUWAction : public UObject
{
	GENERATED_BODY()

public:
	/** Execute this action with the given context actor. */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "UW Actions")
	void Execute(AActor* Context);
	virtual void Execute_Implementation(AActor* Context) {}

	/** Human-readable description for editor/debugging. */
	UFUNCTION(BlueprintCallable, Category = "UW Actions")
	virtual FString GetDescription() const { return TEXT("Unknown Action"); }
};
