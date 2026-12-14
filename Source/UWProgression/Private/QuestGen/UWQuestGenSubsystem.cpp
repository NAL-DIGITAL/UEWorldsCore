// Copyright NALWorlds Team. All Rights Reserved.

#include "QuestGen/UWQuestGenSubsystem.h"

#include "QuestGen/UWQuestGenTags.h"
#include "Quest/UWQuest.h"
#include "Quest/UWQuestComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "QuestGen/UWQuestObjectiveAssembler.h"
#include "Text/UWProceduralText.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"
#include "Math/RandomStream.h"
#include "Misc/Guid.h"

#include <initializer_list>

// =============================================================================
// Helpers
// =============================================================================

namespace
{
	/**
	 * Pick a deterministic element from a TArray using the provided random stream.
	 * Falls back to a Default when the array is empty.
	 */
	template <typename T>
	const T& PickFromArray(const TArray<T>& Arr, FRandomStream& RNG, const T& Default)
	{
		if (Arr.Num() == 0) { return Default; }
		const int32 Index = RNG.RandRange(0, Arr.Num() - 1);
		return Arr[Index];
	}

	FName PickName(const TArray<FName>& Arr, FRandomStream& RNG, FName Fallback)
	{
		if (Arr.Num() == 0) { return Fallback; }
		const int32 Index = RNG.RandRange(0, Arr.Num() - 1);
		return Arr[Index];
	}

	/** Build a deterministic FName ID from a seed and template. */
	FName MakeQuestID(FName TemplateID, int32 Seed)
	{
		// Don't rely on FGuid (non-deterministic) — derive from inputs instead.
		return FName(*FString::Printf(TEXT("Q_%s_%d"), *TemplateID.ToString(), Seed));
	}
}

// =============================================================================
// Lifecycle
// =============================================================================

void UUWQuestGenSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	EnsureExpander();
	BuildDefaultTemplates();
}

void UUWQuestGenSubsystem::EnsureExpander()
{
	if (!Expander)
	{
		Expander = NewObject<UUWProceduralText>(this, TEXT("QuestGenExpander"));
	}
}

void UUWQuestGenSubsystem::Deinitialize()
{
	Expander = nullptr;
	Libraries.Reset();
	DefaultTemplates.Reset();
	Super::Deinitialize();
}

// =============================================================================
// Library management
// =============================================================================

void UUWQuestGenSubsystem::RegisterLibrary(UUWQuestTemplateLibrary* Library)
{
	if (Library && !Libraries.Contains(Library))
	{
		Libraries.Add(Library);
	}
}

void UUWQuestGenSubsystem::LoadGrammars(const TArray<UUWQuestTemplateLibrary*>& InLibraries)
{
	for (UUWQuestTemplateLibrary* Lib : InLibraries)
	{
		RegisterLibrary(Lib);
	}
}

void UUWQuestGenSubsystem::UnregisterLibrary(UUWQuestTemplateLibrary* Library)
{
	Libraries.Remove(Library);
}

TArray<FUWQuestGenTemplate> UUWQuestGenSubsystem::GetAllTemplates() const
{
	TArray<FUWQuestGenTemplate> Out;
	Out.Reserve(DefaultTemplates.Num() * 2);

	for (const TObjectPtr<UUWQuestTemplateLibrary>& Lib : Libraries)
	{
		if (Lib)
		{
			Out.Append(Lib->Templates);
		}
	}
	Out.Append(DefaultTemplates);
	return Out;
}

// =============================================================================
// Template selection
// =============================================================================

