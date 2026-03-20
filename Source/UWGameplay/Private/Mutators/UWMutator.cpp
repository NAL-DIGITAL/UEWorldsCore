// Copyright NALWorlds Team. All Rights Reserved.

#include "Mutators/UWMutator.h"

bool UUWMutator::IsCompatibleWith(const UUWMutator* Other) const
{
	if (!Other)
	{
		return true;
	}

	// Check both directions: A incompatible with B, or B incompatible with A
	if (IncompatibleWith.HasTag(Other->MutatorTag))
	{
		return false;
	}
	if (Other->IncompatibleWith.HasTag(MutatorTag))
	{
		return false;
	}
	return true;
}
