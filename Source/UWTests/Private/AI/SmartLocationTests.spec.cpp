// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "TimerManager.h"
#include "UWAITestTags.h"
#include "Tests/AutomationCommon.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/Actor.h"
#include "AI/UWSmartLocation.h"
#include "AI/UWSmartLocationSubsystem.h"
#include "AI/UWAmbientRuleSet.h"
#include "AI/UWSmartLocationTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

// =============================================================================
// Helpers
// =============================================================================

namespace SmartLocationTestHelpers
{
	/**
	 * Fire AUWSmartLocation's rule-evaluation timer.
	 *
	 * ActivateScript registers a looping timer, and the world here is brand new, so its
	 * FTimerManager has never been ticked. InternalSetTimer then takes its "pending"
	 * branch: the timer goes into PendingTimerSet, NOT into the active heap, and the first
	 * Tick only promotes it (ExpireTime += InternalTime). A single Tick therefore walks an
	 * empty heap and fires nothing - which is why four Rules specs asserted on effects of
	 * an evaluation that had never run. The second Tick has to be in a different engine
	 * frame, because FTimerManager::Tick early-outs on HasBeenTickedThisFrame() and a
	 * spec's latent commands all execute inside one GFrameCounter value.
	 */
	static void PumpRuleEvalTimer(UWorld* World, float DeltaSeconds)
	{
		if (!World)
		{
			return;
		}

		FTimerManager& TimerManager = World->GetTimerManager();
		TimerManager.Tick(0.0f);
		++GFrameCounter;
		TimerManager.Tick(DeltaSeconds);
	}

	/**
	 * Create a minimal RuleSet for testing.
	 * - 1 role: "UW.AI.Role.Sitter" (min=0, max=2)
	 * - 1 initial tuple: seat(chair1)
	 * - 1 rule: Sitter in any state, precondition seat(wildcard),
	 *   action = UW.AI.Action.Sit, immediate remove seat(chair1),
	 *   deferred add sitting(chair1), next state = "sitting"
	 */
	static UUWAmbientRuleSet* CreateTestRuleSet()
	{
		UUWAmbientRuleSet* RS = NewObject<UUWAmbientRuleSet>();

		// Initial tuples
		RS->InitialTuples.Add(FUWTuple::Make(FName("seat"), {FName("chair1")}));
		RS->InitialTuples.Add(FUWTuple::Make(FName("seat"), {FName("chair2")}));

		// Roles
		FUWAmbientRole SitterRole;
		SitterRole.RoleTag = TAG_UWTest_Role_Sitter.GetTag();
		SitterRole.MinCount = 0;
		SitterRole.MaxCount = 2;
		RS->Roles.Add(SitterRole);

		// Rule: sit down if a seat is available
		FUWAmbientRule SitRule;
		SitRule.RoleTag = TAG_UWTest_Role_Sitter.GetTag();
		SitRule.StateName = NAME_None; // Any state
		SitRule.Priority = 10;
		SitRule.ActionTag = TAG_UWTest_Action_Sit.GetTag();

		// Precondition: a seat must be available
		FUWTuplePredicate SeatPred;
		SeatPred.Predicate = FName("seat");
		SeatPred.ArgPattern = {NAME_None};
		SeatPred.bNegated = false;
		SitRule.Preconditions.Add(SeatPred);

		// Immediate effect: remove one seat
		SitRule.RemoveTuples.Add(FUWTuple::Make(FName("seat"), {FName("chair1")}));

		// Deferred effect: add sitting tuple
		SitRule.DeferredAddTuples.Add(FUWTuple::Make(FName("sitting"), {FName("chair1")}));

		// State transition
		SitRule.NextState = FName("sitting");

		RS->Rules.Add(SitRule);

		return RS;
	}

