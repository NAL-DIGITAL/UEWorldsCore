// Copyright NALWorlds Team. All Rights Reserved.

#include "Dialogue/UWDialogueTags.h"

namespace UWTags
{
	// Speaker Types
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Speaker_NPC, "UW.Dialogue.Speaker.NPC");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Speaker_Player, "UW.Dialogue.Speaker.Player");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Speaker_Narrator, "UW.Dialogue.Speaker.Narrator");

	// Condition Categories
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Condition_QuestActive, "UW.Dialogue.Condition.QuestActive");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Condition_QuestCompleted, "UW.Dialogue.Condition.QuestCompleted");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Condition_QuestFailed, "UW.Dialogue.Condition.QuestFailed");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Condition_HasItem, "UW.Dialogue.Condition.HasItem");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Condition_OpinionHigh, "UW.Dialogue.Condition.OpinionHigh");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Condition_OpinionLow, "UW.Dialogue.Condition.OpinionLow");

	// Effect Categories
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Effect_GrantItem, "UW.Dialogue.Effect.GrantItem");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Effect_RemoveItem, "UW.Dialogue.Effect.RemoveItem");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Effect_StartQuest, "UW.Dialogue.Effect.StartQuest");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Effect_CompleteQuest, "UW.Dialogue.Effect.CompleteQuest");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Effect_ChangeOpinion, "UW.Dialogue.Effect.ChangeOpinion");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Effect_BroadcastSignal, "UW.Dialogue.Effect.BroadcastSignal");

	// Dialogue State
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_State_InConversation, "UW.Dialogue.State.InConversation");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_State_WaitingForResponse, "UW.Dialogue.State.WaitingForResponse");

	// Gesture/Animation hints
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Gesture_Greet, "UW.Dialogue.Gesture.Greet");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Gesture_Nod, "UW.Dialogue.Gesture.Nod");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Gesture_Shake, "UW.Dialogue.Gesture.Shake");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Gesture_Point, "UW.Dialogue.Gesture.Point");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Gesture_Shrug, "UW.Dialogue.Gesture.Shrug");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Gesture_Angry, "UW.Dialogue.Gesture.Angry");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Gesture_Sad, "UW.Dialogue.Gesture.Sad");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Gesture_Happy, "UW.Dialogue.Gesture.Happy");
	UE_DEFINE_GAMEPLAY_TAG(Dialogue_Gesture_Think, "UW.Dialogue.Gesture.Think");
}
