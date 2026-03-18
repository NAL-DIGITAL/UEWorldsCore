// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWSocialTags — Tags for social interactions, emotes, group types, and communication.
 * Used by chat, group, emote, moderation, and trust systems.
 */
namespace UWTags
{
	// ========== Emote Categories ==========
	extern UWSOCIAL_API FNativeGameplayTag Emote_Greeting;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Farewell;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Dance;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Laugh;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Cheer;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Angry;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Sad;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Surprised;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Sit;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Point;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Wave;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Bow;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Clap;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Taunt;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Flex;
	extern UWSOCIAL_API FNativeGameplayTag Emote_Shrug;

	// ========== Social Relationship ==========
	extern UWSOCIAL_API FNativeGameplayTag Relationship_Friend;
	extern UWSOCIAL_API FNativeGameplayTag Relationship_BestFriend;
	extern UWSOCIAL_API FNativeGameplayTag Relationship_Rival;
	extern UWSOCIAL_API FNativeGameplayTag Relationship_Enemy;
	extern UWSOCIAL_API FNativeGameplayTag Relationship_Mentor;
	extern UWSOCIAL_API FNativeGameplayTag Relationship_Apprentice;
	extern UWSOCIAL_API FNativeGameplayTag Relationship_Ally;
	extern UWSOCIAL_API FNativeGameplayTag Relationship_Neutral;
	extern UWSOCIAL_API FNativeGameplayTag Relationship_Blocked;

	// ========== Group Types ==========
	extern UWSOCIAL_API FNativeGameplayTag Group_Party;
	extern UWSOCIAL_API FNativeGameplayTag Group_Guild;
	extern UWSOCIAL_API FNativeGameplayTag Group_Clan;
	extern UWSOCIAL_API FNativeGameplayTag Group_Squad;
	extern UWSOCIAL_API FNativeGameplayTag Group_Raid;
	extern UWSOCIAL_API FNativeGameplayTag Group_Custom;

	// ========== Chat Channels ==========
	extern UWSOCIAL_API FNativeGameplayTag Chat_World;
	extern UWSOCIAL_API FNativeGameplayTag Chat_Team;
	extern UWSOCIAL_API FNativeGameplayTag Chat_Guild;
	extern UWSOCIAL_API FNativeGameplayTag Chat_Party;
	extern UWSOCIAL_API FNativeGameplayTag Chat_Whisper;
	extern UWSOCIAL_API FNativeGameplayTag Chat_System;
	extern UWSOCIAL_API FNativeGameplayTag Chat_Trade;
	extern UWSOCIAL_API FNativeGameplayTag Chat_LFG;

	// ========== Trust Levels ==========
	extern UWSOCIAL_API FNativeGameplayTag Trust_Hostile;
	extern UWSOCIAL_API FNativeGameplayTag Trust_Suspicious;
	extern UWSOCIAL_API FNativeGameplayTag Trust_Neutral;
	extern UWSOCIAL_API FNativeGameplayTag Trust_Friendly;
	extern UWSOCIAL_API FNativeGameplayTag Trust_Trusted;
	extern UWSOCIAL_API FNativeGameplayTag Trust_Companion;

	// ========== Moderation Actions ==========
	extern UWSOCIAL_API FNativeGameplayTag Moderation_Warn;
	extern UWSOCIAL_API FNativeGameplayTag Moderation_Mute;
	extern UWSOCIAL_API FNativeGameplayTag Moderation_Kick;
	extern UWSOCIAL_API FNativeGameplayTag Moderation_Ban;
	extern UWSOCIAL_API FNativeGameplayTag Moderation_Report;
}
