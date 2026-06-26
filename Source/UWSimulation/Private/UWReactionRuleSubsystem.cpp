// Copyright NALWorlds Team. All Rights Reserved.

#include "UWReactionRuleSubsystem.h"
#include "UWContagionSubsystem.h"
#include "UWSimulationSettings.h"
#include "UWSimulationCsvHelper.h"
#include "UWSimulationTypes.h"

#include "Engine/World.h"
#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "GameplayCueManager.h"
#include "GameplayCueInterface.h"
#include "GameplayTagContainer.h"
#include "GameplayTagsManager.h"

#include "Core/UWSimulationTags.h"

// ThermoForge is now a hard public dependency of UWSimulation (see Build.cs).
#include "ThermoForgeSubsystem.h"

namespace UWReactionRule_Internal
{
	static float SafeQueryThermoForge(UWorld* World, const FVector& Location)
	{
		if (!World)
		{
			return 20.0f;
		}
		UThermoForgeSubsystem* Sub = World->GetSubsystem<UThermoForgeSubsystem>();
		if (!Sub)
		{
			return 20.0f;
		}
		return Sub->ComputeCurrentTemperatureAt(Location, /*bWinter*/ false, /*TimeHours*/ 12.0f, /*WeatherAlpha01*/ 0.5f);
	}
} // namespace

void UUWReactionRuleSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Auto-load the project-wide default reaction table if configured. Load before
	// SubscribeToMessages so the index is populated by the time the first event lands.
	if (const UUWSimulationSettings* Settings = UUWSimulationSettings::Get())
	{
		if (Settings->bAutoLoadTablesOnInit)
		{
			UDataTable* Loaded = nullptr;
			if (Settings->DefaultReactionTable.IsValid())
			{
				Loaded = Cast<UDataTable>(Settings->DefaultReactionTable.TryLoad());
			}
			if (!Loaded && !Settings->ReactionCsvPath.IsEmpty())
			{
				Loaded = FUWSimulationCsvHelper::CreateTransientTableFromCsv(
					Settings->ReactionCsvPath,
					FUWReactionDef::StaticStruct(),
					this);
			}
			if (Loaded)
			{
				LoadReactionsFromTable(Loaded);
			}
		}
	}

	SubscribeToMessages();
}

void UUWReactionRuleSubsystem::Deinitialize()
{
	UnsubscribeFromMessages();
	AllReactions.Reset();
	EventIndex.Reset();
	Super::Deinitialize();
}

void UUWReactionRuleSubsystem::SubscribeToMessages()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!UGameplayMessageSubsystem::HasInstance(World))
	{
		return;
	}

	UGameplayMessageSubsystem& Msg = UGameplayMessageSubsystem::Get(World);

	// Subscribe to UW.Event root via partial match so all child events are caught.
	const FGameplayTag RootEvent = UGameplayTagsManager::Get().RequestGameplayTag(FName(TEXT("UW.Event")), /*ErrorIfNotFound=*/false);
	if (RootEvent.IsValid())
	{
		FGameplayMessageListenerHandle Handle = Msg.RegisterListener<FUWReactionMessage>(
			RootEvent,
			[this](FGameplayTag ActualTag, const FUWReactionMessage& Payload)
			{
				OnReactionMessage(ActualTag, Payload);
			},
			EGameplayMessageMatch::PartialMatch);
		ListenerHandles.Add(Handle);
	}
	else
	{
		// Fall back to explicitly subscribing to each known UW.Event.* tag we ship.
		const TArray<FGameplayTag> Known = {
			UWTags::Event_Damage,
			UWTags::Event_Death,
			UWTags::Event_GiftGiven,
			UWTags::Event_RuleBroken,
			UWTags::Event_PhaseTransition,
			UWTags::Event_PhaseTransition_Melt,
			UWTags::Event_PhaseTransition_Freeze,
			UWTags::Event_PhaseTransition_Ignite,
			UWTags::Event_PhaseTransition_Vaporize,
			UWTags::Event_ItemTaken,
			UWTags::Event_NPCMet,
			UWTags::Event_CrimeCommitted,
			UWTags::Event_KindActPerformed,
			UWTags::Event_Contact,
			UWTags::Event_NeedCritical,
			UWTags::Event_ConditionApplied,
			UWTags::Event_ReactionFired,
			UWTags::Event_DialogueSpoken,
		};
		for (const FGameplayTag& T : Known)
		{
			if (!T.IsValid())
			{
				continue;
			}
			FGameplayMessageListenerHandle Handle = Msg.RegisterListener<FUWReactionMessage>(
				T,
				[this](FGameplayTag ActualTag, const FUWReactionMessage& Payload)
				{
					OnReactionMessage(ActualTag, Payload);
				},
				EGameplayMessageMatch::ExactMatch);
			ListenerHandles.Add(Handle);
		}
	}
}

