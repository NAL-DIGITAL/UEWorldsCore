// Copyright NALWorlds Team. All Rights Reserved.

#include "UWConditionDef.h"

int32 UUWConditionDef::GetStageIndexForSeverity(float Severity) const
{
	int32 Best = INDEX_NONE;
	float BestMin = -FLT_MAX;

	for (int32 i = 0; i < Stages.Num(); ++i)
	{
		const FUWConditionStage& Stage = Stages[i];
		if (Severity >= Stage.MinSeverity && Stage.MinSeverity >= BestMin)
		{
			Best = i;
			BestMin = Stage.MinSeverity;
		}
	}

	return Best;
}
