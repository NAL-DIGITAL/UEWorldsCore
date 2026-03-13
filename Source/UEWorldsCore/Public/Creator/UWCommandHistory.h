// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWCommandHistory.generated.h"

class UUWCreatorCommand;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWCommandExecutedDelegate, UUWCreatorCommand*, Command);

/**
 * Manages undo/redo stack for creator commands.
 * All world modifications go through ExecuteCommand() to enable undo.
 * Max history depth is configurable to limit memory usage.
 */
UCLASS(BlueprintType)
class UEWORLDSCORE_API UUWCommandHistory : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Commands")
	bool ExecuteCommand(UUWCreatorCommand* Command);

	UFUNCTION(BlueprintCallable, Category = "UW Creator|Commands")
	bool Undo();

	UFUNCTION(BlueprintCallable, Category = "UW Creator|Commands")
	bool Redo();

	UFUNCTION(BlueprintPure, Category = "UW Creator|Commands")
	bool CanUndo() const;

	UFUNCTION(BlueprintPure, Category = "UW Creator|Commands")
	bool CanRedo() const;

	UFUNCTION(BlueprintCallable, Category = "UW Creator|Commands")
	void ClearHistory();

	UFUNCTION(BlueprintPure, Category = "UW Creator|Commands")
	FString GetUndoDescription() const;

	UFUNCTION(BlueprintPure, Category = "UW Creator|Commands")
	FString GetRedoDescription() const;

	UFUNCTION(BlueprintPure, Category = "UW Creator|Commands")
	int32 GetHistoryDepth() const { return UndoStack.Num(); }

	UPROPERTY(BlueprintAssignable, Category = "UW Creator|Events")
	FUWCommandExecutedDelegate OnCommandExecuted;

	UPROPERTY(BlueprintAssignable, Category = "UW Creator|Events")
	FUWCommandExecutedDelegate OnCommandUndone;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Creator|Settings")
	int32 MaxHistoryDepth = 100;

private:
	UPROPERTY()
	TArray<TObjectPtr<UUWCreatorCommand>> UndoStack;

	UPROPERTY()
	TArray<TObjectPtr<UUWCreatorCommand>> RedoStack;
};