void UUWReactionRuleSubsystem::UnsubscribeFromMessages()
{
	UWorld* World = GetWorld();
	if (!World || !UGameplayMessageSubsystem::HasInstance(World))
	{
		ListenerHandles.Reset();
		return;
	}

	UGameplayMessageSubsystem& Msg = UGameplayMessageSubsystem::Get(World);
	for (FGameplayMessageListenerHandle& Handle : ListenerHandles)
	{
		if (Handle.IsValid())
		{
			Msg.UnregisterListener(Handle);
		}
	}
	ListenerHandles.Reset();
}

void UUWReactionRuleSubsystem::LoadReactionsFromTable(UDataTable* ReactionTable)
{
	if (!ReactionTable)
	{
		return;
	}

	if (ReactionTable->GetRowStruct() != FUWReactionDef::StaticStruct())
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWReactionRuleSubsystem::LoadReactionsFromTable: table %s is not FUWReactionDef"),
			*ReactionTable->GetName());
		return;
	}

	TArray<FUWReactionDef*> Rows;
	ReactionTable->GetAllRows<FUWReactionDef>(TEXT("UWReactionRuleSubsystem"), Rows);

	for (FUWReactionDef* Row : Rows)
	{
		if (!Row || !Row->TriggerEventTag.IsValid())
		{
			continue;
		}
		AllReactions.Add(*Row);
	}

	RebuildIndex();
}

void UUWReactionRuleSubsystem::RegisterReaction(const FUWReactionDef& Def)
{
	if (!Def.TriggerEventTag.IsValid())
	{
		return;
	}
	AllReactions.Add(Def);

	// Incremental index update.
	const int32 NewIdx = AllReactions.Num() - 1;
	FUWReactionIndexBucket& Bucket = EventIndex.FindOrAdd(Def.TriggerEventTag);
	Bucket.Indices.Add(NewIdx);
}

void UUWReactionRuleSubsystem::RebuildIndex()
{
	EventIndex.Reset();
	for (int32 Idx = 0; Idx < AllReactions.Num(); ++Idx)
	{
		const FUWReactionDef& Def = AllReactions[Idx];
		if (!Def.TriggerEventTag.IsValid())
		{
			continue;
		}
		FUWReactionIndexBucket& Bucket = EventIndex.FindOrAdd(Def.TriggerEventTag);
		Bucket.Indices.Add(Idx);
	}
}

void UUWReactionRuleSubsystem::GetReactionsForEvent(FGameplayTag EventTag, TArray<FUWReactionDef>& OutDefs) const
{
	OutDefs.Reset();
	if (const FUWReactionIndexBucket* Bucket = EventIndex.Find(EventTag))
	{
		OutDefs.Reserve(Bucket->Indices.Num());
		for (int32 Idx : Bucket->Indices)
		{
			if (AllReactions.IsValidIndex(Idx))
			{
				OutDefs.Add(AllReactions[Idx]);
			}
		}
	}
}

void UUWReactionRuleSubsystem::TriggerEvent(FGameplayTag EventTag, AActor* Source, AActor* Target, const FVector& Location)
{
	if (!EventTag.IsValid())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Server-authoritative.
	if (World->GetNetMode() == NM_Client)
	{
		return;
	}

	const FUWReactionIndexBucket* Bucket = EventIndex.Find(EventTag);
	if (!Bucket || Bucket->Indices.Num() == 0)
	{
		return;
	}

	for (int32 Idx : Bucket->Indices)
	{
		if (!AllReactions.IsValidIndex(Idx))
		{
			continue;
		}
		const FUWReactionDef& Def = AllReactions[Idx];

		if (!EvaluatePreconditions(Def, Source, Target, Location))
		{
			continue;
		}

		if (Def.Chance < 1.0f && FMath::FRand() >= Def.Chance)
		{
			continue;
		}

		ApplyReaction(Def, Source, Target, Location);
	}
}