bool UUWQuestGenSubsystem::FindTemplateForMotif(FName Motif, FUWQuestGenTemplate& OutTemplate, int32 Seed) const
{
	TArray<FUWQuestGenTemplate> Candidates;
	for (const TObjectPtr<UUWQuestTemplateLibrary>& Lib : Libraries)
	{
		if (!Lib) { continue; }
		Candidates.Append(Lib->GetTemplatesByMotif(Motif));
	}
	if (Candidates.Num() == 0)
	{
		for (const FUWQuestGenTemplate& T : DefaultTemplates)
		{
			if (T.Motif == Motif)
			{
				Candidates.Add(T);
			}
		}
	}

	if (Candidates.Num() == 0)
	{
		return false;
	}

	FRandomStream RNG(Seed != 0 ? Seed : FMath::Rand());
	OutTemplate = Candidates[RNG.RandRange(0, Candidates.Num() - 1)];
	return true;
}

// =============================================================================
// Difficulty
// =============================================================================

FGameplayTag UUWQuestGenSubsystem::PickDifficultyForLevel(int32 PlayerLevel) const
{
	if (PlayerLevel <= 5)   { return UWTags::QuestGenDifficulty_Easy; }
	if (PlayerLevel <= 20)  { return UWTags::QuestGenDifficulty_Normal; }
	if (PlayerLevel <= 50)  { return UWTags::QuestGenDifficulty_Hard; }
	return UWTags::QuestGenDifficulty_Epic;
}

float UUWQuestGenSubsystem::DifficultyMultiplier(const FGameplayTag& DifficultyTag) const
{
	if (DifficultyTag == UWTags::QuestGenDifficulty_Easy)   { return 0.5f; }
	if (DifficultyTag == UWTags::QuestGenDifficulty_Normal) { return 1.0f; }
	if (DifficultyTag == UWTags::QuestGenDifficulty_Hard)   { return 2.0f; }
	if (DifficultyTag == UWTags::QuestGenDifficulty_Epic)   { return 4.0f; }
	return 1.0f;
}

int32 UUWQuestGenSubsystem::ResolveSeed(int32 InSeed) const
{
	return InSeed != 0 ? InSeed : (FMath::Rand() | 1); // ensure non-zero
}

// =============================================================================
// Objective assembly
// =============================================================================

TArray<FUWQuestObjective> UUWQuestGenSubsystem::AssembleObjectives(
	const FUWQuestGenTemplate& Template,
	const FUWQuestGenerationContext& Ctx,
	int32 Count,
	FString& OutPrimaryEntity) const
{
	TArray<FUWQuestObjective> Objectives;

	FRandomStream RNG(ResolveSeed(Ctx.RandomSeed));

	const FName EmptyName;
	const FName EnemyType = PickName(Ctx.AvailableEnemyTypes, RNG, FName(TEXT("Wolf")));
	const FName ItemTag   = PickName(Ctx.AvailableItems,      RNG, FName(TEXT("Herb")));
	const FName Location  = PickName(Ctx.AvailableLocations,  RNG, FName(TEXT("Forest")));

	AActor* TargetNPC = nullptr;
	if (Ctx.AvailableNPCs.Num() > 0)
	{
		const int32 Idx = RNG.RandRange(0, Ctx.AvailableNPCs.Num() - 1);
		TargetNPC = Ctx.AvailableNPCs[Idx].Get();
	}

	const FName Motif = Template.Motif;

	if (Motif == FName(TEXT("Kill")))
	{
		OutPrimaryEntity = EnemyType.ToString();
		Objectives.Add(UUWQuestObjectiveAssembler::BuildKillObjective(EnemyType, Count, FGameplayTag()));
	}
	else if (Motif == FName(TEXT("Gather")))
	{
		OutPrimaryEntity = ItemTag.ToString();
		Objectives.Add(UUWQuestObjectiveAssembler::BuildGatherObjective(ItemTag, Count));
	}
	else if (Motif == FName(TEXT("Deliver")))
	{
		OutPrimaryEntity = ItemTag.ToString();
		Objectives.Add(UUWQuestObjectiveAssembler::BuildDeliverObjective(ItemTag, TargetNPC));
	}
	else if (Motif == FName(TEXT("Escort")))
	{
		OutPrimaryEntity = TargetNPC ? TargetNPC->GetName() : TEXT("the traveler");
		const FVector Start = TargetNPC ? TargetNPC->GetActorLocation() : FVector::ZeroVector;
		const FVector End   = Start + FVector(1500.f, 0.f, 0.f);
		Objectives.Add(UUWQuestObjectiveAssembler::BuildEscortObjective(TargetNPC, Start, End));
	}
	else if (Motif == FName(TEXT("Defend")))
	{
		OutPrimaryEntity = TargetNPC ? TargetNPC->GetName() : TEXT("the outpost");
		Objectives.Add(UUWQuestObjectiveAssembler::BuildDefendObjective(TargetNPC, 60.f + 30.f * Count));
	}
	else if (Motif == FName(TEXT("Investigate")))
	{
		OutPrimaryEntity = Location.ToString();
		Objectives.Add(UUWQuestObjectiveAssembler::BuildInvestigateObjective(TargetNPC));
	}
	else if (Motif == FName(TEXT("Explore")))
	{
		OutPrimaryEntity = Location.ToString();
		const FGameplayTag RegionTag = FGameplayTag::RequestGameplayTag(Location, /*ErrorIfNotFound=*/ false);
		Objectives.Add(UUWQuestObjectiveAssembler::BuildExploreObjective(RegionTag));
	}
	else
	{
		// Fallback: Custom + Gather as a sane default.
		OutPrimaryEntity = ItemTag.ToString();
		Objectives.Add(UUWQuestObjectiveAssembler::BuildGatherObjective(ItemTag, Count));
	}

	return Objectives;
}

