// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "GameplayTagsManager.h"
#include "Core/UWGameplayTags.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameplayTagsExist,
	"UEWorlds.Core.Tags.CoreTagsExist",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGameplayTagsExist::RunTest(const FString& Parameters)
{
	// Verify critical gameplay tags are registered
	TestTrue(TEXT("UW.State.Character.Alive exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.State.Character.Alive"), false).IsValid());
	TestTrue(TEXT("UW.State.Character.Dead exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.State.Character.Dead"), false).IsValid());
	TestTrue(TEXT("UW.State.Character.Dying exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.State.Character.Dying"), false).IsValid());
	TestTrue(TEXT("UW.State.Character.Respawning exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.State.Character.Respawning"), false).IsValid());
	TestTrue(TEXT("UW.State.Primitive.Active exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.State.Primitive.Active"), false).IsValid());
	TestTrue(TEXT("UW.State.Primitive.Inactive exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.State.Primitive.Inactive"), false).IsValid());
	TestTrue(TEXT("UW.State.Primitive.Disabled exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.State.Primitive.Disabled"), false).IsValid());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScoreTagsExist,
	"UEWorlds.Core.Tags.ScoreTagsExist",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FScoreTagsExist::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("UW.Score.Kill exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Score.Kill"), false).IsValid());
	TestTrue(TEXT("UW.Score.Death exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Score.Death"), false).IsValid());
	TestTrue(TEXT("UW.Score.Assist exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Score.Assist"), false).IsValid());
	TestTrue(TEXT("UW.Score.Suicide exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Score.Suicide"), false).IsValid());
	TestTrue(TEXT("UW.Score.Teamkill exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Score.Teamkill"), false).IsValid());
	TestTrue(TEXT("UW.Score.ObjectiveCapture exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Score.ObjectiveCapture"), false).IsValid());
	TestTrue(TEXT("UW.Score.FlagCapture exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Score.FlagCapture"), false).IsValid());
	TestTrue(TEXT("UW.Score.FirstBlood exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Score.FirstBlood"), false).IsValid());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDamageTagsExist,
	"UEWorlds.Core.Tags.DamageTagsExist",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDamageTagsExist::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("UW.Damage.Physical exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Damage.Physical"), false).IsValid());
	TestTrue(TEXT("UW.Damage.Fire exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Damage.Fire"), false).IsValid());
	TestTrue(TEXT("UW.Damage.Poison exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Damage.Poison"), false).IsValid());
	TestTrue(TEXT("UW.Damage.Fall exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Damage.Fall"), false).IsValid());
	TestTrue(TEXT("UW.Damage.Electric exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Damage.Electric"), false).IsValid());
	TestTrue(TEXT("UW.Damage.Ice exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Damage.Ice"), false).IsValid());
	TestTrue(TEXT("UW.Damage.Environment exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Damage.Environment"), false).IsValid());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContextTagsExist,
	"UEWorlds.Core.Tags.ContextTagsExist",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FContextTagsExist::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("UW.Context.Kill.Headshot exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Context.Kill.Headshot"), false).IsValid());
	TestTrue(TEXT("UW.Context.Kill.Teamkill exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Context.Kill.Teamkill"), false).IsValid());
	TestTrue(TEXT("UW.Context.Kill.FirstBlood exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Context.Kill.FirstBlood"), false).IsValid());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTagHierarchyMatching,
	"UEWorlds.Core.Tags.HierarchyMatching",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTagHierarchyMatching::RunTest(const FString& Parameters)
{
	// Verify that child tags match parent queries
	FGameplayTag KillTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Score.Kill"), false);
	FGameplayTag ScoreParent = FGameplayTag::RequestGameplayTag(TEXT("UW.Score"), false);

	if (KillTag.IsValid() && ScoreParent.IsValid())
	{
		TestTrue(TEXT("UW.Score.Kill matches parent UW.Score"), KillTag.MatchesTag(ScoreParent));
	}

	FGameplayTag HeadshotCtx = FGameplayTag::RequestGameplayTag(TEXT("UW.Context.Kill.Headshot"), false);
	FGameplayTag ContextParent = FGameplayTag::RequestGameplayTag(TEXT("UW.Context"), false);

	if (HeadshotCtx.IsValid() && ContextParent.IsValid())
	{
		TestTrue(TEXT("UW.Context.Kill.Headshot matches parent UW.Context"), HeadshotCtx.MatchesTag(ContextParent));
	}

	// Verify non-matching
	if (KillTag.IsValid() && ContextParent.IsValid())
	{
		TestFalse(TEXT("UW.Score.Kill does not match UW.Context"), KillTag.MatchesTag(ContextParent));
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
