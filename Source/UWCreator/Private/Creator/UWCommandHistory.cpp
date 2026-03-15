// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWCommandHistory.h"
#include "Creator/UWCreatorCommands.h"

bool UUWCommandHistory::ExecuteCommand(UUWCreatorCommand* Command)
{
	if (!Command)
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	if (!Command->Execute(World))
	{
		return false;
	}

	Command->ExecutedAt = FDateTime::UtcNow();
	UndoStack.Push(Command);

	// Clear redo stack — new action invalidates the redo branch
	RedoStack.Empty();

	// Trim to max history depth, removing oldest entries
	while (UndoStack.Num() > MaxHistoryDepth && MaxHistoryDepth > 0)
	{
		UndoStack.RemoveAt(0);
	}

	OnCommandExecuted.Broadcast(Command);
	return true;
}

bool UUWCommandHistory::Undo()
{
	if (!CanUndo())
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	UUWCreatorCommand* Command = UndoStack.Pop();
	if (!Command->Undo(World))
	{
		// Failed to undo — put it back
		UndoStack.Push(Command);
		return false;
	}

	RedoStack.Push(Command);
	OnCommandUndone.Broadcast(Command);
	return true;
}

bool UUWCommandHistory::Redo()
{
	if (!CanRedo())
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	UUWCreatorCommand* Command = RedoStack.Pop();
	if (!Command->Execute(World))
	{
		// Failed to redo — put it back
		RedoStack.Push(Command);
		return false;
	}

	Command->ExecutedAt = FDateTime::UtcNow();
	UndoStack.Push(Command);
	OnCommandExecuted.Broadcast(Command);
	return true;
}

bool UUWCommandHistory::CanUndo() const
{
	return UndoStack.Num() > 0;
}

bool UUWCommandHistory::CanRedo() const
{
	return RedoStack.Num() > 0;
}

void UUWCommandHistory::ClearHistory()
{
	UndoStack.Empty();
	RedoStack.Empty();
}

FString UUWCommandHistory::GetUndoDescription() const
{
	if (UndoStack.Num() == 0)
	{
		return FString();
	}
	return UndoStack.Last()->GetDescription();
}

FString UUWCommandHistory::GetRedoDescription() const
{
	if (RedoStack.Num() == 0)
	{
		return FString();
	}
	return RedoStack.Last()->GetDescription();
}