// =============================================================================
// Variable binding (Tracery)
// =============================================================================

void UUWQuestGenSubsystem::BindEntityVariables(const FUWQuestGenTemplate& Template, const FUWQuestGenerationContext& Ctx, int32 OutCount) const
{
	if (!Expander) { return; }

	FRandomStream RNG(ResolveSeed(Ctx.RandomSeed));

	const FName EnemyType = PickName(Ctx.AvailableEnemyTypes, RNG, FName(TEXT("Wolf")));
	const FName ItemTag   = PickName(Ctx.AvailableItems,      RNG, FName(TEXT("Herb")));
	const FName Location  = PickName(Ctx.AvailableLocations,  RNG, FName(TEXT("Forest")));

	FString NPCName = TEXT("a stranger");
	if (Ctx.AvailableNPCs.Num() > 0)
	{
		const int32 Idx = RNG.RandRange(0, Ctx.AvailableNPCs.Num() - 1);
		if (AActor* NPC = Ctx.AvailableNPCs[Idx].Get())
		{
			NPCName = NPC->GetName();
		}
	}

	// Tracery `#symbol.modifier#` parses as symbol + modifier(s), so we store
	// variables under their bare slot names. Designers use modifiers
	// (.capitalize, .s, .a) to inflect them.
	Expander->SetVariable(FName(TEXT("enemy")),    EnemyType.ToString());
	Expander->SetVariable(FName(TEXT("item")),     ItemTag.ToString());
	Expander->SetVariable(FName(TEXT("location")), Location.ToString());
	Expander->SetVariable(FName(TEXT("area")),     Location.ToString());
	Expander->SetVariable(FName(TEXT("region")),   Ctx.WorldRegion.IsNone() ? Location.ToString() : Ctx.WorldRegion.ToString());
	Expander->SetVariable(FName(TEXT("npc")),      NPCName);
	Expander->SetVariable(FName(TEXT("count")),    FString::FromInt(OutCount));
}

// =============================================================================
// Generation entrypoints
// =============================================================================

FUWGenQuest UUWQuestGenSubsystem::GenerateQuest(FName Motif, const FUWQuestGenerationContext& Ctx)
{
	FUWGenQuest Empty;

	FUWQuestGenTemplate Template;
	if (!FindTemplateForMotif(Motif, Template, Ctx.RandomSeed))
	{
		return Empty;
	}
	return GenerateQuestFromTemplate(Template, Ctx);
}

