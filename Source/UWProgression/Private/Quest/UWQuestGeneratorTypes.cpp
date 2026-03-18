// Copyright NALWorlds Team. All Rights Reserved.

#include "Quest/UWQuestGeneratorTypes.h"
#include "Quest/UWQuestTags.h"

bool FUWGeneratedQuest::IsActive() const
{
	return CurrentState == UWTags::QuestState_Active;
}

bool FUWGeneratedQuest::IsAvailable() const
{
	return CurrentState == UWTags::QuestState_Available;
}

bool FUWGeneratedQuest::IsCompleted() const
{
	return CurrentState == UWTags::QuestState_Completed;
}

bool FUWGeneratedQuest::IsFailed() const
{
	return CurrentState == UWTags::QuestState_Failed;
}
