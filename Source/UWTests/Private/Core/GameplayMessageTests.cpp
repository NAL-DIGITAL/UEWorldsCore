// Copyright NALWorlds Team. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "Core/UWMessageTags.h"

// ---------------------------------------------------------------------------
// UUWGameplayMessageSubsystem CDO & Instantiation
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGameplayMessageSubsystemCDOTest,
	"UEWorlds.Core.GameplayMessage.SubsystemCDO",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGameplayMessageSubsystemCDOTest::RunTest(const FString& Parameters)
{
	const UClass* SubsystemClass = UUWGameplayMessageSubsystem::StaticClass();
	TestNotNull(TEXT("MessageSubsystem StaticClass must exist"), SubsystemClass);
	TestTrue(TEXT("MessageSubsystem must derive from UGameInstanceSubsystem"),
		SubsystemClass->IsChildOf(UGameInstanceSubsystem::StaticClass()));

	return true;
}

// ---------------------------------------------------------------------------
// FUWGameplayMessage struct defaults
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGameplayMessageStructDefaultsTest,
	"UEWorlds.Core.GameplayMessage.StructDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGameplayMessageStructDefaultsTest::RunTest(const FString& Parameters)
{
	FUWGameplayMessage Msg;
	TestFalse(TEXT("Default channel must be invalid"), Msg.Channel.IsValid());
	TestNull(TEXT("Default source must be null"), Msg.Source);
	TestNull(TEXT("Default target must be null"), Msg.Target);
	TestEqual(TEXT("Default value must be 0"), Msg.Value, 0.0f);
	TestEqual(TEXT("Default int value must be 0"), Msg.IntValue, 0);
	TestFalse(TEXT("Default flag must be false"), Msg.bFlag);
	TestEqual(TEXT("Default location must be zero"), Msg.Location, FVector::ZeroVector);
	TestEqual(TEXT("Default metadata count must be 0"), Msg.Metadata.Num(), 0);

	return true;
}

// ---------------------------------------------------------------------------
// FUWMessageListenerHandle
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMessageListenerHandleTest,
	"UEWorlds.Core.GameplayMessage.ListenerHandle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMessageListenerHandleTest::RunTest(const FString& Parameters)
{
	FUWMessageListenerHandle Default;
	TestFalse(TEXT("Default handle must be invalid"), Default.IsValid());

	FUWMessageListenerHandle Valid(42);
	TestTrue(TEXT("Constructed handle must be valid"), Valid.IsValid());

	TestTrue(TEXT("Two different handles must not be equal"), Default != Valid);

	Valid.Reset();
	TestFalse(TEXT("Reset handle must be invalid"), Valid.IsValid());

	return true;
}

// ---------------------------------------------------------------------------
// Message Channel Tags
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMessageChannelTagsTest,
	"UEWorlds.Core.GameplayMessage.ChannelTagsExist",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMessageChannelTagsTest::RunTest(const FString& Parameters)
{
	// Combat
	TestTrue(TEXT("Message_Kill tag must be valid"), FGameplayTag(UWTags::Message_Kill).IsValid());
	TestTrue(TEXT("Message_Kill_Headshot tag must be valid"), FGameplayTag(UWTags::Message_Kill_Headshot).IsValid());
	TestTrue(TEXT("Message_Death tag must be valid"), FGameplayTag(UWTags::Message_Death).IsValid());
	TestTrue(TEXT("Message_Assist tag must be valid"), FGameplayTag(UWTags::Message_Assist).IsValid());

	// Match flow
	TestTrue(TEXT("Message_Match tag must be valid"), FGameplayTag(UWTags::Message_Match).IsValid());
	TestTrue(TEXT("Message_Match_Started tag must be valid"), FGameplayTag(UWTags::Message_Match_Started).IsValid());
	TestTrue(TEXT("Message_Match_Ended tag must be valid"), FGameplayTag(UWTags::Message_Match_Ended).IsValid());

	// Race
	TestTrue(TEXT("Message_Race tag must be valid"), FGameplayTag(UWTags::Message_Race).IsValid());
	TestTrue(TEXT("Message_Race_Checkpoint tag must be valid"), FGameplayTag(UWTags::Message_Race_Checkpoint).IsValid());
	TestTrue(TEXT("Message_Race_Finished tag must be valid"), FGameplayTag(UWTags::Message_Race_Finished).IsValid());

	// Objective
	TestTrue(TEXT("Message_Flag tag must be valid"), FGameplayTag(UWTags::Message_Flag).IsValid());
	TestTrue(TEXT("Message_Flag_Captured tag must be valid"), FGameplayTag(UWTags::Message_Flag_Captured).IsValid());

	// Wave
	TestTrue(TEXT("Message_Wave tag must be valid"), FGameplayTag(UWTags::Message_Wave).IsValid());

	// Player
	TestTrue(TEXT("Message_Player tag must be valid"), FGameplayTag(UWTags::Message_Player).IsValid());

	// Economy
	TestTrue(TEXT("Message_Economy tag must be valid"), FGameplayTag(UWTags::Message_Economy).IsValid());

	return true;
}

// ---------------------------------------------------------------------------
// Tag Hierarchy
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMessageTagHierarchyTest,
	"UEWorlds.Core.GameplayMessage.TagHierarchy",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMessageTagHierarchyTest::RunTest(const FString& Parameters)
{
	FGameplayTag KillTag = UWTags::Message_Kill;
	FGameplayTag HeadshotTag = UWTags::Message_Kill_Headshot;

	// Headshot must be a child of Kill
	TestTrue(TEXT("Headshot must match Kill (child matches parent)"),
		HeadshotTag.MatchesTag(KillTag));

	// Kill must NOT match Headshot (parent does not match specific child)
	TestFalse(TEXT("Kill must NOT match Headshot specifically"),
		KillTag.MatchesTagExact(HeadshotTag));

	// Race subtags
	FGameplayTag RaceTag = UWTags::Message_Race;
	FGameplayTag CheckpointTag = UWTags::Message_Race_Checkpoint;
	TestTrue(TEXT("Checkpoint must match Race (child matches parent)"),
		CheckpointTag.MatchesTag(RaceTag));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