FUWGenQuest UUWQuestGenSubsystem::GenerateQuestFromTemplate(const FUWQuestGenTemplate& Template, const FUWQuestGenerationContext& Ctx)
{
	FUWGenQuest Quest;
	if (!Template.IsValid() || !Expander)
	{
		return Quest;
	}

	const int32 Seed = ResolveSeed(Ctx.RandomSeed);
	Expander->Reset();
	Expander->SetRandomSeed(Seed);

	FRandomStream RNG(Seed);
	const int32 MinCount = FMath::Max(1, Template.MinObjectiveCount);
	const int32 MaxCount = FMath::Max(MinCount, Template.MaxObjectiveCount);
	const int32 Count    = RNG.RandRange(MinCount, MaxCount);

	BindEntityVariables(Template, Ctx, Count);

	// Difficulty band: forced > template-default > derived-from-level.
	FGameplayTag DifficultyTag = Ctx.ForcedDifficulty;
	if (!DifficultyTag.IsValid())
	{
		DifficultyTag = Template.DifficultyTag.IsValid() ? Template.DifficultyTag : PickDifficultyForLevel(Ctx.PlayerLevel);
	}
	const float Mult = DifficultyMultiplier(DifficultyTag);

	// Build narrative grammar (use only this template's rules — keeps libraries isolated).
	FUWGrammar Grammar;
	Grammar.GrammarID  = Template.TemplateID;
	Grammar.Rules      = Template.NarrativeGrammar;
	Grammar.StartSymbol = Template.TitleSymbol;

	// Title.
	const FName TitleSym = FName(*Template.TitleSymbol);
	FString Title = Expander->ExpandSymbol(TitleSym, Grammar, /*MaxDepth=*/ 12);
	if (Title.IsEmpty())
	{
		Title = FString::Printf(TEXT("%s Quest"), *Template.Motif.ToString());
	}

	// Description.
	const FName DescSym = FName(*Template.DescriptionSymbol);
	FString Description = Expander->ExpandSymbol(DescSym, Grammar, /*MaxDepth=*/ 16);
	if (Description.IsEmpty())
	{
		Description = FString::Printf(TEXT("Complete the %s objective."), *Template.Motif.ToString());
	}

	// Concrete objectives compatible with FUWQuestObjective.
	FString PrimaryEntity;
	TArray<FUWQuestObjective> Objectives = AssembleObjectives(Template, Ctx, Count, PrimaryEntity);

	// Identity + populate result.
	Quest.QuestID         = MakeQuestID(Template.TemplateID, Seed);
	Quest.TemplateID      = Template.TemplateID;
	Quest.Motif           = Template.Motif;
	Quest.Title           = Title;
	Quest.Description     = Description;
	Quest.Objectives      = MoveTemp(Objectives);
	Quest.DifficultyTag   = DifficultyTag;
	Quest.XPReward        = FMath::RoundToInt(Template.BaseXP * Mult);
	Quest.CurrencyReward  = FMath::RoundToInt(Template.BaseCurrency * Mult);
	Quest.RandomSeed      = Seed;

	// Notify listeners.
	OnQuestGenerated.Broadcast(Quest);

	return Quest;
}

TArray<FUWGenQuest> UUWQuestGenSubsystem::GenerateDailyQuests(int32 Count, const FUWQuestGenerationContext& Ctx)
{
	TArray<FUWGenQuest> Out;
	Out.Reserve(FMath::Max(0, Count));

	static const TArray<FName> MotifCycle = {
		FName(TEXT("Kill")),
		FName(TEXT("Gather")),
		FName(TEXT("Deliver")),
		FName(TEXT("Escort")),
		FName(TEXT("Investigate")),
	};

	int32 SeedRoll = Ctx.RandomSeed != 0 ? Ctx.RandomSeed : (FMath::Rand() | 1);
	for (int32 i = 0; i < Count; ++i)
	{
		FUWQuestGenerationContext PerCtx = Ctx;
		// Each quest gets its own derived seed so they don't all collapse.
		PerCtx.RandomSeed = SeedRoll + i * 7919; // multiply by a prime
		const FName Motif = MotifCycle[i % MotifCycle.Num()];
		FUWGenQuest Q = GenerateQuest(Motif, PerCtx);
		if (Q.IsValid())
		{
			Out.Add(MoveTemp(Q));
		}
	}
	return Out;
}