void UUWReactionRuleSubsystem::OnReactionMessage(FGameplayTag EventTag, const FUWReactionMessage& Message)
{
	// Avoid feedback loop: do not react to our own ReactionFired rebroadcasts.
	// MUST be the first check so depth bookkeeping never observes the noop frame.
	if (EventTag == UWTags::Event_ReactionFired)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (World->GetNetMode() == NM_Client)
	{
		return;
	}

	// Recursion depth cap — rules that trigger rules that trigger rules etc.
	// 4 levels is plenty for a chained chemical/social cascade; deeper almost
	// always indicates a misauthored rule pair (A→B→A).
	static thread_local int32 ReactionDepth = 0;
	constexpr int32 MaxReactionDepth = 4;
	if (ReactionDepth >= MaxReactionDepth)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UWReaction] Recursion depth cap (%d) hit for event %s — dropping"),
			MaxReactionDepth, *EventTag.ToString());
		return;
	}
	TGuardValue<int32> DepthGuard(ReactionDepth, ReactionDepth + 1);

	AActor* Src = Message.Source.Get();
	AActor* Tgt = Message.Target.Get();
	const FVector Loc = Message.Location.IsNearlyZero() && Src ? Src->GetActorLocation() : Message.Location;

	TriggerEvent(EventTag, Src, Tgt, Loc);
}

bool UUWReactionRuleSubsystem::EvaluatePreconditions(const FUWReactionDef& Def, AActor* Source, AActor* Target, const FVector& Loc) const
{
	// Source query
	if (!Def.SourceQuery.IsEmpty())
	{
		FGameplayTagContainer SrcTags;
		if (Source)
		{
			if (UAbilitySystemComponent* ASC = Source->FindComponentByClass<UAbilitySystemComponent>())
			{
				ASC->GetOwnedGameplayTags(SrcTags);
			}
		}
		if (!Def.SourceQuery.Matches(SrcTags))
		{
			return false;
		}
	}

	// Target query
	if (!Def.TargetQuery.IsEmpty())
	{
		FGameplayTagContainer TgtTags;
		if (Target)
		{
			if (UAbilitySystemComponent* ASC = Target->FindComponentByClass<UAbilitySystemComponent>())
			{
				ASC->GetOwnedGameplayTags(TgtTags);
			}
		}
		if (!Def.TargetQuery.Matches(TgtTags))
		{
			return false;
		}
	}

	// Environment query — currently no environment provider; pass empty container.
	if (!Def.EnvironmentQuery.IsEmpty())
	{
		FGameplayTagContainer EnvTags;
		if (!Def.EnvironmentQuery.Matches(EnvTags))
		{
			return false;
		}
	}

	// Temperature gate.
	const bool bTempGated = (Def.MinTempC > -10000.f) || (Def.MaxTempC < 10000.f);
	if (bTempGated)
	{
		const float TempC = QueryTemperatureAt(Loc);
		if (TempC < Def.MinTempC || TempC > Def.MaxTempC)
		{
			return false;
		}
	}

	return true;
}

