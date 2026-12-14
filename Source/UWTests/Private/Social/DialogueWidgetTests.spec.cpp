// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWDialogueWidget - the UWCommonUI half of the wiring the owner asked for on 2026-09-08.
//
// ── What a dialogue UI can get wrong ──
//
// Not the drawing; that is Blueprint's. What C++ decides is: which events reach the UI and
// in what order, what list a click refers to, and whether a click that arrives late is
// allowed through. The last one is the reason this widget is more than a pass-through:
// UUWDialogueComponent::SelectResponse resolves an INDEX at click time, so a list that
// changed between the draw and the click quietly turns the player's choice into a different
// line. The widget keeps the list it drew and checks.
//
// The tests below therefore read the widget's own record of what it told the UI, rather
// than any rendered state - there is no Slate here, and none is needed.

#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Dialogue/UWDialogueComponent.h"
#include "Dialogue/UWDialogueSubsystem.h"
#include "Dialogue/UWDialogueTree.h"
#include "Dialogue/UWDialogueTypes.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include "UWDialogueWidgetTestDoubles.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWDialogueWidgetSpec, "UEWorlds.Social.DialogueWidget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;
	AActor* NPC = nullptr;
	UUWDialogueComponent* Dialogue = nullptr;
	AActor* Player = nullptr;

	AActor* SpawnBareActor()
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
		}
		return Actor;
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

	/**
	 *   Greet  "What do you need?"  [Work]    -> Work   (has a response of its own)
	 *                               [Nothing] -> Bye    (terminal)
	 *   Work   "There is always work."        [Fine] -> Bye
	 *   Bye    "Mind how you go."             (terminal)
	 *   Aside  "He mutters something."        NextNodeID -> Bye, no responses
	 */
	UUWDialogueTree* MakeTree()
	{
		UUWDialogueTree* Tree = NewObject<UUWDialogueTree>(TestWorld);
		Tree->DialogueID = FName(TEXT("Dlg.Innkeeper"));
		Tree->EntryNodeIDs = { FName(TEXT("Greet")) };

		FUWDialogueNode Greet;
		Greet.NodeID = FName(TEXT("Greet"));
		Greet.DialogueText = FText::FromString(TEXT("What do you need?"));
		Greet.Responses = {
			MakeResponse(TEXT("Work"), FName(TEXT("Work"))),
			MakeResponse(TEXT("Nothing"), FName(TEXT("Bye")))
		};

		FUWDialogueNode Work;
		Work.NodeID = FName(TEXT("Work"));
		Work.DialogueText = FText::FromString(TEXT("There is always work."));
		Work.Responses = { MakeResponse(TEXT("Fine"), FName(TEXT("Bye"))) };

		FUWDialogueNode Bye;
		Bye.NodeID = FName(TEXT("Bye"));
		Bye.DialogueText = FText::FromString(TEXT("Mind how you go."));

		FUWDialogueNode Aside;
		Aside.NodeID = FName(TEXT("Aside"));
		Aside.DialogueText = FText::FromString(TEXT("He mutters something."));
		Aside.NextNodeID = FName(TEXT("Bye"));

		Tree->Nodes = { Greet, Work, Bye, Aside };
		return Tree;
	}

	UUWDialogueWidgetProbe* MakeWidget()
	{
		return NewObject<UUWDialogueWidgetProbe>(TestWorld);
	}

END_DEFINE_SPEC(FUWDialogueWidgetSpec)

void FUWDialogueWidgetSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestWorld)
		{
			return;
		}

		NPC = SpawnBareActor();
		Dialogue = NewObject<UUWDialogueComponent>(NPC);
		Dialogue->MaxConversationRange = 0.0f;
		Dialogue->DialogueTrees = { MakeTree() };
		Dialogue->RegisterComponent();

		Player = SpawnBareActor();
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
	Describe(TEXT("binding"), [this]()
	{
		It(TEXT("draws the line at once when it opens onto a conversation already running"), [this]()
		{
			// The ordinary case: the UI is shown BECAUSE the dialogue started, so the first
			// event has already been broadcast by the time the widget exists. A widget that
			// waited for the next one would show an empty box on a one-line greeting.
			TestTrue(TEXT("the conversation is running"), Dialogue->StartDialogue(Player));

			UUWDialogueWidgetProbe* Widget = MakeWidget();
			Widget->BindToDialogueComponent(Dialogue, Player);

			const TArray<FString> Expected = { TEXT("opened"), TEXT("line:Greet") };
			TestEqual(TEXT("it opened and drew the current line"), Widget->Events, Expected);
			TestEqual(TEXT("with both responses"), Widget->LastDrawnResponses.Num(), 2);
		});

		It(TEXT("stays quiet until a conversation starts when it opens onto nothing"), [this]()
		{
			UUWDialogueWidgetProbe* Widget = MakeWidget();
			Widget->BindToDialogueComponent(Dialogue, Player);
			TestEqual(TEXT("nothing to draw yet"), Widget->Events.Num(), 0);

			TestTrue(TEXT("now it starts"), Dialogue->StartDialogue(Player));

			// The same two events, in the same order, as binding onto a running conversation.
			// The component broadcasts started AND node-entered for the entry node, so the
			// widget must draw on exactly one of them or the UI rebuilds its buttons twice.
			const TArray<FString> Expected = { TEXT("opened"), TEXT("line:Greet") };
			TestEqual(TEXT("and the widget catches it, drawing once"), Widget->Events, Expected);
		});

		It(TEXT("finds the conversation for itself when asked to"), [this]()
		{
			UUWDialogueWidgetProbe* Idle = MakeWidget();
			TestFalse(TEXT("nothing to bind to yet"), Idle->BindToActiveConversation(Player));
			TestNull(TEXT("so it bound to nothing"), Idle->GetBoundDialogueComponent());

			TestTrue(TEXT("the conversation starts"), Dialogue->StartDialogue(Player));

			UUWDialogueWidgetProbe* Widget = MakeWidget();
			TestTrue(TEXT("now it finds the partner"), Widget->BindToActiveConversation(Player));
			TestEqual(TEXT("the right one"), Widget->GetBoundDialogueComponent(), Dialogue);
			TestEqual(TEXT("and the right player"), Widget->GetBoundPlayerActor(), Player);
			TestEqual(TEXT("and drew the line"), Widget->Count(TEXT("line:")), 1);
		});

		It(TEXT("hears nothing more once unbound"), [this]()
		{
			// A widget still subscribed after it is closed keeps reacting to a conversation
			// nobody can see, and its Blueprint keeps building response buttons for it.
			Dialogue->StartDialogue(Player);
			UUWDialogueWidgetProbe* Widget = MakeWidget();
			Widget->BindToDialogueComponent(Dialogue, Player);
			const int32 Before = Widget->Events.Num();

			Widget->UnbindFromDialogueComponent();
			TestNull(TEXT("no component"), Widget->GetBoundDialogueComponent());
			TestEqual(TEXT("and the drawn list is dropped"), Widget->GetDisplayedResponses().Num(), 0);

			Dialogue->SelectResponse(Player, 0);
			Dialogue->EndDialogue(Player);
			TestEqual(TEXT("nothing arrived after unbinding"), Widget->Events.Num(), Before);
		});

		It(TEXT("ignores a conversation that is not the one it is showing"), [this]()
		{
			// One NPC, two players, two widgets. Events carry the player they are about, and
			// a widget that does not check would redraw itself with the other player's line.
			AActor* Other = SpawnBareActor();

			UUWDialogueWidgetProbe* Widget = MakeWidget();
			Widget->BindToDialogueComponent(Dialogue, Player);

			TestTrue(TEXT("the other player starts talking"), Dialogue->StartDialogue(Other));
			TestEqual(TEXT("our widget drew nothing"), Widget->Events.Num(), 0);

			Dialogue->SelectResponse(Other, 0);
			Dialogue->EndDialogue(Other);
			TestEqual(TEXT("and still nothing"), Widget->Events.Num(), 0);

			TestTrue(TEXT("but our player's conversation does reach it"),
				Dialogue->StartDialogue(Player));
			TestEqual(TEXT("opened"), Widget->Count(TEXT("opened")), 1);
		});

		It(TEXT("refuses to bind to half a conversation"), [this]()
		{
			UUWDialogueWidgetProbe* Widget = MakeWidget();

			Widget->BindToDialogueComponent(nullptr, Player);
			TestNull(TEXT("no component, no binding"), Widget->GetBoundDialogueComponent());

			Widget->BindToDialogueComponent(Dialogue, nullptr);
			TestNull(TEXT("no player, no binding"), Widget->GetBoundDialogueComponent());

			TestFalse(TEXT("and BindToActiveConversation refuses a null player"),
				Widget->BindToActiveConversation(nullptr));
		});
	});

	// ===================================================================
	Describe(TEXT("following the conversation"), [this]()
	{
		It(TEXT("redraws on every line and reports the end exactly once"), [this]()
		{
			Dialogue->StartDialogue(Player);
			UUWDialogueWidgetProbe* Widget = MakeWidget();
			Widget->BindToDialogueComponent(Dialogue, Player);

			TestTrue(TEXT("the player asks about work"), Widget->SelectDisplayedResponse(0));
			TestTrue(TEXT("and then agrees"), Widget->SelectDisplayedResponse(0));

			// Bye is terminal, so the second choice both draws a line and closes the box.
			const TArray<FString> Expected = {
				TEXT("opened"), TEXT("line:Greet"), TEXT("line:Work"),
				TEXT("line:Bye"), TEXT("closed")
			};
			TestEqual(TEXT("the whole sequence"), Widget->Events, Expected);
			TestEqual(TEXT("and there is nothing left to draw"),
				Widget->GetDisplayedResponses().Num(), 0);
		});

		It(TEXT("hands the UI the same list an index will be resolved against"), [this]()
		{
			Dialogue->StartDialogue(Player);
			UUWDialogueWidgetProbe* Widget = MakeWidget();
			Widget->BindToDialogueComponent(Dialogue, Player);

			TestEqual(TEXT("two responses were drawn"), Widget->LastDrawnResponses.Num(), 2);
			TestEqual(TEXT("and the widget kept the same list"),
				Widget->GetDisplayedResponses().Num(), Widget->LastDrawnResponses.Num());
			TestEqual(TEXT("in the authored order"),
				Widget->GetDisplayedResponses()[0].ResponseText.ToString(), FString(TEXT("Work")));

			TestTrue(TEXT("position 1 is taken"), Widget->SelectDisplayedResponse(1));
			// "Nothing" leads to Bye, which is terminal: the right line was taken.
			TestFalse(TEXT("the conversation is over"), Dialogue->IsInConversationWith(Player));
		});

		It(TEXT("refuses an index that was never on the list"), [this]()
		{
			Dialogue->StartDialogue(Player);
			UUWDialogueWidgetProbe* Widget = MakeWidget();
			Widget->BindToDialogueComponent(Dialogue, Player);

			TestFalse(TEXT("past the end"), Widget->SelectDisplayedResponse(2));
			TestFalse(TEXT("negative"), Widget->SelectDisplayedResponse(-1));
			TestEqual(TEXT("nothing moved"), Dialogue->GetCurrentNodeID(Player), FName(TEXT("Greet")));
			TestEqual(TEXT("and no stale click was reported - this was simply invalid"),
				Widget->Count(TEXT("stale:")), 0);
		});

		It(TEXT("refuses everything when it is not bound"), [this]()
		{
			UUWDialogueWidgetProbe* Widget = MakeWidget();
			TestFalse(TEXT("select"), Widget->SelectDisplayedResponse(0));
			TestFalse(TEXT("advance"), Widget->AdvanceLine());

			FUWDialogueNode Node;
			TestFalse(TEXT("no current line"), Widget->GetCurrentLine(Node));

			Widget->EndDialogue();	// must not crash
			TestEqual(TEXT("and it drew nothing"), Widget->Events.Num(), 0);
		});
	});

	// ===================================================================
	Describe(TEXT("a click that arrives late"), [this]()
	{
		It(TEXT("is refused, and the UI is refreshed instead of acting on it"), [this]()
		{
			// The case the snapshot exists for. The player is shown three responses; before
			// the click lands, something clears the flag the third one was gated on, so the
			// live list is shorter. Passing the index straight through would send position 2
			// to a list that no longer has one - or worse, to a different line at that spot.
			UUWDialogueTree* Tree = Dialogue->DialogueTrees[0];
			FUWDialogueResponse Secret = MakeResponse(TEXT("About the letter"), FName(TEXT("Work")));
			Secret.Conditions = { FlagCondition(FName(TEXT("HasLetter"))) };
			Tree->Nodes[0].Responses.Insert(Secret, 0);

			Dialogue->SetDialogueFlag(Player, FName(TEXT("HasLetter")));
			Dialogue->StartDialogue(Player);

			UUWDialogueWidgetProbe* Widget = MakeWidget();
			Widget->BindToDialogueComponent(Dialogue, Player);
			TestEqual(TEXT("three responses were drawn"), Widget->GetDisplayedResponses().Num(), 3);
			TestEqual(TEXT("the gated one first"),
				Widget->GetDisplayedResponses()[0].ResponseText.ToString(),
				FString(TEXT("About the letter")));

			// The world moves while the player is reading.
			Dialogue->ClearDialogueFlag(Player, FName(TEXT("HasLetter")));

			TestFalse(TEXT("the click is refused"), Widget->SelectDisplayedResponse(0));
			TestEqual(TEXT("and reported as stale"), Widget->Count(TEXT("stale:")), 1);
			TestEqual(TEXT("the conversation did not move"),
				Dialogue->GetCurrentNodeID(Player), FName(TEXT("Greet")));

			// The refresh happens before the rejection is announced, so a UI that redraws in
			// its handler sees the new list rather than the one that was just refused.
			TestEqual(TEXT("the widget now holds the shorter list"),
				Widget->GetDisplayedResponses().Num(), 2);
			TestTrue(TEXT("and a click on the refreshed list works"),
				Widget->SelectDisplayedResponse(0));
			TestEqual(TEXT("landing on the line it now names"),
				Dialogue->GetCurrentNodeID(Player), FName(TEXT("Work")));
		});

		It(TEXT("lets a click through when the list only grew below it"), [this]()
		{
			// Not every change invalidates a click. If the response at the clicked position
			// is still the same choice, the player still gets what they pointed at - refusing
			// here would be a UI that flickers for no reason the player can see.
			UUWDialogueTree* Tree = Dialogue->DialogueTrees[0];
			FUWDialogueResponse Late = MakeResponse(TEXT("One more thing"), FName(TEXT("Bye")));
			Late.Conditions = { FlagCondition(FName(TEXT("Remembered"))) };
			Tree->Nodes[0].Responses.Add(Late);

			Dialogue->StartDialogue(Player);
			UUWDialogueWidgetProbe* Widget = MakeWidget();
			Widget->BindToDialogueComponent(Dialogue, Player);
			TestEqual(TEXT("two responses drawn"), Widget->GetDisplayedResponses().Num(), 2);

			Dialogue->SetDialogueFlag(Player, FName(TEXT("Remembered")));

			TestTrue(TEXT("position 0 is unchanged, so the click stands"),
				Widget->SelectDisplayedResponse(0));
			TestEqual(TEXT("no stale report"), Widget->Count(TEXT("stale:")), 0);
			TestEqual(TEXT("and it went where it said"),
				Dialogue->GetCurrentNodeID(Player), FName(TEXT("Work")));
		});
	});

	// ===================================================================
	Describe(TEXT("continuing past a line with no choices"), [this]()
	{
		It(TEXT("advances a narration line to the one it points at"), [this]()
		{
			Dialogue->StartDialogue(Player);
			UUWDialogueWidgetProbe* Widget = MakeWidget();
			Widget->BindToDialogueComponent(Dialogue, Player);

			Dialogue->AdvanceToNode(Player, FName(TEXT("Aside")));
			TestEqual(TEXT("the aside is shown"), Dialogue->GetCurrentNodeID(Player), FName(TEXT("Aside")));
			TestEqual(TEXT("with nothing to answer"), Widget->GetDisplayedResponses().Num(), 0);

			TestTrue(TEXT("the player clicks on"), Widget->AdvanceLine());
			// Aside points at Bye, which is terminal, so continuing ends the conversation.
			TestFalse(TEXT("and it ends"), Dialogue->IsInConversationWith(Player));
			TestEqual(TEXT("closed once"), Widget->Count(TEXT("closed")), 1);
		});

		It(TEXT("will not skip a line that has choices"), [this]()
		{
			// Advancing here would take Greet's NextNodeID - which is None - and end the
			// conversation, throwing away the choice the player was being offered.
			Dialogue->StartDialogue(Player);
			UUWDialogueWidgetProbe* Widget = MakeWidget();
			Widget->BindToDialogueComponent(Dialogue, Player);

			TestFalse(TEXT("refused"), Widget->AdvanceLine());
			TestEqual(TEXT("and the line is still up"),
				Dialogue->GetCurrentNodeID(Player), FName(TEXT("Greet")));
			TestTrue(TEXT("still talking"), Dialogue->IsInConversationWith(Player));
		});

		It(TEXT("walks out when told to"), [this]()
		{
			Dialogue->StartDialogue(Player);
			UUWDialogueWidgetProbe* Widget = MakeWidget();
			Widget->BindToDialogueComponent(Dialogue, Player);

			Widget->EndDialogue();
			TestFalse(TEXT("over"), Dialogue->IsInConversationWith(Player));
			TestEqual(TEXT("closed once"), Widget->Count(TEXT("closed")), 1);
			TestEqual(TEXT("and nothing is left to draw"), Widget->GetDisplayedResponses().Num(), 0);
		});
	});

	// ===================================================================
	Describe(TEXT("the response entry widget"), [this]()
	{
		It(TEXT("remembers the position it was drawn at, which is what a click reports"), [this]()
		{
			// Two identical lines are legal, so a button cannot be found again by its text.
			UUWDialogueResponseWidgetProbe* Entry = NewObject<UUWDialogueResponseWidgetProbe>(TestWorld);
			TestEqual(TEXT("no position before it is set"), Entry->GetResponseIndex(), INDEX_NONE);

			Entry->SetResponse(MakeResponse(TEXT("Nothing"), FName(TEXT("Bye"))), 1);

			TestEqual(TEXT("the position"), Entry->GetResponseIndex(), 1);
			TestEqual(TEXT("the text"), Entry->GetResponse().ResponseText.ToString(),
				FString(TEXT("Nothing")));
			TestEqual(TEXT("the target"), Entry->GetResponse().TargetNodeID, FName(TEXT("Bye")));
			TestEqual(TEXT("and Blueprint was told once"), Entry->SetCount, 1);
		});
	});
}

#endif	// WITH_DEV_AUTOMATION_TESTS
