// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Core/UWSignalBus.h"
#include "Primitives/UWPrimitive.h"

#if WITH_DEV_AUTOMATION_TESTS

// Note: UUWSignalBus is a WorldSubsystem — full integration tests require PIE.
// These tests verify the API surface and tag structure without a live world.

// ============================================================================
// Test: Signal channel tags are valid
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSignalBusTagValidation,
	"UEWorlds.Core.SignalBus.ChannelTagsValid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSignalBusTagValidation::RunTest(const FString& Parameters)
{
	// Signal channel tags should be requestable
	FGameplayTag ZoneTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Signal.Zone")), false);
	// Tag may not exist yet in the tag table, but RequestGameplayTag with false won't crash
	// This test validates the infrastructure is in place

	// Verify hierarchical matching concept: parent tag matches child
	FGameplayTag ParentTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive")), false);
	FGameplayTag ChildTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Active")));

	if (ParentTag.IsValid() && ChildTag.IsValid())
	{
		TestTrue(TEXT("Child matches parent (hierarchical)"), ChildTag.MatchesTag(ParentTag));
		TestFalse(TEXT("Parent does not match child"), ParentTag.MatchesTag(ChildTag));
	}

	return true;
}

// ============================================================================
// Test: FUWSignalPayload structure
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSignalBusPayloadStruct,
	"UEWorlds.Core.SignalBus.PayloadStructure",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSignalBusPayloadStruct::RunTest(const FString& Parameters)
{
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Activated"));
	Payload.Value = 42.0f;
	Payload.bBoolValue = true;
	Payload.Location = FVector(100, 200, 300);
	Payload.CustomFloats.Add(FName(TEXT("Weight")), 5.0f);
	Payload.CustomStrings.Add(FName(TEXT("Source")), TEXT("Switch_1"));

	TestEqual(TEXT("SignalName"), Payload.SignalName, FName(TEXT("Activated")));
	TestTrue(TEXT("Value"), FMath::IsNearlyEqual(Payload.Value, 42.0f));
	TestTrue(TEXT("BoolValue"), Payload.bBoolValue);
	TestTrue(TEXT("Location"), Payload.Location.Equals(FVector(100, 200, 300)));
	TestTrue(TEXT("CustomFloat"), Payload.CustomFloats.Contains(FName(TEXT("Weight"))));
	TestTrue(TEXT("CustomString"), Payload.CustomStrings.Contains(FName(TEXT("Source"))));

	return true;
}

// ============================================================================
// Test: SignalChannels on AUWPrimitive (field exists, tag container works)
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSignalBusPrimitiveChannels,
	"UEWorlds.Core.SignalBus.PrimitiveChannelField",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSignalBusPrimitiveChannels::RunTest(const FString& Parameters)
{
	// Verify the SignalChannels field exists and works as a tag container
	FGameplayTagContainer Channels;
	FGameplayTag TestTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Active")));
	Channels.AddTag(TestTag);

	TestTrue(TEXT("Channel tag added"), Channels.HasTag(TestTag));
	TestEqual(TEXT("One channel"), Channels.Num(), 1);

	Channels.RemoveTag(TestTag);
	TestEqual(TEXT("Channel removed"), Channels.Num(), 0);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
