// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/UWDialogueWidget.h"
#include "UWDialogueWidgetTestDoubles.generated.h"

/**
 * A concrete UUWDialogueWidget that records what it was told to draw.
 *
 * The real widget is Abstract and leaves all drawing to Blueprint, so its four
 * BlueprintNativeEvents ARE its output - what a UI would have painted. Recording them is
 * how a test checks the widget said the right things in the right order without a Slate
 * tree, a viewport or a player.
 */
UCLASS()
class UUWDialogueWidgetProbe : public UUWDialogueWidget
{
	GENERATED_BODY()

public:
	/** "opened", "line:<NodeID>", "closed", "stale:<index>" - in arrival order. */
	UPROPERTY()
	TArray<FString> Events;

	/** The responses handed over by the most recent OnLineChanged. */
	UPROPERTY()
	TArray<FUWDialogueResponse> LastDrawnResponses;

	int32 Count(const FString& Prefix) const
	{
		int32 Total = 0;
		for (const FString& Entry : Events)
		{
			Total += Entry.StartsWith(Prefix) ? 1 : 0;
		}
		return Total;
	}

	virtual void OnDialogueOpened_Implementation(UUWDialogueTree* Tree) override
	{
		Events.Add(TEXT("opened"));
	}

	virtual void OnLineChanged_Implementation(const FUWDialogueNode& Node,
		const TArray<FUWDialogueResponse>& Responses) override
	{
		Events.Add(FString::Printf(TEXT("line:%s"), *Node.NodeID.ToString()));
		LastDrawnResponses = Responses;
	}

	virtual void OnDialogueClosed_Implementation() override
	{
		Events.Add(TEXT("closed"));
	}

	virtual void OnStaleResponseRejected_Implementation(int32 Index) override
	{
		Events.Add(FString::Printf(TEXT("stale:%d"), Index));
	}
};

/** Concrete response entry, so SetResponse and its Blueprint event can be exercised. */
UCLASS()
class UUWDialogueResponseWidgetProbe : public UUWDialogueResponseWidget
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 SetCount = 0;

	virtual void OnResponseSet_Implementation(const FUWDialogueResponse& InResponse, int32 InIndex) override
	{
		++SetCount;
	}
};