// =============================================================================
// Active-quest integration
// =============================================================================

namespace
{
	/**
	 * Map the generated difficulty band onto UUWQuest::Difficulty (1..5).
	 * An unrecognised or unset tag reads as Normal rather than as 0 — a quest
	 * with no difficulty is not the same thing as a trivial one.
	 */
}

int32 UUWQuestGenSubsystem::DifficultyFromTag(const FGameplayTag& DifficultyTag)
{
	if (DifficultyTag == UWTags::QuestGenDifficulty_Easy)   { return 1; }
	if (DifficultyTag == UWTags::QuestGenDifficulty_Normal) { return 2; }
	if (DifficultyTag == UWTags::QuestGenDifficulty_Hard)   { return 4; }
	if (DifficultyTag == UWTags::QuestGenDifficulty_Epic)   { return 5; }
	return 2;
}

UUWQuest* UUWQuestGenSubsystem::MakeRuntimeQuest(const FUWGenQuest& Quest, UObject* InOuter)
{
	if (!Quest.IsValid())
	{
		return nullptr;
	}

	UUWQuest* Runtime = NewObject<UUWQuest>(InOuter ? InOuter : GetTransientPackage());
	Runtime->QuestID = Quest.QuestID;
	Runtime->DisplayName = FText::FromString(Quest.Title);
	Runtime->Description = FText::FromString(Quest.Description);
	Runtime->Summary = FText::FromString(Quest.Title);
	Runtime->Objectives = Quest.Objectives;
	Runtime->Category = EUWQuestCategory::Side;
	Runtime->Difficulty = UUWQuestGenSubsystem::DifficultyFromTag(Quest.DifficultyTag);
	Runtime->Rewards.Experience = Quest.XPReward;
	Runtime->Rewards.Currency = Quest.CurrencyReward;
	Runtime->bRequireAllObjectives = true;

	// Carry the motif and the difficulty through as tags so quest UI, FlowGraph
	// conditions and analytics can filter generated quests the same way they
	// filter authored ones.
	if (Quest.DifficultyTag.IsValid())
	{
		Runtime->QuestTags.AddTag(Quest.DifficultyTag);
	}
	if (!Quest.Motif.IsNone())
	{
		const FGameplayTag MotifTag = FGameplayTag::RequestGameplayTag(
			FName(*FString::Printf(TEXT("UW.Quest.Motif.%s"), *Quest.Motif.ToString())),
			/*ErrorIfNotFound=*/ false);
		if (MotifTag.IsValid())
		{
			Runtime->QuestTags.AddTag(MotifTag);
		}
	}

	return Runtime;
}

bool UUWQuestGenSubsystem::InstantiateInQuestComponent(const FUWGenQuest& Quest, UUWQuestComponent* QuestComponent)
{
	if (!QuestComponent)
	{
		return false;
	}

	// Outer the quest to the component: a generated quest is not an asset, and
	// nothing else should keep it alive once the component is gone.
	UUWQuest* Runtime = MakeRuntimeQuest(Quest, QuestComponent);
	if (!Runtime)
	{
		return false;
	}

	return QuestComponent->AcceptQuest(Runtime);
}

