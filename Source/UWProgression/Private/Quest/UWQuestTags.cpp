// Copyright NALWorlds Team. All Rights Reserved.

#include "Quest/UWQuestTags.h"

namespace UWTags
{
	// Quest Types
	UE_DEFINE_GAMEPLAY_TAG(Quest_Main, "UW.Quest.Main");
	UE_DEFINE_GAMEPLAY_TAG(Quest_Side, "UW.Quest.Side");
	UE_DEFINE_GAMEPLAY_TAG(Quest_Daily, "UW.Quest.Daily");
	UE_DEFINE_GAMEPLAY_TAG(Quest_Weekly, "UW.Quest.Weekly");
	UE_DEFINE_GAMEPLAY_TAG(Quest_Bounty, "UW.Quest.Bounty");
	UE_DEFINE_GAMEPLAY_TAG(Quest_Tutorial, "UW.Quest.Tutorial");
	UE_DEFINE_GAMEPLAY_TAG(Quest_Challenge, "UW.Quest.Challenge");
	UE_DEFINE_GAMEPLAY_TAG(Quest_Faction, "UW.Quest.Faction");
	UE_DEFINE_GAMEPLAY_TAG(Quest_Event, "UW.Quest.Event");
	UE_DEFINE_GAMEPLAY_TAG(Quest_Dynamic, "UW.Quest.Dynamic");
	UE_DEFINE_GAMEPLAY_TAG(Quest_Hidden, "UW.Quest.Hidden");

	// Objective Types
	UE_DEFINE_GAMEPLAY_TAG(Objective_Kill, "UW.Objective.Kill");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Collect, "UW.Objective.Collect");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Deliver, "UW.Objective.Deliver");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Escort, "UW.Objective.Escort");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Defend, "UW.Objective.Defend");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Explore, "UW.Objective.Explore");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Talk, "UW.Objective.Talk");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Craft, "UW.Objective.Craft");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Build, "UW.Objective.Build");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Reach, "UW.Objective.Reach");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Survive, "UW.Objective.Survive");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Puzzle, "UW.Objective.Puzzle");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Race, "UW.Objective.Race");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Photograph, "UW.Objective.Photograph");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Harvest, "UW.Objective.Harvest");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Trade, "UW.Objective.Trade");
	UE_DEFINE_GAMEPLAY_TAG(Objective_Custom, "UW.Objective.Custom");

	// Reward Types
	UE_DEFINE_GAMEPLAY_TAG(Reward_XP, "UW.Reward.XP");
	UE_DEFINE_GAMEPLAY_TAG(Reward_Gold, "UW.Reward.Gold");
	UE_DEFINE_GAMEPLAY_TAG(Reward_Item, "UW.Reward.Item");
	UE_DEFINE_GAMEPLAY_TAG(Reward_Reputation, "UW.Reward.Reputation");
	UE_DEFINE_GAMEPLAY_TAG(Reward_Ability, "UW.Reward.Ability");
	UE_DEFINE_GAMEPLAY_TAG(Reward_Cosmetic, "UW.Reward.Cosmetic");
	UE_DEFINE_GAMEPLAY_TAG(Reward_Title, "UW.Reward.Title");
	UE_DEFINE_GAMEPLAY_TAG(Reward_Blueprint, "UW.Reward.Blueprint");
	UE_DEFINE_GAMEPLAY_TAG(Reward_Currency, "UW.Reward.Currency");

	// Quest State
	UE_DEFINE_GAMEPLAY_TAG(QuestState_Available, "UW.QuestState.Available");
	UE_DEFINE_GAMEPLAY_TAG(QuestState_Active, "UW.QuestState.Active");
	UE_DEFINE_GAMEPLAY_TAG(QuestState_Completed, "UW.QuestState.Completed");
	UE_DEFINE_GAMEPLAY_TAG(QuestState_Failed, "UW.QuestState.Failed");
	UE_DEFINE_GAMEPLAY_TAG(QuestState_Abandoned, "UW.QuestState.Abandoned");
	UE_DEFINE_GAMEPLAY_TAG(QuestState_Locked, "UW.QuestState.Locked");

	// Quest Difficulty
	UE_DEFINE_GAMEPLAY_TAG(QuestDifficulty_Trivial, "UW.QuestDifficulty.Trivial");
	UE_DEFINE_GAMEPLAY_TAG(QuestDifficulty_Easy, "UW.QuestDifficulty.Easy");
	UE_DEFINE_GAMEPLAY_TAG(QuestDifficulty_Normal, "UW.QuestDifficulty.Normal");
	UE_DEFINE_GAMEPLAY_TAG(QuestDifficulty_Hard, "UW.QuestDifficulty.Hard");
	UE_DEFINE_GAMEPLAY_TAG(QuestDifficulty_Elite, "UW.QuestDifficulty.Elite");
	UE_DEFINE_GAMEPLAY_TAG(QuestDifficulty_Legendary, "UW.QuestDifficulty.Legendary");
}
