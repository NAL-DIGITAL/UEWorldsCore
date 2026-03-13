// Copyright NALWorlds Team. All Rights Reserved.

#include "Interfaces/UWTeamMember.h"

bool IUWTeamMember::IsFriendly_Implementation(const AActor* OtherActor) const
{
	if (const IUWTeamMember* Other = Cast<IUWTeamMember>(OtherActor))
	{
		return Execute_GetTeamId(_getUObject()) == Execute_GetTeamId(OtherActor);
	}
	return false;
}
