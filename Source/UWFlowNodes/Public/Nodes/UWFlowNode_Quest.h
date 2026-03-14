// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "Quest/UWQuest.h"
#include "Quest/UWQuestComponent.h"
#include "UWFlowNode_Quest.generated.h"

/**
 * Base class for UW Quest flow nodes.
 */
UCLASS(Abstract)
class UWFLOWNODES_API UUWFlowNode_QuestBase : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_QuestBase();

protected:
	/** Quest to operate on */
	UPROPERTY(EditAnywhere, Category = "UW Quest")
	TSoftObjectPtr<UUWQuest> Quest;

	/** Find quest component on the flow owner actor */
	UUWQuestComponent* FindQuestComponent() const;

	/** Load quest asset */
	UUWQuest* LoadQuest() const;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Accept a quest
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Accept Quest"))
class UWFLOWNODES_API UUWFlowNode_AcceptQuest : public UUWFlowNode_QuestBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_AcceptQuest();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};

/**
 * Complete a quest
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Complete Quest"))
class UWFLOWNODES_API UUWFlowNode_CompleteQuest : public UUWFlowNode_QuestBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_CompleteQuest();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};

/**
 * Fail a quest
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Fail Quest"))
class UWFLOWNODES_API UUWFlowNode_FailQuest : public UUWFlowNode_QuestBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_FailQuest();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};

/**
 * Abandon a quest
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Abandon Quest"))
class UWFLOWNODES_API UUWFlowNode_AbandonQuest : public UUWFlowNode_QuestBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_AbandonQuest();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};

/**
 * Check quest status
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Check Quest Status"))
class UWFLOWNODES_API UUWFlowNode_CheckQuestStatus : public UUWFlowNode_QuestBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_CheckQuestStatus();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};

/**
 * Report objective progress
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Report Objective Progress"))
class UWFLOWNODES_API UUWFlowNode_ReportObjectiveProgress : public UUWFlowNode_QuestBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_ReportObjectiveProgress();

protected:
	/** Objective ID to report progress for */
	UPROPERTY(EditAnywhere, Category = "UW Quest")
	FName ObjectiveID;

	/** Amount of progress to add */
	UPROPERTY(EditAnywhere, Category = "UW Quest", meta = (ClampMin = "1"))
	int32 Amount = 1;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Complete objective directly
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Complete Objective"))
class UWFLOWNODES_API UUWFlowNode_CompleteObjective : public UUWFlowNode_QuestBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_CompleteObjective();

protected:
	/** Objective ID to complete */
	UPROPERTY(EditAnywhere, Category = "UW Quest")
	FName ObjectiveID;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};