void UUWReactionRuleSubsystem::ApplyReaction(const FUWReactionDef& Def, AActor* Source, AActor* Target, const FVector& Loc)
{
	auto ApplyEffectsTo = [](AActor* Target, const TArray<TSoftClassPtr<UGameplayEffect>>& Effects, AActor* Instigator)
	{
		if (!Target || Effects.Num() == 0)
		{
			return;
		}

		UAbilitySystemComponent* ASC = Target->FindComponentByClass<UAbilitySystemComponent>();
		if (!ASC)
		{
			return;
		}

		for (const TSoftClassPtr<UGameplayEffect>& EffectPtr : Effects)
		{
			if (EffectPtr.IsNull())
			{
				continue;
			}
			UClass* EffectClass = EffectPtr.LoadSynchronous();
			if (!EffectClass)
			{
				continue;
			}
			UGameplayEffect* EffectCDO = Cast<UGameplayEffect>(EffectClass->GetDefaultObject());
			if (!EffectCDO)
			{
				continue;
			}

			FGameplayEffectContextHandle Ctx = ASC->MakeEffectContext();
			Ctx.AddInstigator(Instigator ? Instigator : Target, Instigator ? Instigator : Target);
			ASC->ApplyGameplayEffectToSelf(EffectCDO, 1.0f, Ctx);
		}
	};

	ApplyEffectsTo(Source, Def.SourceEffects, Source);
	ApplyEffectsTo(Target, Def.TargetEffects, Source);

	// Tag replacements via ASC.
	auto ReplaceTagsOn = [](AActor* Actor, const FGameplayTag& From, const FGameplayTag& To)
	{
		if (!Actor)
		{
			return;
		}
		UAbilitySystemComponent* ASC = Actor->FindComponentByClass<UAbilitySystemComponent>();
		if (!ASC)
		{
			return;
		}
		if (From.IsValid())
		{
			ASC->RemoveLooseGameplayTag(From);
		}
		if (To.IsValid())
		{
			ASC->AddLooseGameplayTag(To);
		}
	};

	ReplaceTagsOn(Source, Def.SourceTagReplaceFrom, Def.SourceTagReplaceTo);
	ReplaceTagsOn(Target, Def.TargetTagReplaceFrom, Def.TargetTagReplaceTo);

	// Broadcast visual cue if specified.
	if (Def.VisualCueTag.IsValid())
	{
		UAbilitySystemComponent* CueASC = nullptr;
		if (Source)
		{
			CueASC = Source->FindComponentByClass<UAbilitySystemComponent>();
		}
		if (!CueASC && Target)
		{
			CueASC = Target->FindComponentByClass<UAbilitySystemComponent>();
		}
		if (CueASC)
		{
			FGameplayCueParameters Params;
			Params.Location = Loc;
			Params.Instigator = Source;
			Params.EffectCauser = Source ? Source : Target;
			CueASC->ExecuteGameplayCue(Def.VisualCueTag, Params);
		}
	}

	// Witness appraisal — decoupled via UW.Event.ReactionFired rebroadcast.
	if (Def.WitnessRadiusCm > 0.f && Def.AppraisalGoalTag.IsValid())
	{
		BroadcastWitnessAppraisal(Def, Source, Target, Loc);
	}

	// Sprint 2 — contagion ignition bridge.
	// If the reaction's VisualCueTag is actually a child of UW.Contagion
	// (a small overload of the field, intentional for data-driven chains)
	// and the appraisal is strongly negative-or-strongly-positive, ignite
	// that contagion payload at the reaction location. This is what wires
	// "witnessed murder spreads panic" and "crime witnessed spreads rumor"
	// from data alone — no per-event subsystem code needed.
	if (Def.VisualCueTag.IsValid())
	{
		static const FGameplayTag ContagionRoot =
			UGameplayTagsManager::Get().RequestGameplayTag(FName(TEXT("UW.Contagion")), /*ErrorIfNotFound=*/false);

		const bool bIsContagionTag = ContagionRoot.IsValid() &&
			Def.VisualCueTag.MatchesTag(ContagionRoot);

		// Only auto-ignite when the appraisal magnitude clears a bar — this
		// keeps every Contact reaction with a contagion-tagged cue from
		// spamming the propagator.
		const bool bSignificant = FMath::Abs(Def.AppraisalCongruence) >= 0.5f;

		if (bIsContagionTag && bSignificant)
		{
			if (UWorld* IgniteWorld = GetWorld())
			{
				if (UUWContagionSubsystem* ContagionSub = IgniteWorld->GetSubsystem<UUWContagionSubsystem>())
				{
					ContagionSub->IgniteContagion(Def.VisualCueTag, Loc, /*InitialStrength=*/1.0f);
				}
			}
		}
	}
}

void UUWReactionRuleSubsystem::BroadcastWitnessAppraisal(const FUWReactionDef& Def, AActor* Source, AActor* Target, const FVector& Loc)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (!UGameplayMessageSubsystem::HasInstance(World))
	{
		return;
	}

	UGameplayMessageSubsystem& Msg = UGameplayMessageSubsystem::Get(World);

	FUWReactionMessage Payload;
	Payload.Source = Source;
	Payload.Target = Target;
	Payload.EventTag = UWTags::Event_ReactionFired;
	Payload.Location = Loc;

	// Explicit OCC appraisal fields — Magnitude is no longer overloaded as
	// signed-delta-likelihood. We keep Magnitude as overall intensity (|ΔL|)
	// for backward compatibility with consumers that only read intensity.
	Payload.DeltaLikelihood = Def.AppraisalLikelihood;
	Payload.Congruence      = Def.AppraisalCongruence;
	Payload.GoalTag         = Def.AppraisalGoalTag;
	Payload.Magnitude       = FMath::Abs(Def.AppraisalLikelihood);

	// Pack appraisal goal + trigger info into context tags so legacy emotion
	// components (that scan ContextTags for UW.Goal.*) continue to work.
	if (Def.AppraisalGoalTag.IsValid())
	{
		Payload.ContextTags.AddTag(Def.AppraisalGoalTag);
	}
	if (Def.TriggerEventTag.IsValid())
	{
		Payload.ContextTags.AddTag(Def.TriggerEventTag);
	}

	Msg.BroadcastMessage(UWTags::Event_ReactionFired, Payload);
}

float UUWReactionRuleSubsystem::QueryTemperatureAt(const FVector& Location) const
{
	return UWReactionRule_Internal::SafeQueryThermoForge(GetWorld(), Location);
}
