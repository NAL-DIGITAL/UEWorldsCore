// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * Centralized dialogue gameplay tag declarations for the UWSocial module.
 *
 * All dialogue-related tags are declared here as extern FNativeGameplayTag and defined
 * in UWDialogueTags.cpp using UE_DEFINE_GAMEPLAY_TAG.
 *
 * Usage: #include "Dialogue/UWDialogueTags.h" then use UWTags::Dialogue_Speaker_NPC etc.
 */
namespace UWTags
{
	// ===== Speaker Types =====
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Speaker_NPC;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Speaker_Player;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Speaker_Narrator;

	// ===== Condition Categories =====
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Condition_QuestActive;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Condition_QuestCompleted;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Condition_QuestFailed;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Condition_HasItem;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Condition_OpinionHigh;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Condition_OpinionLow;

	// ===== Effect Categories =====
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Effect_GrantItem;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Effect_RemoveItem;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Effect_StartQuest;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Effect_CompleteQuest;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Effect_ChangeOpinion;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Effect_BroadcastSignal;

	// ===== Dialogue State =====
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_State_InConversation;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_State_WaitingForResponse;

	// ===== Gesture/Animation hints =====
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Gesture_Greet;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Gesture_Nod;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Gesture_Shake;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Gesture_Point;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Gesture_Shrug;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Gesture_Angry;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Gesture_Sad;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Gesture_Happy;
	extern UWSOCIAL_API FNativeGameplayTag Dialogue_Gesture_Think;
}