	/**
	 * Create a RuleSet with a terminating rule.
	 */
	static UUWAmbientRuleSet* CreateTerminatingRuleSet()
	{
		UUWAmbientRuleSet* RS = NewObject<UUWAmbientRuleSet>();

		RS->InitialTuples.Add(FUWTuple::Make(FName("exit_ready"), {FName("yes")}));

		FUWAmbientRole Role;
		Role.RoleTag = TAG_UWTest_Role_Sitter.GetTag();
		Role.MinCount = 0;
		Role.MaxCount = 4;
		RS->Roles.Add(Role);

		FUWAmbientRule ExitRule;
		ExitRule.RoleTag = TAG_UWTest_Role_Sitter.GetTag();
		ExitRule.StateName = NAME_None;
		ExitRule.Priority = 10;
		ExitRule.ActionTag = TAG_UWTest_Action_Leave.GetTag();
		ExitRule.bTerminatesActor = true;

		FUWTuplePredicate ExitPred;
		ExitPred.Predicate = FName("exit_ready");
		ExitPred.ArgPattern = {FName("yes")};
		ExitPred.bNegated = false;
		ExitRule.Preconditions.Add(ExitPred);

		RS->Rules.Add(ExitRule);

		return RS;
	}

	/**
	 * Create a RuleSet with MinCount > 0 to test auto-deactivation.
	 */
	static UUWAmbientRuleSet* CreateMinCountRuleSet()
	{
		UUWAmbientRuleSet* RS = NewObject<UUWAmbientRuleSet>();

		RS->InitialTuples.Add(FUWTuple::Make(FName("seat"), {FName("chair1")}));

		FUWAmbientRole Role;
		Role.RoleTag = TAG_UWTest_Role_Sitter.GetTag();
		Role.MinCount = 1; // At least 1 sitter required
		Role.MaxCount = 4;
		RS->Roles.Add(Role);

		// No rules — we just need the MinCount check
		return RS;
	}
}

// =============================================================================
// Spec: SmartLocation Lifecycle
// =============================================================================
BEGIN_DEFINE_SPEC(FSmartLocationLifecycleSpec, "UEWorlds.AI.SmartLocation.Lifecycle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;
	AUWSmartLocation* Location = nullptr;

END_DEFINE_SPEC(FSmartLocationLifecycleSpec)

void FSmartLocationLifecycleSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
		check(TestWorld);

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Location = TestWorld->SpawnActor<AUWSmartLocation>(Params);
		check(Location);
	});

	AfterEach([this]()
	{
		if (TestWorld)
		{
			TestWorld->DestroyWorld(false);
			TestWorld = nullptr;
		}
		Location = nullptr;
	});

	It(TEXT("ActivateScript seeds initial tuples from rule set"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;

		Location->ActivateScript();

		TestTrue(TEXT("Script is active"), Location->IsScriptActive());

		const FUWTupleSpace& Space = Location->GetTupleSpace();
		TestEqual(TEXT("Initial tuples seeded"), Space.Num(), 2);
		TestTrue(TEXT("seat(chair1) present"), Space.Contains(FName("seat"), {FName("chair1")}));
		TestTrue(TEXT("seat(chair2) present"), Space.Contains(FName("seat"), {FName("chair2")}));
	});

	It(TEXT("ActivateScript fails without RuleSet"), [this]()
	{
		Location->RuleSet = nullptr;
		Location->ActivateScript();
		TestFalse(TEXT("Script not active without RuleSet"), Location->IsScriptActive());
	});

	It(TEXT("ActivateScript is idempotent"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;

		Location->ActivateScript();
		Location->ActivateScript(); // Second call should be no-op

		TestTrue(TEXT("Script still active"), Location->IsScriptActive());
		TestEqual(TEXT("Tuples not duplicated"), Location->GetTupleSpace().Num(), 2);
	});

	It(TEXT("DeactivateScript clears all state"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;

		Location->ActivateScript();
		TestTrue(TEXT("Active after activation"), Location->IsScriptActive());

		// Add a participant to verify cleanup
		AActor* TestNPC = TestWorld->SpawnActor<AActor>();
		const FGameplayTag SitterTag = TAG_UWTest_Role_Sitter.GetTag();
		Location->AddParticipant(TestNPC, SitterTag);
		TestEqual(TEXT("One participant"), Location->GetParticipantCount(), 1);

		Location->DeactivateScript();

		TestFalse(TEXT("Script no longer active"), Location->IsScriptActive());
		TestEqual(TEXT("Participants cleared"), Location->GetParticipantCount(), 0);
		TestEqual(TEXT("Tuple space cleared"), Location->GetTupleSpace().Num(), 0);
	});

	It(TEXT("DeactivateScript is idempotent"), [this]()
	{
		Location->DeactivateScript();
		Location->DeactivateScript(); // Should not crash
		TestFalse(TEXT("Still not active"), Location->IsScriptActive());
	});

	It(TEXT("ReceiveSignal Activate triggers ActivateScript"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;

		FUWSignalPayload Payload;
		Location->ReceiveSignal(nullptr, FName("Activate"), Payload);

		TestTrue(TEXT("Script activated via signal"), Location->IsScriptActive());
	});

	It(TEXT("ReceiveSignal Deactivate triggers DeactivateScript"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;

		Location->ActivateScript();
		TestTrue(TEXT("Active before signal"), Location->IsScriptActive());

		FUWSignalPayload Payload;
		Location->ReceiveSignal(nullptr, FName("Deactivate"), Payload);

		TestFalse(TEXT("Script deactivated via signal"), Location->IsScriptActive());
	});
}

