// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Primitives/UWPrimitive.h"
#include "Character/UWCharacterTypes.h"
#include "Creator/UWWorldSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UWTest
{
	/** Create a minimal signal payload for testing */
	inline FUWSignalPayload MakePayload(FName Name = NAME_None, float Value = 0.f, bool bBool = false)
	{
		FUWSignalPayload Payload;
		Payload.SignalName = Name;
		Payload.Value = Value;
		Payload.bBoolValue = bBool;
		return Payload;
	}

	/** Create a modifier for testing */
	inline FUWActiveModifier MakeModifier(
		FName ID, FName Metric, EUWModifierOp Op, float Value,
		int32 Priority = 0, int32 MaxStack = 0)
	{
		FUWActiveModifier Mod;
		Mod.ModifierID = ID;
		Mod.AffectedMetric = Metric;
		Mod.Operation = Op;
		Mod.ModifierValue = Value;
		Mod.Priority = Priority;
		Mod.MaxStackCount = MaxStack;
		return Mod;
	}

	/** Create a minimal metric for testing */
	inline FUWCharacterMetric MakeMetric(FName Name, float Current = 100.f, float Max = 100.f, float Min = 0.f)
	{
		FUWCharacterMetric Metric;
		Metric.MetricName = Name;
		Metric.CurrentValue = Current;
		Metric.MaxValue = Max;
		Metric.MinValue = Min;
		return Metric;
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
