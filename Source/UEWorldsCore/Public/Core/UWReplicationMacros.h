// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "Net/UnrealNetwork.h"
#include "Net/Core/PushModel/PushModel.h"

/**
 * Set a replicated property and mark it dirty for push-model replication.
 * Only marks dirty if the value actually changed.
 *
 * Usage: UW_SET_REPLICATED(AUWPrimitive, this, CurrentState, NewState);
 *
 * @param ClassName  The UE class name (e.g. AUWPrimitive)
 * @param Object     Pointer to the object instance (typically 'this')
 * @param Property   The property name (must match UPROPERTY name exactly)
 * @param NewValue   The new value to assign
 */
#define UW_SET_REPLICATED(ClassName, Object, Property, NewValue) \
	do { \
		if ((Object)->Property != (NewValue)) { \
			(Object)->Property = (NewValue); \
			MARK_PROPERTY_DIRTY_FROM_NAME(ClassName, Property, Object); \
		} \
	} while(0)