bool UUWQuestGenSubsystem::InstantiateInActiveQuest(const FUWGenQuest& Quest)
{
	if (!Quest.IsValid())
	{
		return false;
	}

	// Listeners (AI Editor, save systems, analytics) see the quest whether or
	// not there is a player to hand it to.
	OnQuestGenerated.Broadcast(Quest);

	UUWQuestComponent* QuestComponent = nullptr;
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UWorld* World = GI->GetWorld())
		{
			if (const APlayerController* PC = World->GetFirstPlayerController())
			{
				if (const APawn* Pawn = PC->GetPawn())
				{
					QuestComponent = Pawn->FindComponentByClass<UUWQuestComponent>();
				}
			}
		}
	}

	if (!QuestComponent)
	{
		UE_LOG(LogTemp, Verbose,
			TEXT("[UWQuestGen] Quest '%s' generated but no local quest component to accept it; ")
			TEXT("listeners of OnQuestGenerated were still notified."),
			*Quest.QuestID.ToString());
		return false;
	}

	return InstantiateInQuestComponent(Quest, QuestComponent);
}

// =============================================================================
// Default templates (baked in C++)
// =============================================================================

void UUWQuestGenSubsystem::BuildDefaultTemplates()
{
	DefaultTemplates.Reset();

	auto MakeRule = [](const TCHAR* Sym, std::initializer_list<const TCHAR*> Exp) -> FUWGrammarRule
	{
		FUWGrammarRule Rule;
		Rule.Symbol = FName(Sym);
		for (const TCHAR* E : Exp)
		{
			Rule.Expansions.Add(FString(E));
		}
		return Rule;
	};

	// --- 1. KillEnemies ---------------------------------------------------
	{
		FUWQuestGenTemplate T;
		T.TemplateID = FName(TEXT("KillEnemies"));
		T.Motif      = FName(TEXT("Kill"));
		T.MotifTag   = UWTags::QuestMotif_Kill;
		T.DifficultyTag = UWTags::QuestGenDifficulty_Normal;
		T.RequiredEntities = { FName(TEXT("enemy")), FName(TEXT("count")) };
		T.MinObjectiveCount = 3;
		T.MaxObjectiveCount = 8;
		T.BaseXP = 120;
		T.BaseCurrency = 60;
		T.NarrativeGrammar.Add(MakeRule(TEXT("title"), {
			TEXT("The Hunt for #enemy.s.capitalize#"),
			TEXT("#enemy.capitalize# Cull"),
			TEXT("Cleansing the #region.capitalize#"),
		}));
		T.NarrativeGrammar.Add(MakeRule(TEXT("description"), {
			TEXT("Slay #count# #enemy.s# threatening the #region#."),
			TEXT("Hunt down #count# #enemy.s# and bring back proof of the kill."),
			TEXT("The #enemy.s# have grown bold. Defeat #count# of them."),
		}));
		DefaultTemplates.Add(MoveTemp(T));
	}

	// --- 2. GatherItems ---------------------------------------------------
	{
		FUWQuestGenTemplate T;
		T.TemplateID = FName(TEXT("GatherItems"));
		T.Motif      = FName(TEXT("Gather"));
		T.MotifTag   = UWTags::QuestMotif_Gather;
		T.DifficultyTag = UWTags::QuestGenDifficulty_Easy;
		T.RequiredEntities = { FName(TEXT("item")), FName(TEXT("count")), FName(TEXT("location")) };
		T.MinObjectiveCount = 5;
		T.MaxObjectiveCount = 12;
		T.BaseXP = 80;
		T.BaseCurrency = 40;
		T.NarrativeGrammar.Add(MakeRule(TEXT("title"), {
			TEXT("#item.capitalize# of the #location.capitalize#"),
			TEXT("The #item.capitalize# Gathering"),
			TEXT("A Harvest of #item.s.capitalize#"),
		}));
		T.NarrativeGrammar.Add(MakeRule(TEXT("description"), {
			TEXT("Collect #count# #item.s# from #location#."),
			TEXT("The forge needs #count# #item.s#. Seek them in #location#."),
			TEXT("Gather #count# #item.s# scattered around #location#."),
		}));
		DefaultTemplates.Add(MoveTemp(T));
	}

	// --- 3. DeliverItem ---------------------------------------------------
	{
		FUWQuestGenTemplate T;
		T.TemplateID = FName(TEXT("DeliverItem"));
		T.Motif      = FName(TEXT("Deliver"));
		T.MotifTag   = UWTags::QuestMotif_Deliver;
		T.DifficultyTag = UWTags::QuestGenDifficulty_Easy;
		T.RequiredEntities = { FName(TEXT("item")), FName(TEXT("npc")), FName(TEXT("location")) };
		T.MinObjectiveCount = 1;
		T.MaxObjectiveCount = 1;
		T.BaseXP = 60;
		T.BaseCurrency = 50;
		T.NarrativeGrammar.Add(MakeRule(TEXT("title"), {
			TEXT("Errand for #npc.capitalize#"),
			TEXT("The #item.capitalize# Courier"),
			TEXT("A Package for #location.capitalize#"),
		}));
		T.NarrativeGrammar.Add(MakeRule(TEXT("description"), {
			TEXT("Deliver #item.a# to #npc# in #location#."),
			TEXT("#npc.capitalize# is waiting in #location# for #item.a#."),
			TEXT("Carry #item.a# safely to #npc#."),
		}));
		DefaultTemplates.Add(MoveTemp(T));
	}

	// --- 4. EscortNPC -----------------------------------------------------
	{
		FUWQuestGenTemplate T;
		T.TemplateID = FName(TEXT("EscortNPC"));
		T.Motif      = FName(TEXT("Escort"));
		T.MotifTag   = UWTags::QuestMotif_Escort;
		T.DifficultyTag = UWTags::QuestGenDifficulty_Hard;
		T.RequiredEntities = { FName(TEXT("npc")), FName(TEXT("location")), FName(TEXT("region")) };
		T.MinObjectiveCount = 1;
		T.MaxObjectiveCount = 1;
		T.BaseXP = 200;
		T.BaseCurrency = 120;
		T.NarrativeGrammar.Add(MakeRule(TEXT("title"), {
			TEXT("Safe Passage for #npc.capitalize#"),
			TEXT("The Long Road from #location.capitalize#"),
			TEXT("Guarding #npc.capitalize#"),
		}));
		T.NarrativeGrammar.Add(MakeRule(TEXT("description"), {
			TEXT("Escort #npc# from #location# to #region#. Keep them alive."),
			TEXT("#npc.capitalize# must reach #region# from #location#. The road is dangerous."),
			TEXT("Travel with #npc# from #location# to #region# and ensure they arrive safely."),
		}));
		DefaultTemplates.Add(MoveTemp(T));
	}

	// --- 5. Investigate ---------------------------------------------------
	{
		FUWQuestGenTemplate T;
		T.TemplateID = FName(TEXT("Investigate"));
		T.Motif      = FName(TEXT("Investigate"));
		T.MotifTag   = UWTags::QuestMotif_Investigate;
		T.DifficultyTag = UWTags::QuestGenDifficulty_Normal;
		T.RequiredEntities = { FName(TEXT("location")), FName(TEXT("area")) };
		T.MinObjectiveCount = 1;
		T.MaxObjectiveCount = 3;
		T.BaseXP = 100;
		T.BaseCurrency = 60;
		T.NarrativeGrammar.Add(MakeRule(TEXT("title"), {
			TEXT("Mysteries of #area.capitalize#"),
			TEXT("The #location.capitalize# Investigation"),
			TEXT("Strange Lights over #area.capitalize#"),
		}));
		T.NarrativeGrammar.Add(MakeRule(TEXT("description"), {
			TEXT("Investigate the #location# of #area# and report your findings."),
			TEXT("Rumors speak of trouble in the #location# of #area#. Find the truth."),
			TEXT("Travel to #area# and uncover what haunts the #location#."),
		}));
		DefaultTemplates.Add(MoveTemp(T));
	}
}
