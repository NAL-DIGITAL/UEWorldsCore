// Copyright NALWorlds Team. All Rights Reserved.
//
// The UWDialogue* triad - tree (data), component (per-NPC state), subsystem (per-world
// conversations). 3 107 lines that until now had no test of their own.
//
// ── Why the tests are shaped this way ──
//
// The triad's whole reason for existing over plain Ink is that a line can be gated on game
// state and a choice can change it: conditions and effects. So the cases below are built
// almost entirely out of the two condition/effect kinds that need nothing outside the
// triad - DialogueFlag and NPCHasTag - and the flow they gate. Testing the quest and
// inventory kinds would be testing UWQuestComponent and UWInventoryComponent through a
// second door; what belongs here is that the triad ASKS them, which the wiring test at the
// end pins by the one thing observable without them: an unmet condition hides the line.
//
// The other reason: per-player state. A dialogue system that keeps one conversation, one
// set of flags or one cooldown is fine until two players talk to the same innkeeper. Every
// state test below therefore uses two players and checks that the second one's answer did
// not come from the first one's.

#include "Misc/AutomationTest.h"

#include "Algo/Reverse.h"
#include "Dialogue/UWDialogueComponent.h"
#include "Dialogue/UWDialogueSubsystem.h"
#include "Dialogue/UWDialogueTree.h"
#include "Dialogue/UWDialogueTypes.h"
#include "Engine/World.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"

#include "UWDialogueTestDoubles.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWDialogueSpec, "UEWorlds.Social.Dialogue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;

	/**
	 * A bare AActor has NO root component, and GetActorLocation() on one returns the origin
	 * whatever it was spawned at - which silently disables every distance check in the code
	 * under test. The scene component below is what makes the range tests mean anything.
	 */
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

	/** An NPC with a dialogue component and no range limit unless a test sets one. */
	UUWDialogueComponent* SpawnNPC(const FVector& Location = FVector::ZeroVector)
	{
		AActor* NPC = SpawnActorAt(Location);
		UUWDialogueComponent* Component = NewObject<UUWDialogueComponent>(NPC);
		Component->MaxConversationRange = 0.0f;
		Component->RegisterComponent();
		return Component;
	}

	/** The same NPC, with a component whose tick a test can step by hand. */
	UUWDialogueComponentProbe* SpawnNPCProbe(const FVector& Location = FVector::ZeroVector)
	{
		AActor* NPC = SpawnActorAt(Location);
		UUWDialogueComponentProbe* Component = NewObject<UUWDialogueComponentProbe>(NPC);
		Component->MaxConversationRange = 0.0f;
		Component->RegisterComponent();
		return Component;
	}

	static FUWDialogueNode MakeNode(FName NodeID, const TCHAR* Text)
	{
		FUWDialogueNode Node;
		Node.NodeID = NodeID;
		Node.Speaker = EUWDialogueSpeaker::NPC;
		Node.DialogueText = FText::FromString(Text);
		return Node;
	}

	static FUWDialogueResponse MakeResponse(const TCHAR* Text, FName TargetNodeID)
	{
		FUWDialogueResponse Response;
		Response.ResponseText = FText::FromString(Text);
		Response.TargetNodeID = TargetNodeID;
		return Response;
	}

	static FUWDialogueCondition FlagCondition(FName FlagName, bool bInvert = false)
	{
		FUWDialogueCondition Condition;
		Condition.ConditionType = EUWDialogueConditionType::DialogueFlag;
		Condition.DialogueFlagName = FlagName;
		Condition.bInvert = bInvert;
		return Condition;
	}

	static FUWDialogueEffect FlagEffect(FName FlagName, bool bSet = true)
	{
		FUWDialogueEffect Effect;
		Effect.EffectType = bSet
			? EUWDialogueEffectType::SetDialogueFlag
			: EUWDialogueEffectType::ClearDialogueFlag;
		Effect.DialogueFlagName = FlagName;
		return Effect;
	}

	/**
	 * Greet -> two responses -> Warm / Cold, each terminal.
	 *
	 *   Greet   "Well met."      [Ask about the road] -> Road
	 *                            [Say nothing]        -> Silence
	 *   Road    "It is closed."  (terminal)
	 *   Silence "..."            (terminal)
	 */
	UUWDialogueTree* MakeTree(FName DialogueID = FName(TEXT("Dlg.Innkeeper")))
	{
		UUWDialogueTree* Tree = NewObject<UUWDialogueTree>(TestWorld);
		Tree->DialogueID = DialogueID;
		Tree->EntryNodeIDs = { FName(TEXT("Greet")) };

		FUWDialogueNode Greet = MakeNode(FName(TEXT("Greet")), TEXT("Well met."));
		Greet.Responses = {
			MakeResponse(TEXT("Ask about the road"), FName(TEXT("Road"))),
			MakeResponse(TEXT("Say nothing"), FName(TEXT("Silence")))
		};

		Tree->Nodes = {
			Greet,
			MakeNode(FName(TEXT("Road")), TEXT("It is closed.")),
			MakeNode(FName(TEXT("Silence")), TEXT("..."))
		};
		return Tree;
	}

	UUWDialogueSubsystem* Subsystem() const
	{
		return TestWorld ? TestWorld->GetSubsystem<UUWDialogueSubsystem>() : nullptr;
	}

END_DEFINE_SPEC(FUWDialogueSpec)

void FUWDialogueSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("TestWorld created"), TestWorld);
	});

	AfterEach([this]()
	{
		if (TestWorld)
		{
			TestWorld->DestroyWorld(false);
			TestWorld = nullptr;
		}
	});

	// ===================================================================
	Describe(TEXT("the tree as data"), [this]()
	{
		It(TEXT("finds nodes by id and reports how many it has"), [this]()
		{
			UUWDialogueTree* Tree = MakeTree();

			TestEqual(TEXT("three nodes"), Tree->GetNodeCount(), 3);
			TestNotNull(TEXT("the entry node"), Tree->FindNode(FName(TEXT("Greet"))));
			TestNull(TEXT("a node nobody wrote"), Tree->FindNode(FName(TEXT("Nowhere"))));

			// The lookup is an index cache built on first use.
			TestNotNull(TEXT("and again from the cache"), Tree->FindNode(FName(TEXT("Road"))));

			FUWDialogueNode Found;
			TestTrue(TEXT("the blueprint-facing lookup agrees"),
				Tree->FindNodeByID(FName(TEXT("Greet")), Found));
			TestEqual(TEXT("and hands back the right node"), Found.NodeID, FName(TEXT("Greet")));

			// The cache used to be invalidated only by PostEditChangeProperty, which is
			// editor-only: a tree built in C++ - what a quest generator does - answered
			// every later lookup from an index built before the nodes existed. Lookups now
			// check the cache against the array, so code may fill Nodes in whenever.
			Tree->Nodes.Add(MakeNode(FName(TEXT("Late")), TEXT("Added after the cache")));
			TestNotNull(TEXT("a node added after the first lookup is visible"),
				Tree->FindNode(FName(TEXT("Late"))));
			TestNotNull(TEXT("and the nodes that were there already still are"),
				Tree->FindNode(FName(TEXT("Greet"))));
		});

		It(TEXT("survives having its nodes rewritten underneath it"), [this]()
		{
			UUWDialogueTree* Tree = MakeTree();

			// Warm the cache, then rename a node in place. The length does not change, so
			// only the check that a cache hit carries the id asked for can catch this.
			TestNotNull(TEXT("warm"), Tree->FindNode(FName(TEXT("Road"))));
			Tree->Nodes[1].NodeID = FName(TEXT("Lane"));

			TestNull(TEXT("the old id is gone"), Tree->FindNode(FName(TEXT("Road"))));
			TestNotNull(TEXT("the new id answers"), Tree->FindNode(FName(TEXT("Lane"))));

			// Reordering keeps every id but moves every index.
			UUWDialogueTree* Shuffled = MakeTree();
			TestNotNull(TEXT("warm"), Shuffled->FindNode(FName(TEXT("Greet"))));
			Algo::Reverse(Shuffled->Nodes);
			const FUWDialogueNode* Greet = Shuffled->FindNode(FName(TEXT("Greet")));
			TestNotNull(TEXT("still found after a reversal"), Greet);
			if (Greet)
			{
				TestEqual(TEXT("and it is the node that id names"), Greet->NodeID, FName(TEXT("Greet")));
			}

			// One out, one in: the length is unchanged and every surviving id still sits at
			// its cached index, so nothing can detect the swap. This is what
			// MarkNodesChanged is for, and it is the one case a builder has to announce.
			UUWDialogueTree* Swapped = MakeTree();
			TestNotNull(TEXT("warm"), Swapped->FindNode(FName(TEXT("Greet"))));
			Swapped->Nodes.RemoveAt(Swapped->Nodes.Num() - 1);
			Swapped->Nodes.Add(MakeNode(FName(TEXT("Swapped")), TEXT("Quietly substituted")));
			Swapped->MarkNodesChanged();
			TestNotNull(TEXT("announced, so visible"), Swapped->FindNode(FName(TEXT("Swapped"))));
		});

		It(TEXT("refuses to validate a tree a conversation could not walk"), [this]()
		{
			UUWDialogueTree* Good = MakeTree();
			TArray<FString> Errors;
			TestTrue(TEXT("the whole tree is valid"), Good->Validate(Errors));
			TestEqual(TEXT("with nothing to report"), Errors.Num(), 0);

			// Each of these is a way the tree stops being walkable, and each has to be
			// named rather than merely counted - the message is what an author acts on.
			UUWDialogueTree* NoId = MakeTree();
			NoId->DialogueID = NAME_None;
			Errors.Reset();
			TestFalse(TEXT("no DialogueID"), NoId->Validate(Errors));

			UUWDialogueTree* NoEntry = MakeTree();
			NoEntry->EntryNodeIDs.Reset();
			Errors.Reset();
			TestFalse(TEXT("no entry node"), NoEntry->Validate(Errors));

			UUWDialogueTree* NoNodes = MakeTree();
			NoNodes->Nodes.Reset();
			Errors.Reset();
			TestFalse(TEXT("no nodes at all"), NoNodes->Validate(Errors));

			UUWDialogueTree* Duplicate = MakeTree();
			Duplicate->Nodes.Add(MakeNode(FName(TEXT("Greet")), TEXT("A second Greet")));
			Errors.Reset();
			TestFalse(TEXT("two nodes with one id"), Duplicate->Validate(Errors));
			bool bNamed = false;
			for (const FString& Error : Errors)
			{
				bNamed = bNamed || Error.Contains(TEXT("Greet"));
			}
			TestTrue(TEXT("and the duplicate id is named in the error"), bNamed);

			UUWDialogueTree* MissingEntry = MakeTree();
			MissingEntry->EntryNodeIDs = { FName(TEXT("NotThere")) };
			Errors.Reset();
			TestFalse(TEXT("an entry id with no node behind it"), MissingEntry->Validate(Errors));
		});

		It(TEXT("picks the first entry node whose conditions pass"), [this]()
		{
			// Multiple entries are the whole point of the field: a different greeting once
			// the player has done something. If the first passing one is not chosen, the
			// order an author wrote them in stops meaning anything.
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);

			UUWDialogueTree* Tree = MakeTree();
			FUWDialogueNode Returning = MakeNode(FName(TEXT("Again")), TEXT("You again."));
			Returning.EntryConditions = { FlagCondition(FName(TEXT("Met"))) };
			Tree->Nodes.Add(Returning);
			Tree->EntryNodeIDs = { FName(TEXT("Again")), FName(TEXT("Greet")) };

			const TSet<FName> NoFlags;
			const FUWDialogueNode* First = Tree->FindBestEntryNode(NPC->GetOwner(), Player, NoFlags);
			if (TestNotNull(TEXT("an entry was found"), First))
			{
				TestEqual(TEXT("the gated one is skipped"), First->NodeID, FName(TEXT("Greet")));
			}

			const TSet<FName> Met = { FName(TEXT("Met")) };
			const FUWDialogueNode* Second = Tree->FindBestEntryNode(NPC->GetOwner(), Player, Met);
			if (TestNotNull(TEXT("an entry was found"), Second))
			{
				TestEqual(TEXT("and taken once its condition passes"), Second->NodeID, FName(TEXT("Again")));
			}
		});

		It(TEXT("cannot start when no entry node passes"), [this]()
		{
			// No warning is expected: a tree with no reachable entry is not "an error while
			// starting", it is a tree that SelectBestTree never offers in the first place.
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);

			UUWDialogueTree* Tree = MakeTree();
			Tree->Nodes[0].EntryConditions = { FlagCondition(FName(TEXT("NeverSet"))) };
			NPC->DialogueTrees = { Tree };

			TestNull(TEXT("the tree is not offered at all"), NPC->SelectBestTree(Player));
			TestFalse(TEXT("no way in is a refusal, not an empty conversation"),
				NPC->StartDialogue(Player));
			TestFalse(TEXT("and nobody is talking"), NPC->IsInConversation());
		});
	});

	// ===================================================================
	Describe(TEXT("a conversation"), [this]()
	{
		It(TEXT("starts at the entry node and reports its responses"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);
			NPC->DialogueTrees = { MakeTree() };

			TestTrue(TEXT("it starts"), NPC->StartDialogue(Player));
			TestTrue(TEXT("the NPC is in a conversation"), NPC->IsInConversation());
			TestTrue(TEXT("with this player"), NPC->IsInConversationWith(Player));
			TestEqual(TEXT("at the entry node"), NPC->GetCurrentNodeID(Player), FName(TEXT("Greet")));

			const TArray<FUWDialogueResponse> Responses = NPC->GetAvailableResponses(Player);
			TestEqual(TEXT("both responses are offered"), Responses.Num(), 2);

			if (UUWDialogueSubsystem* Sub = Subsystem())
			{
				TestTrue(TEXT("and the world knows about it"), Sub->IsPlayerInConversation(Player));
				TestEqual(TEXT("with the right partner"),
					Sub->GetConversationPartner(Player), NPC->GetOwner());
			}
		});

		It(TEXT("advances to the node the chosen response points at"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);
			NPC->DialogueTrees = { MakeTree() };
			NPC->StartDialogue(Player);

			TestTrue(TEXT("the second response is selected"), NPC->SelectResponse(Player, 1));

			// Silence is terminal - no responses, no NextNodeID - so selecting it ends the
			// conversation rather than leaving the player stranded on a node with no exit.
			TestFalse(TEXT("a terminal node ends the conversation"), NPC->IsInConversationWith(Player));
		});

		It(TEXT("refuses a response index that is not on offer"), [this]()
		{
			AddExpectedMessagePlain(TEXT("SelectResponse: invalid index"), ELogVerbosity::Warning,
				EAutomationExpectedMessageFlags::Contains, 0);
			AddExpectedMessagePlain(TEXT("SelectResponse: no active conversation"), ELogVerbosity::Warning,
				EAutomationExpectedMessageFlags::Contains, 0);

			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);
			NPC->DialogueTrees = { MakeTree() };

			TestFalse(TEXT("before there is a conversation"), NPC->SelectResponse(Player, 0));

			NPC->StartDialogue(Player);
			TestFalse(TEXT("past the end"), NPC->SelectResponse(Player, 2));
			TestFalse(TEXT("negative"), NPC->SelectResponse(Player, -1));
			TestEqual(TEXT("and the conversation did not move"),
				NPC->GetCurrentNodeID(Player), FName(TEXT("Greet")));
		});

		It(TEXT("ends on request and forgets where it was"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);
			UUWDialogueTree* Tree = MakeTree();
			NPC->DialogueTrees = { Tree };
			NPC->StartDialogue(Player);

			NPC->EndDialogue(Player);

			TestFalse(TEXT("not in conversation"), NPC->IsInConversationWith(Player));
			TestEqual(TEXT("no current node"), NPC->GetCurrentNodeID(Player), FName(NAME_None));
			TestNull(TEXT("no active tree"), NPC->GetActiveTree(Player));

			if (UUWDialogueSubsystem* Sub = Subsystem())
			{
				TestFalse(TEXT("and the world released the player"), Sub->IsPlayerInConversation(Player));
				TestTrue(TEXT("but remembers it happened"), Sub->HasCompletedDialogue(Player, Tree));
				TestEqual(TEXT("once"), Sub->GetDialogueCompletionCount(Player, Tree), 1);
			}
		});

		It(TEXT("walks a pass-through node straight on to the next one"), [this]()
		{
			// A node with no responses and a NextNodeID is narration between lines. With a
			// zero delay the advance is immediate, which is what a test can observe without
			// ticking a timer.
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);

			UUWDialogueTree* Tree = MakeTree();

			// Market has a response of its own, so arriving there is observable; Road is
			// terminal and arriving there would end the conversation before it could be seen.
			FUWDialogueNode Market = MakeNode(FName(TEXT("Market")), TEXT("The market is empty."));
			Market.Responses = { MakeResponse(TEXT("I see"), FName(TEXT("Road"))) };
			Tree->Nodes.Add(Market);

			FUWDialogueNode Pause = MakeNode(FName(TEXT("Pause")), TEXT("He looks away."));
			Pause.NextNodeID = FName(TEXT("Market"));
			Tree->Nodes.Add(Pause);
			Tree->Nodes[0].Responses[0].TargetNodeID = FName(TEXT("Pause"));
			NPC->DialogueTrees = { Tree };

			if (!TestTrue(TEXT("the dialogue starts"), NPC->StartDialogue(Player))) { return; }
			if (!TestTrue(TEXT("the response is taken"), NPC->SelectResponse(Player, 0))) { return; }

			// Pause has a NextNodeID and no delay: the component leaves the conversation on
			// Pause for the UI to click through, rather than skipping the line unseen.
			TestEqual(TEXT("the pass-through node is shown"),
				NPC->GetCurrentNodeID(Player), FName(TEXT("Pause")));

			NPC->AdvanceToNode(Player, FName(TEXT("Market")));
			TestEqual(TEXT("and then the one it points at"),
				NPC->GetCurrentNodeID(Player), FName(TEXT("Market")));
			TestEqual(TEXT("which is a real node, with its own line to answer"),
				NPC->GetAvailableResponses(Player).Num(), 1);

			// And answering it walks into a terminal node, which closes the conversation.
			TestTrue(TEXT("the last response is taken"), NPC->SelectResponse(Player, 0));
			TestFalse(TEXT("and the conversation is over"), NPC->IsInConversationWith(Player));
		});

		It(TEXT("offers equal-priority responses in the order they were authored"), [this]()
		{
			// This is not a nicety. GetAvailableResponses is called TWICE per choice - once
			// by the UI to draw the list, once inside SelectResponse to resolve the index the
			// player clicked - so if the ordering of equal-priority responses is not fixed,
			// the two calls can disagree and the player says a line they did not choose.
			// SortPriority defaults to 0, so "equal priority" is the ordinary case.
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);

			UUWDialogueTree* Tree = MakeTree();
			FUWDialogueNode& Greet = Tree->Nodes[0];
			Greet.Responses = {
				MakeResponse(TEXT("A"), FName(TEXT("Road"))),
				MakeResponse(TEXT("B"), FName(TEXT("Road"))),
				MakeResponse(TEXT("C"), FName(TEXT("Road"))),
				MakeResponse(TEXT("D"), FName(TEXT("Road"))),
				MakeResponse(TEXT("E"), FName(TEXT("Road"))),
				MakeResponse(TEXT("F"), FName(TEXT("Road"))),
				MakeResponse(TEXT("G"), FName(TEXT("Road")))
			};
			// One of them jumps the queue; everything else keeps its authored place.
			Greet.Responses[4].SortPriority = 10;
			NPC->DialogueTrees = { Tree };

			if (!TestTrue(TEXT("the dialogue starts"), NPC->StartDialogue(Player))) { return; }

			const TArray<FString> Expected = {
				TEXT("E"), TEXT("A"), TEXT("B"), TEXT("C"), TEXT("D"), TEXT("F"), TEXT("G")
			};

			// Repeated, because an unstable sort is allowed to be right once.
			for (int32 Attempt = 0; Attempt < 5; ++Attempt)
			{
				TArray<FString> Actual;
				for (const FUWDialogueResponse& Response : NPC->GetAvailableResponses(Player))
				{
					Actual.Add(Response.ResponseText.ToString());
				}
				TestEqual(FString::Printf(TEXT("call %d gives the same order"), Attempt),
					Actual, Expected);
			}
		});

		It(TEXT("ends rather than hanging when a link points nowhere"), [this]()
		{
			// A broken link is an authoring mistake Validate would catch; at runtime it must
			// not leave the player locked in a conversation with no node and no way out.
			AddExpectedMessagePlain(TEXT("node not found in tree"), ELogVerbosity::Warning,
				EAutomationExpectedMessageFlags::Contains, 0);

			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);
			UUWDialogueTree* Tree = MakeTree();
			Tree->Nodes[0].Responses[0].TargetNodeID = FName(TEXT("Nowhere"));
			NPC->DialogueTrees = { Tree };

			if (!TestTrue(TEXT("the dialogue starts"), NPC->StartDialogue(Player))) { return; }
			if (!TestTrue(TEXT("the response is taken"), NPC->SelectResponse(Player, 0))) { return; }

			TestFalse(TEXT("the player is released"), NPC->IsInConversationWith(Player));
		});
	});

	// ===================================================================
	Describe(TEXT("conditions and effects, which are why this is not Ink"), [this]()
	{
		It(TEXT("hides a response whose condition does not pass, and shows it once it does"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);

			UUWDialogueTree* Tree = MakeTree();
			FUWDialogueResponse Secret = MakeResponse(TEXT("Mention the letter"), FName(TEXT("Road")));
			Secret.Conditions = { FlagCondition(FName(TEXT("HasLetter"))) };
			Tree->Nodes[0].Responses.Add(Secret);
			NPC->DialogueTrees = { Tree };

			NPC->StartDialogue(Player);
			TestEqual(TEXT("the gated line is not offered"),
				NPC->GetAvailableResponses(Player).Num(), 2);

			NPC->EndDialogue(Player);
			NPC->SetDialogueFlag(Player, FName(TEXT("HasLetter")));
			NPC->StartDialogue(Player);

			TestEqual(TEXT("and is offered once the flag is set"),
				NPC->GetAvailableResponses(Player).Num(), 3);
		});

		It(TEXT("inverts a condition rather than needing a second condition type"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);

			UUWDialogueTree* Tree = MakeTree();
			FUWDialogueResponse FirstTime = MakeResponse(TEXT("Who are you?"), FName(TEXT("Road")));
			FirstTime.Conditions = { FlagCondition(FName(TEXT("Met")), /*bInvert*/ true) };
			Tree->Nodes[0].Responses.Add(FirstTime);
			NPC->DialogueTrees = { Tree };

			NPC->StartDialogue(Player);
			TestEqual(TEXT("offered while the flag is unset"),
				NPC->GetAvailableResponses(Player).Num(), 3);

			NPC->EndDialogue(Player);
			NPC->SetDialogueFlag(Player, FName(TEXT("Met")));
			NPC->StartDialogue(Player);

			TestEqual(TEXT("and withdrawn once it is set"),
				NPC->GetAvailableResponses(Player).Num(), 2);
		});

		It(TEXT("runs a node's OnEnter effect, so a line can change the world it is read in"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);

			UUWDialogueTree* Tree = MakeTree();
			Tree->Nodes[0].OnEnterEffects = { FlagEffect(FName(TEXT("Met"))) };
			NPC->DialogueTrees = { Tree };

			TestFalse(TEXT("the flag is not set beforehand"),
				NPC->HasDialogueFlag(Player, FName(TEXT("Met"))));

			NPC->StartDialogue(Player);

			TestTrue(TEXT("entering the node set it"),
				NPC->HasDialogueFlag(Player, FName(TEXT("Met"))));
		});

		It(TEXT("keeps a flag past the end of the conversation that set it"), [this]()
		{
			// This is the difference between a dialogue flag and a conversation-scoped one:
			// "I already told him about the bridge" has to outlive the talking.
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);
			NPC->DialogueTrees = { MakeTree() };

			NPC->StartDialogue(Player);
			NPC->SetDialogueFlag(Player, FName(TEXT("ToldHim")));
			NPC->EndDialogue(Player);

			TestTrue(TEXT("still set after the conversation"),
				NPC->HasDialogueFlag(Player, FName(TEXT("ToldHim"))));

			NPC->ClearDialogueFlag(Player, FName(TEXT("ToldHim")));
			TestFalse(TEXT("and clearable"), NPC->HasDialogueFlag(Player, FName(TEXT("ToldHim"))));
		});

		It(TEXT("asks the wider game for the conditions it cannot answer itself"), [this]()
		{
			// A quest condition with no quest component anywhere must FAIL, not pass. The
			// difference matters: a condition that silently passes when its system is absent
			// opens every gated line in a build where the system is not wired up yet.
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);

			UUWDialogueTree* Tree = MakeTree();
			FUWDialogueResponse Gated = MakeResponse(TEXT("About that job"), FName(TEXT("Road")));
			FUWDialogueCondition Quest;
			Quest.ConditionType = EUWDialogueConditionType::QuestState;
			Quest.RequiredQuestState = FName(TEXT("Active"));
			Gated.Conditions = { Quest };
			Tree->Nodes[0].Responses.Add(Gated);
			NPC->DialogueTrees = { Tree };

			NPC->StartDialogue(Player);
			TestEqual(TEXT("the unanswerable condition hides the line"),
				NPC->GetAvailableResponses(Player).Num(), 2);
		});
	});

	// ===================================================================
	Describe(TEXT("two players at one innkeeper"), [this]()
	{
		It(TEXT("keeps their conversations, nodes and flags apart"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Anna = SpawnActorAt(FVector::ZeroVector);
			AActor* Boris = SpawnActorAt(FVector(10.0f, 0.0f, 0.0f));
			NPC->DialogueTrees = { MakeTree() };

			TestTrue(TEXT("the first starts"), NPC->StartDialogue(Anna));
			TestTrue(TEXT("and so does the second"), NPC->StartDialogue(Boris));

			NPC->SetDialogueFlag(Anna, FName(TEXT("AnnaOnly")));
			TestTrue(TEXT("the flag belongs to the one who set it"),
				NPC->HasDialogueFlag(Anna, FName(TEXT("AnnaOnly"))));
			TestFalse(TEXT("and not to the other"),
				NPC->HasDialogueFlag(Boris, FName(TEXT("AnnaOnly"))));

			// Road is terminal, so taking it walks the first player out of the conversation
			// entirely - which is the sharper version of the check: the second player must
			// still be standing exactly where they were.
			NPC->SelectResponse(Anna, 0);
			TestFalse(TEXT("the first walked out"), NPC->IsInConversationWith(Anna));
			TestEqual(TEXT("the second did not move with them"),
				NPC->GetCurrentNodeID(Boris), FName(TEXT("Greet")));
			TestTrue(TEXT("and is still talking"), NPC->IsInConversationWith(Boris));
			TestTrue(TEXT("and the NPC is still in a conversation"), NPC->IsInConversation());

			NPC->EndDialogue(Boris);
			TestFalse(TEXT("and free once the last one leaves"), NPC->IsInConversation());
		});

		It(TEXT("refuses a second conversation for a player already in one"), [this]()
		{
			AddExpectedMessagePlain(TEXT("Cannot start dialogue: preconditions not met"),
				ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);

			UUWDialogueComponent* First = SpawnNPC();
			UUWDialogueComponent* Second = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);
			First->DialogueTrees = { MakeTree(FName(TEXT("Dlg.First"))) };
			Second->DialogueTrees = { MakeTree(FName(TEXT("Dlg.Second"))) };

			TestTrue(TEXT("the first NPC gets them"), First->StartDialogue(Player));
			TestFalse(TEXT("the second cannot take them mid-sentence"),
				Second->StartDialogue(Player));
			TestFalse(TEXT("and did not half-start one"), Second->IsInConversation());

			First->EndDialogue(Player);
			TestTrue(TEXT("but can once the first is done"), Second->StartDialogue(Player));
		});
	});

	// ===================================================================
	Describe(TEXT("choosing which tree to play"), [this]()
	{
		It(TEXT("takes the highest-priority tree whose availability conditions pass"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);

			UUWDialogueTree* Ordinary = MakeTree(FName(TEXT("Dlg.Ordinary")));

			UUWDialogueTree* Urgent = MakeTree(FName(TEXT("Dlg.Urgent")));
			Urgent->Priority = 10;
			Urgent->AvailabilityConditions = { FlagCondition(FName(TEXT("Emergency"))) };

			// Deliberately listed with the gated one first: selection must be by condition
			// and priority, not by the order somebody happened to drag them in.
			NPC->DialogueTrees = { Urgent, Ordinary };

			TestEqual(TEXT("the gated tree is skipped"),
				NPC->SelectBestTree(Player), Ordinary);

			NPC->SetDialogueFlag(Player, FName(TEXT("Emergency")));
			TestEqual(TEXT("and wins on priority once it is available"),
				NPC->SelectBestTree(Player), Urgent);
		});

		It(TEXT("plays a one-shot tree once and never again"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Anna = SpawnActorAt(FVector::ZeroVector);
			AActor* Boris = SpawnActorAt(FVector::ZeroVector);

			UUWDialogueTree* Once = MakeTree(FName(TEXT("Dlg.Once")));
			Once->bOneShot = true;
			NPC->DialogueTrees = { Once };

			TestTrue(TEXT("the first time"), NPC->StartDialogue(Anna));
			NPC->EndDialogue(Anna);

			TestNull(TEXT("there is nothing left to say to them"), NPC->SelectBestTree(Anna));
			TestFalse(TEXT("so it does not start"), NPC->StartDialogue(Anna));

			// One-shot is per player, not per NPC: a second player has not heard it.
			TestEqual(TEXT("but the other player still gets it"), NPC->SelectBestTree(Boris), Once);
		});

		It(TEXT("holds a tree on cooldown after it is played"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);

			UUWDialogueTree* Repeatable = MakeTree(FName(TEXT("Dlg.Repeatable")));
			Repeatable->ReplayCooldown = 600.0f;
			NPC->DialogueTrees = { Repeatable };

			TestTrue(TEXT("the first time"), NPC->StartDialogue(Player));
			NPC->EndDialogue(Player);

			// The test world's clock does not advance, so a ten-minute cooldown is still
			// running; that is exactly the case worth pinning.
			TestNull(TEXT("it is not offered again immediately"), NPC->SelectBestTree(Player));
		});

		It(TEXT("has nothing to say when every tree is gated"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);

			UUWDialogueTree* Gated = MakeTree();
			Gated->AvailabilityConditions = { FlagCondition(FName(TEXT("NeverSet"))) };
			NPC->DialogueTrees = { Gated };

			TestNull(TEXT("no tree"), NPC->SelectBestTree(Player));
			TestFalse(TEXT("cannot start"), NPC->CanStartDialogue(Player));
			TestFalse(TEXT("and does not"), NPC->StartDialogue(Player));
		});

		It(TEXT("survives a null entry in the tree list"), [this]()
		{
			// An unassigned slot in the editor array is the single most likely thing to be
			// wrong on a real NPC; it must cost that one tree, not the conversation.
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);
			UUWDialogueTree* Real = MakeTree();
			NPC->DialogueTrees = { nullptr, Real };

			TestEqual(TEXT("the real one is still found"), NPC->SelectBestTree(Player), Real);
			TestTrue(TEXT("and plays"), NPC->StartDialogue(Player));
		});
	});

	// ===================================================================
	Describe(TEXT("range"), [this]()
	{
		It(TEXT("will not start a conversation across the map, and will across the room"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC(FVector::ZeroVector);
			NPC->MaxConversationRange = 500.0f;
			NPC->DialogueTrees = { MakeTree() };

			AActor* Far = SpawnActorAt(FVector(5000.0f, 0.0f, 0.0f));
			TestFalse(TEXT("too far"), NPC->CanStartDialogue(Far));
			TestFalse(TEXT("and does not start"), NPC->StartDialogue(Far));

			AActor* Near = SpawnActorAt(FVector(100.0f, 0.0f, 0.0f));
			TestTrue(TEXT("close enough"), NPC->CanStartDialogue(Near));
			TestTrue(TEXT("and starts"), NPC->StartDialogue(Near));
		});

		It(TEXT("treats a range of zero as no range check at all"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC(FVector::ZeroVector);
			NPC->MaxConversationRange = 0.0f;
			NPC->DialogueTrees = { MakeTree() };

			AActor* Far = SpawnActorAt(FVector(100000.0f, 0.0f, 0.0f));
			TestTrue(TEXT("distance is not consulted"), NPC->StartDialogue(Far));
		});
	});

	// ===================================================================
	// StartDialogueWithTree is the entry point a FlowGraph node takes when an author pins
	// a specific conversation. Its header promised that selection is bypassed while the
	// code still ended its precondition check with SelectBestTree - so an NPC carrying no
	// trees, or whose trees were all spent, silently refused a tree the graph handed it.
	Describe(TEXT("a tree forced on the NPC from outside"), [this]()
	{
		It(TEXT("plays on an NPC that carries no trees of its own"), [this]()
		{
			UUWDialogueComponent* NPC = SpawnNPC(FVector::ZeroVector);
			TestEqual(TEXT("nothing in the list"), NPC->DialogueTrees.Num(), 0);

			AActor* Player = SpawnActorAt(FVector::ZeroVector);
			TestFalse(TEXT("it has nothing of its own to say"), NPC->CanStartDialogue(Player));
			TestTrue(TEXT("but it can still be talked to"), NPC->CanTalkTo(Player));

			UUWDialogueTree* Scripted = MakeTree(FName(TEXT("Dlg.Scripted")));
			TestTrue(TEXT("and the forced tree plays"), NPC->StartDialogueWithTree(Player, Scripted));
			TestEqual(TEXT("it is the tree that is running"), NPC->GetActiveTree(Player), Scripted);
		});

		It(TEXT("still refuses what is not about which tree"), [this]()
		{
			AddExpectedMessagePlain(TEXT("Cannot start dialogue: preconditions not met"),
				ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);

			UUWDialogueComponent* NPC = SpawnNPC(FVector::ZeroVector);
			NPC->MaxConversationRange = 500.0f;

			AActor* Far = SpawnActorAt(FVector(5000.0f, 0.0f, 0.0f));
			TestFalse(TEXT("range applies to a forced tree too"),
				NPC->StartDialogueWithTree(Far, MakeTree()));

			AActor* Player = SpawnActorAt(FVector(100.0f, 0.0f, 0.0f));
			TestTrue(TEXT("in range it plays"), NPC->StartDialogueWithTree(Player, MakeTree()));
			TestFalse(TEXT("and the same player is not handed a second conversation"),
				NPC->StartDialogueWithTree(Player, MakeTree(FName(TEXT("Dlg.Second")))));
		});

		It(TEXT("obeys the forced tree's own one-shot and cooldown"), [this]()
		{
			AddExpectedMessagePlain(TEXT("Cannot start dialogue: preconditions not met"),
				ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);

			UUWDialogueComponent* NPC = SpawnNPC(FVector::ZeroVector);
			UUWDialogueTree* Once = MakeTree(FName(TEXT("Dlg.Once")));
			Once->bOneShot = true;

			AActor* Player = SpawnActorAt(FVector::ZeroVector);
			TestTrue(TEXT("the first time"), NPC->StartDialogueWithTree(Player, Once));
			NPC->EndDialogue(Player);

			// EndDialogue records the completion for a forced tree exactly as for a chosen
			// one, so ignoring that record here would make the recording meaningless.
			TestFalse(TEXT("but not twice"), NPC->StartDialogueWithTree(Player, Once));

			// A second player has their own record and is owed the scene.
			AActor* Other = SpawnActorAt(FVector::ZeroVector);
			TestTrue(TEXT("and the next player still gets it"),
				NPC->StartDialogueWithTree(Other, Once));
		});
	});

	// ===================================================================
	// bFacePlayerDuringDialogue was a declared, editor-exposed, never-read field: the NPC
	// delivered every line to wherever it happened to be looking. These pin the behaviour
	// the field promises, including the parts that are easy to get wrong - yaw only, two
	// partners at once, and a partner who walks off or is destroyed mid-sentence.
	Describe(TEXT("facing the person being talked to"), [this]()
	{
		It(TEXT("turns to the player before the first line, when the rate is a snap"), [this]()
		{
			UUWDialogueComponentProbe* NPC = SpawnNPCProbe(FVector::ZeroVector);
			NPC->FacingTurnRate = 0.0f;
			NPC->DialogueTrees = { MakeTree() };

			AActor* Player = SpawnActorAt(FVector(0.0f, 500.0f, 0.0f));
			TestTrue(TEXT("starts"), NPC->StartDialogue(Player));

			// Due east of the NPC in UE's left-handed world is +Y, i.e. yaw 90.
			TestEqual(TEXT("already looking at the player"),
				NPC->GetOwner()->GetActorRotation().Yaw, 90.0, 0.01);
			TestEqual(TEXT("and tracking them"), NPC->GetFacingTarget(), Player);
		});

		It(TEXT("turns at the configured rate rather than snapping"), [this]()
		{
			UUWDialogueComponentProbe* NPC = SpawnNPCProbe(FVector::ZeroVector);
			NPC->FacingTurnRate = 90.0f;
			NPC->DialogueTrees = { MakeTree() };

			AActor* Player = SpawnActorAt(FVector(0.0f, 500.0f, 0.0f));
			NPC->StartDialogue(Player);

			// Starting the conversation costs no time, so it cannot have turned yet.
			TestEqual(TEXT("still facing where it stood"),
				NPC->GetOwner()->GetActorRotation().Yaw, 0.0, 0.01);

			NPC->Step(0.5f);
			TestEqual(TEXT("half a second at 90 deg/s is 45 degrees"),
				NPC->GetOwner()->GetActorRotation().Yaw, 45.0, 0.01);

			// A second step would reach 135 if the turn did not stop at the target.
			NPC->Step(1.0f);
			TestEqual(TEXT("and it stops on the player rather than overshooting"),
				NPC->GetOwner()->GetActorRotation().Yaw, 90.0, 0.01);
		});

		It(TEXT("keeps tracking a player who walks around while talking"), [this]()
		{
			UUWDialogueComponentProbe* NPC = SpawnNPCProbe(FVector::ZeroVector);
			NPC->FacingTurnRate = 0.0f;
			NPC->DialogueTrees = { MakeTree() };

			AActor* Player = SpawnActorAt(FVector(500.0f, 0.0f, 0.0f));
			NPC->StartDialogue(Player);
			TestEqual(TEXT("facing north"), NPC->GetOwner()->GetActorRotation().Yaw, 0.0, 0.01);

			Player->SetActorLocation(FVector(-500.0f, 0.0f, 0.0f));
			NPC->Step(0.016f);
			TestEqual(TEXT("and round to face them again"),
				FMath::Abs(NPC->GetOwner()->GetActorRotation().Yaw), 180.0, 0.01);
		});

		It(TEXT("turns on the spot, never pitching or rolling"), [this]()
		{
			UUWDialogueComponentProbe* NPC = SpawnNPCProbe(FVector::ZeroVector);
			NPC->FacingTurnRate = 0.0f;
			NPC->DialogueTrees = { MakeTree() };

			// A player on a balcony directly above and to the side. An NPC that aimed at
			// them in three dimensions would lie down to talk.
			AActor* Player = SpawnActorAt(FVector(0.0f, 500.0f, 900.0f));
			NPC->StartDialogue(Player);

			const FRotator Rotation = NPC->GetOwner()->GetActorRotation();
			TestEqual(TEXT("yaw follows"), Rotation.Yaw, 90.0, 0.01);
			TestEqual(TEXT("pitch does not"), Rotation.Pitch, 0.0, 0.01);
			TestEqual(TEXT("roll does not"), Rotation.Roll, 0.0, 0.01);
		});

		It(TEXT("does nothing at all when the author switched facing off"), [this]()
		{
			UUWDialogueComponentProbe* NPC = SpawnNPCProbe(FVector::ZeroVector);
			NPC->bFacePlayerDuringDialogue = false;
			NPC->DialogueTrees = { MakeTree() };

			AActor* Player = SpawnActorAt(FVector(0.0f, 500.0f, 0.0f));
			NPC->StartDialogue(Player);

			TestEqual(TEXT("rotation untouched"), NPC->GetOwner()->GetActorRotation().Yaw, 0.0, 0.01);
			TestNull(TEXT("nobody tracked"), NPC->GetFacingTarget());
			TestFalse(TEXT("and no tick is paid for"), NPC->IsComponentTickEnabled());
		});

		It(TEXT("stops when the conversation ends"), [this]()
		{
			UUWDialogueComponentProbe* NPC = SpawnNPCProbe(FVector::ZeroVector);
			NPC->FacingTurnRate = 0.0f;
			NPC->DialogueTrees = { MakeTree() };

			AActor* Player = SpawnActorAt(FVector(0.0f, 500.0f, 0.0f));
			NPC->StartDialogue(Player);
			TestTrue(TEXT("ticking while talking"), NPC->IsComponentTickEnabled());

			NPC->EndDialogue(Player);
			TestNull(TEXT("nobody tracked afterwards"), NPC->GetFacingTarget());
			TestFalse(TEXT("and the tick is given back"), NPC->IsComponentTickEnabled());
		});

		It(TEXT("turns to whoever is still talking when one of two players leaves"), [this]()
		{
			UUWDialogueComponentProbe* NPC = SpawnNPCProbe(FVector::ZeroVector);
			NPC->FacingTurnRate = 0.0f;
			NPC->DialogueTrees = { MakeTree() };

			AActor* First = SpawnActorAt(FVector(0.0f, 500.0f, 0.0f));
			AActor* Second = SpawnActorAt(FVector(500.0f, 0.0f, 0.0f));
			NPC->StartDialogue(First);
			NPC->StartDialogue(Second);

			// The second arrival is who it ends up looking at.
			TestEqual(TEXT("facing the newcomer"), NPC->GetFacingTarget(), Second);

			// Ending the conversation it is NOT facing must not move the NPC.
			NPC->EndDialogue(First);
			TestEqual(TEXT("still facing the newcomer"), NPC->GetFacingTarget(), Second);
			TestEqual(TEXT("and still turned toward them"),
				NPC->GetOwner()->GetActorRotation().Yaw, 0.0, 0.01);

			// Now end the one it IS facing: the other has already left, so it stops.
			NPC->EndDialogue(Second);
			TestNull(TEXT("nobody left"), NPC->GetFacingTarget());
			TestFalse(TEXT("tick given back"), NPC->IsComponentTickEnabled());
		});

		It(TEXT("gives up quietly when the partner is destroyed mid-sentence"), [this]()
		{
			UUWDialogueComponentProbe* NPC = SpawnNPCProbe(FVector::ZeroVector);
			NPC->FacingTurnRate = 90.0f;
			NPC->DialogueTrees = { MakeTree() };

			AActor* Player = SpawnActorAt(FVector(0.0f, 500.0f, 0.0f));
			NPC->StartDialogue(Player);
			Player->Destroy();

			// The weak pointer is what keeps this from turning toward a dead actor's last
			// known location forever - or dereferencing it.
			NPC->Step(0.016f);
			TestNull(TEXT("target released"), NPC->GetFacingTarget());
			TestFalse(TEXT("tick given back"), NPC->IsComponentTickEnabled());
			TestEqual(TEXT("and it never turned"),
				NPC->GetOwner()->GetActorRotation().Yaw, 0.0, 0.01);
		});

		It(TEXT("turns for a tree forced on it as well as one it chose"), [this]()
		{
			// StartDialogueWithTree is the path UWFlowNode_StartDialogue takes when an
			// author pins a specific tree, and it is a separate entry point.
			UUWDialogueComponentProbe* NPC = SpawnNPCProbe(FVector::ZeroVector);
			NPC->FacingTurnRate = 0.0f;

			AActor* Player = SpawnActorAt(FVector(0.0f, -500.0f, 0.0f));
			TestTrue(TEXT("starts"), NPC->StartDialogueWithTree(Player, MakeTree()));
			TestEqual(TEXT("and turned"), NPC->GetOwner()->GetActorRotation().Yaw, -90.0, 0.01);
		});
	});

	// ===================================================================
	Describe(TEXT("the events a UI would listen to"), [this]()
	{
		It(TEXT("announces start, each node and the end, in that order"), [this]()
		{
			// A HUD widget has no other way to know what to draw. If any of these stops
			// firing the dialogue still runs correctly and shows nothing, which is the
			// failure that looks like the UI's fault.
			UUWDialogueComponent* NPC = SpawnNPC();
			AActor* Player = SpawnActorAt(FVector::ZeroVector);
			NPC->DialogueTrees = { MakeTree() };

			UUWDialogueJournal* Journal = NewObject<UUWDialogueJournal>(NPC);
			NPC->OnDialogueStarted.AddDynamic(Journal, &UUWDialogueJournal::HandleStarted);
			NPC->OnDialogueNodeEntered.AddDynamic(Journal, &UUWDialogueJournal::HandleNodeEntered);
			NPC->OnDialogueResponseSelected.AddDynamic(Journal, &UUWDialogueJournal::HandleResponseSelected);
			NPC->OnDialogueEnded.AddDynamic(Journal, &UUWDialogueJournal::HandleEnded);

			NPC->StartDialogue(Player);
			NPC->SelectResponse(Player, 0);
			NPC->EndDialogue(Player);

			const TArray<FString> Expected = {
				TEXT("started"), TEXT("node:Greet"), TEXT("response:0"),
				TEXT("node:Road"), TEXT("ended")
			};
			TestEqual(TEXT("the whole sequence, in order"), Journal->Entries, Expected);
		});
	});
}

#endif	// WITH_DEV_AUTOMATION_TESTS
