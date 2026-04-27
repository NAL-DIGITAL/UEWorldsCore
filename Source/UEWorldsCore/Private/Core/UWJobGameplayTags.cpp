// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWJobGameplayTags.h"

namespace UWTags
{
	// Events
	UE_DEFINE_GAMEPLAY_TAG(Job_Event_BoardOpened,   "UW.Job.Event.BoardOpened");
	UE_DEFINE_GAMEPLAY_TAG(Job_Event_ShiftStarted,  "UW.Job.Event.ShiftStarted");
	UE_DEFINE_GAMEPLAY_TAG(Job_Event_ShiftComplete, "UW.Job.Event.ShiftComplete");
	UE_DEFINE_GAMEPLAY_TAG(Job_Event_Promoted,      "UW.Job.Event.Promoted");

	// Actions
	UE_DEFINE_GAMEPLAY_TAG(Job_Action_Accept, "UW.Job.Action.Accept");
	UE_DEFINE_GAMEPLAY_TAG(Job_Action_Quit,   "UW.Job.Action.Quit");
	UE_DEFINE_GAMEPLAY_TAG(Job_Action_Switch, "UW.Job.Action.Switch");

	// Stats
	UE_DEFINE_GAMEPLAY_TAG(Job_Stat_HoursWorked,   "UW.Job.Stat.HoursWorked");
	UE_DEFINE_GAMEPLAY_TAG(Job_Stat_TotalEarnings, "UW.Job.Stat.TotalEarnings");
}
