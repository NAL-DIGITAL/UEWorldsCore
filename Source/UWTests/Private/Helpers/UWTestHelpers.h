// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Primitives/UWPrimitive.h"
#include "Character/UWCharacterTypes.h"
#include "Creator/UWWorldSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UWTest
{
	/**
	 * Create a transient UGameInstance suitable as an outer for UGameInstanceSubsystem
	 * NewObject calls in automation tests.
	 *
	 * UGameInstanceSubsystem declares ClassWithin=UGameInstance, so NewObject<T> must
	 * receive a UGameInstance (or subclass) as its outer — passing GetTransientPackage()
	 * violates the assertion and crashes in -game strict mode.
	 *
	 * Usage:
	 *   UGameInstance* GI = UWTest::NewTestGameInstance();
	 *   UUWMarketplaceSubsystem* Sub = NewObject<UUWMarketplaceSubsystem>(GI);
	 *
	 * The returned instance is owned by GEngine (or GetTransientPackage() as fallback)
	 * and lives until the next GC cycle; tests do not need to destroy it.
	 *
	 * For UWorldSubsystem (ClassWithin=World), use NewObject<T>(SomeUWorld*) instead.
	 */
	inline UGameInstance* NewTestGameInstance()
	{
		UObject* Outer = GEngine ? static_cast<UObject*>(GEngine) : GetTransientPackage();
		UGameInstance* GI = NewObject<UGameInstance>(Outer);
		// Do NOT call GI->Init() — it tries to create a LocalPlayer and a full engine
		// world context, which is not available in headless automation tests.
		// The subsystem ctors we test do not call GetGameInstance()->GetWorld() at
		// construction time; they are invoked after Initialize() which we skip.
		return GI;
	}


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