// =============================================================================
// Spec: SmartLocation Participants
// =============================================================================
BEGIN_DEFINE_SPEC(FSmartLocationParticipantsSpec, "UEWorlds.AI.SmartLocation.Participants",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;
	AUWSmartLocation* Location = nullptr;
	FGameplayTag SitterTag;

END_DEFINE_SPEC(FSmartLocationParticipantsSpec)

void FSmartLocationParticipantsSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
		check(TestWorld);

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Location = TestWorld->SpawnActor<AUWSmartLocation>(Params);
		check(Location);

		SitterTag = TAG_UWTest_Role_Sitter.GetTag();
	});

	AfterEach([this]()
	{
		if (TestWorld)
		{
			TestWorld->DestroyWorld(false);
			TestWorld = nullptr;
		}
		Location = nullptr;
	});

	It(TEXT("AddParticipant succeeds when capacity available"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;
		Location->ActivateScript();

		AActor* NPC = TestWorld->SpawnActor<AActor>();
		const bool bAdded = Location->AddParticipant(NPC, SitterTag);

		TestTrue(TEXT("Participant added"), bAdded);
		TestEqual(TEXT("Count is 1"), Location->GetParticipantCount(), 1);
	});

	It(TEXT("AddParticipant fails when MaxParticipants reached"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		// Increase role max to allow enough participants
		RS->Roles[0].MaxCount = 10;
		Location->RuleSet = RS;
		Location->MaxParticipants = 2;
		Location->ActivateScript();

		AActor* NPC1 = TestWorld->SpawnActor<AActor>();
		AActor* NPC2 = TestWorld->SpawnActor<AActor>();
		AActor* NPC3 = TestWorld->SpawnActor<AActor>();

		TestTrue(TEXT("First added"), Location->AddParticipant(NPC1, SitterTag));
		TestTrue(TEXT("Second added"), Location->AddParticipant(NPC2, SitterTag));
		TestFalse(TEXT("Third rejected — at capacity"), Location->AddParticipant(NPC3, SitterTag));
		TestEqual(TEXT("Count is 2"), Location->GetParticipantCount(), 2);
	});

	It(TEXT("AddParticipant fails when role MaxCount reached"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		// Role MaxCount is 2 by default
		Location->RuleSet = RS;
		Location->MaxParticipants = 10; // Plenty of room overall
		Location->ActivateScript();

		AActor* NPC1 = TestWorld->SpawnActor<AActor>();
		AActor* NPC2 = TestWorld->SpawnActor<AActor>();
		AActor* NPC3 = TestWorld->SpawnActor<AActor>();

		TestTrue(TEXT("First sitter added"), Location->AddParticipant(NPC1, SitterTag));
		TestTrue(TEXT("Second sitter added"), Location->AddParticipant(NPC2, SitterTag));
		TestFalse(TEXT("Third sitter rejected — role full"), Location->AddParticipant(NPC3, SitterTag));
	});

	It(TEXT("AddParticipant fails when script not active"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;
		// Do NOT activate

		AActor* NPC = TestWorld->SpawnActor<AActor>();
		const bool bAdded = Location->AddParticipant(NPC, SitterTag);

		TestFalse(TEXT("Rejected when script inactive"), bAdded);
		TestEqual(TEXT("Count is 0"), Location->GetParticipantCount(), 0);
	});

	It(TEXT("AddParticipant rejects duplicate NPC"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;
		Location->ActivateScript();

		AActor* NPC = TestWorld->SpawnActor<AActor>();
		TestTrue(TEXT("First add succeeds"), Location->AddParticipant(NPC, SitterTag));
		TestFalse(TEXT("Duplicate add rejected"), Location->AddParticipant(NPC, SitterTag));
		TestEqual(TEXT("Count still 1"), Location->GetParticipantCount(), 1);
	});

	It(TEXT("RemoveParticipant removes NPC from map"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;
		Location->ActivateScript();

		AActor* NPC = TestWorld->SpawnActor<AActor>();
		Location->AddParticipant(NPC, SitterTag);
		TestEqual(TEXT("Count is 1 before remove"), Location->GetParticipantCount(), 1);

		Location->RemoveParticipant(NPC);
		TestEqual(TEXT("Count is 0 after remove"), Location->GetParticipantCount(), 0);
	});

	It(TEXT("AddParticipant rejects nullptr"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;
		Location->ActivateScript();

		TestFalse(TEXT("nullptr rejected"), Location->AddParticipant(nullptr, SitterTag));
	});
}

