// Copyright NALWorlds Team. All Rights Reserved.
//
// The five UW Dialogue flow nodes - the wiring the owner asked for on 2026-09-08: "триада
// UWDialogue* достраивается ... Подключается к UWFlowNodes и UWCommonUI по образцу
// UWQuestComponent и накрывается тестами."
//
// ── What a flow node can get wrong ──
//
// Almost nothing about dialogue: the component below it is already tested by
// UEWorlds.Social.Dialogue. What a node gets wrong is WHICH ACTORS it decided the
// conversation is between, and WHICH PIN it fired to say what happened. Both are invisible
// in the editor until a scene misbehaves, and neither is checkable by reading the graph.
//
// So every case here asks one of two questions: given this world, did the node find the
// right NPC and the right player - and given that, did it fire the pin a graph author would
// have wired for this outcome. The distinction between CannotStart and NoComponent is
// itself under test, because collapsing them is the easy mistake and it hides a
// misconfigured actor behind "he had nothing to say".

#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Dialogue/UWDialogueComponent.h"
#include "Dialogue/UWDialogueSubsystem.h"
#include "Dialogue/UWDialogueTree.h"
#include "Dialogue/UWDialogueTypes.h"
#include "Engine/World.h"
#include "FlowAsset.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"

#include "UWDialogueFlowTestDoubles.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWDialogueFlowNodeSpec, "UEWorlds.Social.DialogueFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;
	AActor* NPC = nullptr;
	UUWDialogueComponent* Dialogue = nullptr;
	APlayerController* Player = nullptr;

	/**
	 * A FlowAsset owned by the NPC.
	 *
	 * This is the whole reason a graph exists in these tests: UFlowNode resolves both its
	 * world and its owning actor through GetFlowAsset()->GetOwner(), so a node with no asset
	 * behind it can find neither, and every test would pass through the NoComponent pin for
	 * the wrong reason. InitializeInstance with an empty node map does nothing except set
	 * the owner, which is exactly what is wanted.
	 */
	UFlowAsset* MakeOwnedAsset(UObject* Owner)
	{
		UFlowAsset* Asset = NewObject<UFlowAsset>(TestWorld);
		Asset->InitializeInstance(Owner, *Asset);
		return Asset;
	}

	/** The owner is a UObject, not an AActor, because that is the distinction the node's
	 *  fallback exists for: an asset owned by a subsystem has a world but no actor. */
	template <typename TProbe>
	TProbe* MakeNode(UObject* Owner)
	{
		return NewObject<TProbe>(MakeOwnedAsset(Owner));
	}

	AActor* SpawnActorAt(const FVector& Location)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Actor = TestWorld->SpawnActor<AActor>(AActor::StaticClass(),
			FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (Actor)
		{
			USceneComponent* Root = NewObject<USceneComponent>(Actor);
			Root->RegisterComponent();
			Actor->SetRootComponent(Root);
			Actor->SetActorLocation(Location);
		}
		return Actor;
	}

	UUWDialogueTree* MakeTree(FName DialogueID = FName(TEXT("Dlg.Smith")))
	{
		UUWDialogueTree* Tree = NewObject<UUWDialogueTree>(TestWorld);
		Tree->DialogueID = DialogueID;
		Tree->EntryNodeIDs = { FName(TEXT("Greet")) };

		FUWDialogueNode Greet;
		Greet.NodeID = FName(TEXT("Greet"));
		Greet.DialogueText = FText::FromString(TEXT("Mind the sparks."));

		FUWDialogueResponse Leave;
		Leave.ResponseText = FText::FromString(TEXT("I will"));
		Leave.TargetNodeID = FName(TEXT("Done"));
		Greet.Responses = { Leave };

		FUWDialogueNode Done;
		Done.NodeID = FName(TEXT("Done"));
		Done.DialogueText = FText::FromString(TEXT("Good."));

		Tree->Nodes = { Greet, Done };
		return Tree;
	}

END_DEFINE_SPEC(FUWDialogueFlowNodeSpec)

void FUWDialogueFlowNodeSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestWorld)
		{
			return;
		}

		NPC = SpawnActorAt(FVector::ZeroVector);
		Dialogue = NewObject<UUWDialogueComponent>(NPC);
		Dialogue->MaxConversationRange = 0.0f;
		Dialogue->DialogueTrees = { MakeTree() };
		Dialogue->RegisterComponent();

		// A bare controller with no pawn: the node falls back to it as the conversation's
		// other side, which is also the case a menu-driven conversation runs in.
		//
		// AddController by hand, because a controller normally joins the world's list from
		// AController::PostInitializeComponents, and a world that has never begun play does
		// not run it. Without this GetFirstPlayerController() is null and every node here
		// would answer NoComponent for a reason that has nothing to do with the node.
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Player = TestWorld->SpawnActor<APlayerController>(APlayerController::StaticClass(),
			FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (Player)
		{
			TestWorld->AddController(Player);
		}
	});

	AfterEach([this]()
	{
		NPC = nullptr;
		Dialogue = nullptr;
		Player = nullptr;
		if (TestWorld)
		{
			TestWorld->DestroyWorld(false);
			TestWorld = nullptr;
		}
	});

	// ===================================================================
	Describe(TEXT("finding the two sides of the conversation"), [this]()
	{
		It(TEXT("takes the NPC from the graph's owner and the player from the controller"), [this]()
		{
			if (!TestNotNull(TEXT("a player controller was spawned"), Player)) { return; }

			UUWStartDialogueProbe* Node = MakeNode<UUWStartDialogueProbe>(NPC);
			Node->Run();

			TestEqual(TEXT("it started"), Node->FiredPin(), FName(TEXT("Started")));
			TestTrue(TEXT("with the graph's owner as the NPC"), Dialogue->IsInConversation());
			TestTrue(TEXT("and the controller as the player"),
				Dialogue->IsInConversationWith(Player));
		});

		It(TEXT("says NoComponent when the graph's owner is not a talker"), [this]()
		{
			AddExpectedMessagePlain(TEXT("StartDialogue: no dialogue component"),
				ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);

			// The distinction that matters: this actor CAN'T talk, as opposed to having
			// nothing to say. A graph author debugging a silent scene needs to know which.
			AActor* Bystander = SpawnActorAt(FVector::ZeroVector);
			UUWStartDialogueProbe* Node = MakeNode<UUWStartDialogueProbe>(Bystander);
			Node->Run();

			TestEqual(TEXT("NoComponent, not CannotStart"),
				Node->FiredPin(), FName(TEXT("NoComponent")));
			TestFalse(TEXT("and nothing was started anywhere"), Dialogue->IsInConversation());
		});

		It(TEXT("falls back to whoever the player is already talking to"), [this]()
		{
			// A Flow asset owned by a subsystem has no actor of its own. The only
			// non-arbitrary NPC then is the one the conversation is already with - picking
			// any actor in the level that happens to have a component would be a coin toss
			// that works in a test level and fails in a real one.
			//
			// The owner is the world subsystem rather than nullptr on purpose: with NO owner
			// at all the node cannot resolve a world either, so it never reaches the fallback
			// and answers NoComponent for a different reason entirely.
			if (!TestNotNull(TEXT("a player controller was spawned"), Player)) { return; }
			TestTrue(TEXT("the conversation is running"), Dialogue->StartDialogue(Player));

			UObject* OwnerWithNoActor = TestWorld->GetSubsystem<UUWDialogueSubsystem>();
			if (!TestNotNull(TEXT("a non-actor owner that still has a world"), OwnerWithNoActor))
			{
				return;
			}

			UUWEndDialogueProbe* Node = MakeNode<UUWEndDialogueProbe>(OwnerWithNoActor);
			Node->Run();

			TestEqual(TEXT("it found the partner and ended it"),
				Node->FiredPin(), FName(TEXT("Ended")));
			TestFalse(TEXT("really ended"), Dialogue->IsInConversation());
		});
	});

	// ===================================================================
	Describe(TEXT("Start Dialogue"), [this]()
	{
		It(TEXT("says CannotStart when the NPC has nothing available to say"), [this]()
		{
			Dialogue->DialogueTrees.Reset();

			UUWStartDialogueProbe* Node = MakeNode<UUWStartDialogueProbe>(NPC);
			Node->Run();

			TestEqual(TEXT("CannotStart, not NoComponent"),
				Node->FiredPin(), FName(TEXT("CannotStart")));
		});

		It(TEXT("plays the tree it was given instead of letting the NPC choose"), [this]()
		{
			// Setting a tree is how a scripted moment overrides the NPC's own priorities.
			// Note the forced tree is NOT in DialogueTrees: StartDialogueWithTree bypasses
			// selection entirely, which is exactly what makes it useful and dangerous.
			UUWDialogueTree* Scripted = MakeTree(FName(TEXT("Dlg.Scripted")));

			UUWStartDialogueProbe* Node = MakeNode<UUWStartDialogueProbe>(NPC);
			Node->SetTree(Scripted);
			Node->Run();

			TestEqual(TEXT("it started"), Node->FiredPin(), FName(TEXT("Started")));
			TestEqual(TEXT("with the tree the graph named, not the NPC's own"),
				Dialogue->GetActiveTree(Player), Scripted);
		});

		It(TEXT("says CannotStart when the player is already talking to someone"), [this]()
		{
			AddExpectedMessagePlain(TEXT("Cannot start dialogue: preconditions not met"),
				ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);

			AActor* Other = SpawnActorAt(FVector::ZeroVector);
			UUWDialogueComponent* OtherDialogue = NewObject<UUWDialogueComponent>(Other);
			OtherDialogue->MaxConversationRange = 0.0f;
			OtherDialogue->DialogueTrees = { MakeTree(FName(TEXT("Dlg.Other"))) };
			OtherDialogue->RegisterComponent();
			TestTrue(TEXT("the other NPC got there first"), OtherDialogue->StartDialogue(Player));

			UUWStartDialogueProbe* Node = MakeNode<UUWStartDialogueProbe>(NPC);
			Node->Run();

			TestEqual(TEXT("CannotStart"), Node->FiredPin(), FName(TEXT("CannotStart")));
			TestTrue(TEXT("and the first conversation is untouched"),
				OtherDialogue->IsInConversationWith(Player));
		});
	});

	// ===================================================================
	Describe(TEXT("End Dialogue"), [this]()
	{
		It(TEXT("ends a conversation that is happening"), [this]()
		{
			TestTrue(TEXT("started"), Dialogue->StartDialogue(Player));

			UUWEndDialogueProbe* Node = MakeNode<UUWEndDialogueProbe>(NPC);
			Node->Run();

			TestEqual(TEXT("Ended"), Node->FiredPin(), FName(TEXT("Ended")));
			TestFalse(TEXT("and it is over"), Dialogue->IsInConversationWith(Player));
		});

		It(TEXT("says NotInConversation rather than pretending it ended one"), [this]()
		{
			// A graph that treats "there was nothing to end" as success will happily run the
			// after-the-conversation branch for a conversation that never happened.
			UUWEndDialogueProbe* Node = MakeNode<UUWEndDialogueProbe>(NPC);
			Node->Run();

			TestEqual(TEXT("NotInConversation"), Node->FiredPin(), FName(TEXT("NotInConversation")));
		});
	});

	// ===================================================================
	Describe(TEXT("Wait For Dialogue End"), [this]()
	{
		It(TEXT("holds until the conversation ends, then continues"), [this]()
		{
			TestTrue(TEXT("started"), Dialogue->StartDialogue(Player));

			UUWWaitForDialogueEndProbe* Node = MakeNode<UUWWaitForDialogueEndProbe>(NPC);
			Node->Run();

			TestEqual(TEXT("nothing has fired while the talking continues"),
				Node->FiredPins.Num(), 0);

			Dialogue->EndDialogue(Player);

			TestEqual(TEXT("and then exactly one pin"), Node->FiredPins.Num(), 1);
			TestEqual(TEXT("Ended"), Node->FiredPin(), FName(TEXT("Ended")));
		});

		It(TEXT("does not fire on somebody else's goodbye"), [this]()
		{
			// One NPC can hold several conversations. A node waiting on this player must not
			// be released when a different player walks away - that opens the gate for the
			// wrong person, and it is invisible until the day there are two players.
			TestTrue(TEXT("the waited-for player starts"), Dialogue->StartDialogue(Player));

			AActor* Other = SpawnActorAt(FVector::ZeroVector);
			TestTrue(TEXT("and so does someone else"), Dialogue->StartDialogue(Other));

			UUWWaitForDialogueEndProbe* Node = MakeNode<UUWWaitForDialogueEndProbe>(NPC);
			Node->Run();

			Dialogue->EndDialogue(Other);
			TestEqual(TEXT("the other player's exit is ignored"), Node->FiredPins.Num(), 0);

			Dialogue->EndDialogue(Player);
			TestEqual(TEXT("ours releases it"), Node->FiredPin(), FName(TEXT("Ended")));
		});

		It(TEXT("refuses to wait for a conversation that is not happening"), [this]()
		{
			// Waiting forever is the worst of the three answers: the graph stops, and there
			// is nothing in the level to show why.
			UUWWaitForDialogueEndProbe* Node = MakeNode<UUWWaitForDialogueEndProbe>(NPC);
			Node->Run();

			TestEqual(TEXT("NotInConversation, immediately"),
				Node->FiredPin(), FName(TEXT("NotInConversation")));
		});

		It(TEXT("lets go of the delegate once it has fired"), [this]()
		{
			TestTrue(TEXT("started"), Dialogue->StartDialogue(Player));

			UUWWaitForDialogueEndProbe* Node = MakeNode<UUWWaitForDialogueEndProbe>(NPC);
			Node->Run();
			Dialogue->EndDialogue(Player);
			TestEqual(TEXT("one pin"), Node->FiredPins.Num(), 1);

			// A node still bound after firing would fire again on the next conversation this
			// NPC has with anyone, in a graph that has already moved on.
			TestTrue(TEXT("a second conversation happens"), Dialogue->StartDialogue(Player));
			Dialogue->EndDialogue(Player);
			TestEqual(TEXT("and the node stayed quiet"), Node->FiredPins.Num(), 1);
		});
	});

	// ===================================================================
	Describe(TEXT("the flag nodes"), [this]()
	{
		It(TEXT("sets a flag, and the branch node then takes the Set pin"), [this]()
		{
			UUWBranchOnDialogueFlagProbe* Before = MakeNode<UUWBranchOnDialogueFlagProbe>(NPC);
			Before->Configure(FName(TEXT("OpenedTheChest")));
			Before->Run();
			TestEqual(TEXT("NotSet to begin with"), Before->FiredPin(), FName(TEXT("NotSet")));

			UUWSetDialogueFlagProbe* Set = MakeNode<UUWSetDialogueFlagProbe>(NPC);
			Set->Configure(FName(TEXT("OpenedTheChest")), true);
			Set->Run();
			TestEqual(TEXT("Out"), Set->FiredPin(), FName(TEXT("Out")));
			TestTrue(TEXT("the component has it"),
				Dialogue->HasDialogueFlag(Player, FName(TEXT("OpenedTheChest"))));

			UUWBranchOnDialogueFlagProbe* After = MakeNode<UUWBranchOnDialogueFlagProbe>(NPC);
			After->Configure(FName(TEXT("OpenedTheChest")));
			After->Run();
			TestEqual(TEXT("Set afterwards"), After->FiredPin(), FName(TEXT("Set")));
		});

		It(TEXT("clears a flag when told to"), [this]()
		{
			Dialogue->SetDialogueFlag(Player, FName(TEXT("ToldHim")));

			UUWSetDialogueFlagProbe* Clear = MakeNode<UUWSetDialogueFlagProbe>(NPC);
			Clear->Configure(FName(TEXT("ToldHim")), false);
			Clear->Run();

			TestEqual(TEXT("Out"), Clear->FiredPin(), FName(TEXT("Out")));
			TestFalse(TEXT("and it is gone"),
				Dialogue->HasDialogueFlag(Player, FName(TEXT("ToldHim"))));
		});

		It(TEXT("refuses a node with no flag name rather than acting on None"), [this]()
		{
			AddExpectedMessagePlain(TEXT("no FlagName set"), ELogVerbosity::Warning,
				EAutomationExpectedMessageFlags::Contains, 0);

			// FName() is a perfectly valid map key, so an unconfigured node would otherwise
			// set a real flag called "None" and the branch node would agree with it - a
			// scene that works for the wrong reason and breaks when a second one is added.
			UUWSetDialogueFlagProbe* Set = MakeNode<UUWSetDialogueFlagProbe>(NPC);
			Set->Run();
			TestEqual(TEXT("NoComponent"), Set->FiredPin(), FName(TEXT("NoComponent")));
			TestFalse(TEXT("nothing was set"), Dialogue->HasDialogueFlag(Player, NAME_None));

			UUWBranchOnDialogueFlagProbe* Branch = MakeNode<UUWBranchOnDialogueFlagProbe>(NPC);
			Branch->Run();
			TestEqual(TEXT("NoComponent"), Branch->FiredPin(), FName(TEXT("NoComponent")));
		});
	});

	// ===================================================================
	Describe(TEXT("every node together"), [this]()
	{
		It(TEXT("fires exactly one output pin per run, whatever happens"), [this]()
		{
			// A node that fires none stalls the graph; one that fires two runs both branches.
			// Both are silent in the editor, so the invariant is worth stating once for all
			// five nodes rather than trusting each case above to have noticed.
			AActor* Bystander = SpawnActorAt(FVector::ZeroVector);

			AddExpectedMessagePlain(TEXT("StartDialogue: no dialogue component"),
				ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
			AddExpectedMessagePlain(TEXT("no FlagName set"), ELogVerbosity::Warning,
				EAutomationExpectedMessageFlags::Contains, 0);

			// The waiting node is the one exception and says so for itself: it fires later.
			// Every other node answers before it returns.
			for (UObject* Owner : { static_cast<UObject*>(NPC), static_cast<UObject*>(Bystander) })
			{
				UUWStartDialogueProbe* Start = MakeNode<UUWStartDialogueProbe>(Owner);
				Start->Run();
				TestEqual(TEXT("StartDialogue fires once"), Start->FiredPins.Num(), 1);

				UUWEndDialogueProbe* End = MakeNode<UUWEndDialogueProbe>(Owner);
				End->Run();
				TestEqual(TEXT("EndDialogue fires once"), End->FiredPins.Num(), 1);

				UUWSetDialogueFlagProbe* Set = MakeNode<UUWSetDialogueFlagProbe>(Owner);
				Set->Run();
				TestEqual(TEXT("SetDialogueFlag fires once"), Set->FiredPins.Num(), 1);

				UUWBranchOnDialogueFlagProbe* Branch = MakeNode<UUWBranchOnDialogueFlagProbe>(Owner);
				Branch->Configure(FName(TEXT("Anything")));
				Branch->Run();
				TestEqual(TEXT("BranchOnDialogueFlag fires once"), Branch->FiredPins.Num(), 1);

				UUWWaitForDialogueEndProbe* Wait = MakeNode<UUWWaitForDialogueEndProbe>(Owner);
				Wait->Run();
				TestEqual(TEXT("WaitForDialogueEnd answers at once when it cannot wait"),
					Wait->FiredPins.Num(), 1);
			}
		});
	});
}

#endif	// WITH_DEV_AUTOMATION_TESTS
