// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_InkStory.generated.h"

class UInkpotStory;
class UInkpotStoryAsset;

/**
 * FlowNode that runs an Ink story via Inkpot.
 * Outputs text lines and choices to connected nodes; receives choice selection back.
 * Bridges Ink narrative into UEWorldsCore via FlowGraph.
 *
 * Output pins:
 *   - OnLine: fires when a new text line is available (read CurrentText)
 *   - OnChoices: fires when choices are available (read CurrentChoices)
 *   - OnEnd: fires when the story has no more content
 *
 * Input pins:
 *   - Start: begin/resume the story
 *   - MakeChoice: select a choice (set ChoiceIndex first)
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Ink Story", Keywords = "ink inkpot narrative dialogue"))
class UWFLOWNODES_API UUWFlowNode_InkStory : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_InkStory();

	// UFlowNode interface
	virtual void ExecuteInput(const FName& PinName) override;
	virtual void Cleanup() override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif

	/** Ink story asset to play */
	UPROPERTY(EditAnywhere, Category = "Ink")
	TObjectPtr<UInkpotStoryAsset> StoryAsset;

	/** Current text line (populated before OnLine fires) */
	UPROPERTY(BlueprintReadOnly, Category = "Ink")
	FString CurrentText;

	/** Current tags on the line */
	UPROPERTY(BlueprintReadOnly, Category = "Ink")
	TArray<FString> CurrentTags;

	/** Current choice texts (populated before OnChoices fires) */
	UPROPERTY(BlueprintReadOnly, Category = "Ink")
	TArray<FString> CurrentChoices;

	/** Index of choice to select (set before triggering MakeChoice input) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ink", meta = (ClampMin = "0"))
	int32 ChoiceIndex = 0;

protected:
	/** Active story instance */
	UPROPERTY()
	TObjectPtr<UInkpotStory> ActiveStory;

	/** Continue the story and fire appropriate output */
	void ContinueStory();
};