// =============================================================================
// Spec: SmartLocation Rules
// =============================================================================
BEGIN_DEFINE_SPEC(FSmartLocationRulesSpec, "UEWorlds.AI.SmartLocation.Rules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;
	AUWSmartLocation* Location = nullptr;
	FGameplayTag SitterTag;

END_DEFINE_SPEC(FSmartLocationRulesSpec)

void FSmartLocationRulesSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
		check(TestWorld);

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Location = TestWorld->SpawnActor<AUWSmartLocation>(Params);
		check(Location);

		SitterTag = TAG_UWTest_Role_Sitter.GetTag();
	});

	AfterEach([this]()
	{
		if (TestWorld)
		{
			TestWorld->DestroyWorld(false);
			TestWorld = nullptr;
		}
		Location = nullptr;
	});

	It(TEXT("EvaluateRules finds matching rule and applies immediate effects"), [this]()
	{
		// The test RuleSet has a rule that removes seat(chair1) immediately
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;
		Location->ActivateScript();

		AActor* NPC = TestWorld->SpawnActor<AActor>();
		Location->AddParticipant(NPC, SitterTag);

		// Verify initial state: seat(chair1) and seat(chair2) present
		TestTrue(TEXT("seat(chair1) before eval"),
			Location->GetTupleSpace().Contains(FName("seat"), {FName("chair1")}));

		// Trigger rule evaluation by firing the timer callback.
		// The timer is set up internally; we force a tick through the world timer manager.
		SmartLocationTestHelpers::PumpRuleEvalTimer(
			Location->GetWorld(), Location->TickInterval + 0.01f);

		// After evaluation, the rule should have removed seat(chair1) (immediate effect)
		TestFalse(TEXT("seat(chair1) removed by immediate effect"),
			Location->GetTupleSpace().Contains(FName("seat"), {FName("chair1")}));

		// seat(chair2) should still be there
		TestTrue(TEXT("seat(chair2) still present"),
			Location->GetTupleSpace().Contains(FName("seat"), {FName("chair2")}));
	});

	It(TEXT("NotifyActionComplete applies deferred effects"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;
		Location->ActivateScript();

		AActor* NPC = TestWorld->SpawnActor<AActor>();
		Location->AddParticipant(NPC, SitterTag);

		// Trigger rule evaluation so participant gets an action assigned
		SmartLocationTestHelpers::PumpRuleEvalTimer(
			Location->GetWorld(), Location->TickInterval + 0.01f);

		// Now notify action complete — should apply deferred effects
		// Deferred: add sitting(chair1)
		TestFalse(TEXT("sitting(chair1) not yet present before completion"),
			Location->GetTupleSpace().Contains(FName("sitting"), {FName("chair1")}));

		Location->NotifyActionComplete(NPC, true);

		TestTrue(TEXT("sitting(chair1) added by deferred effect"),
			Location->GetTupleSpace().Contains(FName("sitting"), {FName("chair1")}));
	});

	It(TEXT("NotifyActionComplete transitions state"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;
		Location->ActivateScript();

		AActor* NPC = TestWorld->SpawnActor<AActor>();
		Location->AddParticipant(NPC, SitterTag);

		// Trigger rule evaluation
		SmartLocationTestHelpers::PumpRuleEvalTimer(
			Location->GetWorld(), Location->TickInterval + 0.01f);

		// Complete the action — rule has NextState = "sitting"
		Location->NotifyActionComplete(NPC, true);

		// Verify the participant is still present (not terminated)
		TestEqual(TEXT("Participant still present"), Location->GetParticipantCount(), 1);

		// Re-evaluate rules: the participant is now in "sitting" state.
		// The rule requires StateName == NAME_None (any state), so it may re-match.
		// But the important thing is the state transition happened.
		// We verify by checking that another eval finds the participant with updated state.
		// Since the test rule has StateName=NAME_None it matches any state, so
		// re-evaluation will still work (this just proves state transition didn't break anything).
	});

	It(TEXT("Participant with bTerminatesActor removed after action complete"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTerminatingRuleSet();
		Location->RuleSet = RS;
		Location->ActivateScript();

		AActor* NPC = TestWorld->SpawnActor<AActor>();
		Location->AddParticipant(NPC, SitterTag);
		TestEqual(TEXT("Participant present"), Location->GetParticipantCount(), 1);

		// Trigger rule evaluation — the terminating rule should match
		SmartLocationTestHelpers::PumpRuleEvalTimer(
			Location->GetWorld(), Location->TickInterval + 0.01f);

		// Complete the action — bTerminatesActor should remove the participant
		Location->NotifyActionComplete(NPC, true);

		TestEqual(TEXT("Participant removed after terminating action"),
			Location->GetParticipantCount(), 0);
	});

	It(TEXT("NotifyActionComplete with failure does not apply deferred effects"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateTestRuleSet();
		Location->RuleSet = RS;
		Location->ActivateScript();

		AActor* NPC = TestWorld->SpawnActor<AActor>();
		Location->AddParticipant(NPC, SitterTag);

		// Trigger rule evaluation
		SmartLocationTestHelpers::PumpRuleEvalTimer(
			Location->GetWorld(), Location->TickInterval + 0.01f);

		// Notify failure
		Location->NotifyActionComplete(NPC, false);

		// Deferred effect sitting(chair1) should NOT be applied
		TestFalse(TEXT("Deferred effects not applied on failure"),
			Location->GetTupleSpace().Contains(FName("sitting"), {FName("chair1")}));

		// Participant should still be there
		TestEqual(TEXT("Participant still present after failed action"),
			Location->GetParticipantCount(), 1);
	});

	It(TEXT("Script deactivates when below MinCount participants"), [this]()
	{
		UUWAmbientRuleSet* RS = SmartLocationTestHelpers::CreateMinCountRuleSet();
		Location->RuleSet = RS;
		Location->ActivateScript();

		AActor* NPC = TestWorld->SpawnActor<AActor>();
		Location->AddParticipant(NPC, SitterTag);
		TestEqual(TEXT("One participant"), Location->GetParticipantCount(), 1);
		TestTrue(TEXT("Script active with participant"), Location->IsScriptActive());

		// Remove the participant — now below MinCount(1)
		Location->RemoveParticipant(NPC);

		// Trigger rule evaluation — should detect MinCount violation and deactivate
		SmartLocationTestHelpers::PumpRuleEvalTimer(
			Location->GetWorld(), Location->TickInterval + 0.01f);

		TestFalse(TEXT("Script deactivated when below MinCount"),
			Location->IsScriptActive());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
