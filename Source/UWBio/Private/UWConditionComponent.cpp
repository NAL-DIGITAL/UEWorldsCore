// Copyright NALWorlds Team. All Rights Reserved.

#include "UWConditionComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#include "Core/UWGameplayMessageSubsystem.h"
#include "Core/UWSimulationTags.h"

UUWConditionComponent::UUWConditionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWConditionComponent::BeginPlay()
{
	Super::BeginPlay();

	// Server drives condition progression; clients receive replicated state.
	if (GetOwnerRole() == ROLE_Authority)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(
				UpdateTimer,
				this,
				&UUWConditionComponent::UpdateConditions,
				1.0f,
				true);
		}
	}
}

void UUWConditionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimer);
	}

	Super::EndPlay(EndPlayReason);
}

void UUWConditionComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWConditionComponent, ActiveConditions);
}

void UUWConditionComponent::AddCondition(UUWConditionDef* Def, float InitialSeverity, FGameplayTag BodyPart)
{
	if (!Def || !Def->ConditionTag.IsValid())
	{
		return;
	}

	// Only the authority mutates state; clients observe via replication.
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	const float ClampedInitial = FMath::Clamp(InitialSeverity, 0.0f, Def->MaxSeverity);

	// If condition is already present (and body part matches), accumulate severity instead.
	for (FUWActiveCondition& Existing : ActiveConditions)
	{
		if (Existing.ConditionTag == Def->ConditionTag && Existing.BodyPartTag == BodyPart)
		{
			const float NewSeverity = FMath::Clamp(Existing.Severity + ClampedInitial, 0.0f, Def->MaxSeverity);
			const int32 OldStage = Existing.ActiveStageIndex;
			const int32 NewStage = Def->GetStageIndexForSeverity(NewSeverity);

			Existing.Severity = NewSeverity;
			Existing.ActiveStageIndex = NewStage;

			if (OldStage != NewStage)
			{
				OnStageChanged.Broadcast(Existing.ConditionTag, OldStage, NewStage);
			}
			OnConditionAdded.Broadcast(Existing.ConditionTag, NewSeverity);
			BroadcastConditionApplied(Existing);
			return;
		}
	}

	FUWActiveCondition NewEntry;
	NewEntry.Def = Def;
	NewEntry.ConditionTag = Def->ConditionTag;
	NewEntry.Severity = ClampedInitial;
	NewEntry.ElapsedHours = 0.0f;
	NewEntry.BodyPartTag = BodyPart.IsValid() ? BodyPart : Def->BodyPartTag;
	NewEntry.ActiveStageIndex = Def->GetStageIndexForSeverity(ClampedInitial);

	ActiveConditions.Add(NewEntry);

	if (NewEntry.ActiveStageIndex != -1)
	{
		OnStageChanged.Broadcast(NewEntry.ConditionTag, -1, NewEntry.ActiveStageIndex);
	}
	OnConditionAdded.Broadcast(NewEntry.ConditionTag, NewEntry.Severity);
	BroadcastConditionApplied(NewEntry);
}

void UUWConditionComponent::RemoveCondition(FGameplayTag ConditionTag)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	for (int32 i = 0; i < ActiveConditions.Num(); ++i)
	{
		if (ActiveConditions[i].ConditionTag == ConditionTag)
		{
			ActiveConditions.RemoveAt(i);
			OnConditionRemoved.Broadcast(ConditionTag);
			return;
		}
	}
}

void UUWConditionComponent::ModifyConditionSeverity(FGameplayTag ConditionTag, float Delta)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	for (FUWActiveCondition& Condition : ActiveConditions)
	{
		if (Condition.ConditionTag != ConditionTag)
		{
			continue;
		}

		UUWConditionDef* Def = Condition.Def.Get();
		if (!Def)
		{
			Def = Condition.Def.LoadSynchronous();
		}

		const float MaxSev = Def ? Def->MaxSeverity : 1.0f;
		const float NewSeverity = FMath::Clamp(Condition.Severity + Delta, 0.0f, MaxSev);

		const int32 OldStage = Condition.ActiveStageIndex;
		const int32 NewStage = Def ? Def->GetStageIndexForSeverity(NewSeverity) : OldStage;

		Condition.Severity = NewSeverity;
		Condition.ActiveStageIndex = NewStage;

		if (OldStage != NewStage)
		{
			OnStageChanged.Broadcast(Condition.ConditionTag, OldStage, NewStage);
		}
		return;
	}
}

bool UUWConditionComponent::HasCondition(FGameplayTag ConditionTag) const
{
	for (const FUWActiveCondition& Condition : ActiveConditions)
	{
		if (Condition.ConditionTag == ConditionTag)
		{
			return true;
		}
	}
	return false;
}

float UUWConditionComponent::GetConditionSeverity(FGameplayTag ConditionTag) const
{
	for (const FUWActiveCondition& Condition : ActiveConditions)
	{
		if (Condition.ConditionTag == ConditionTag)
		{
			return Condition.Severity;
		}
	}
	return 0.0f;
}

void UUWConditionComponent::GetActiveConditions(TArray<FUWActiveCondition>& OutConditions) const
{
	OutConditions = ActiveConditions;
}

void UUWConditionComponent::UpdateConditions()
{
	if (GetOwnerRole() != ROLE_Authority || ActiveConditions.Num() == 0)
	{
		return;
	}

	// 1 Hz tick → advance one real-time second.
	constexpr float DeltaSecondsReal = 1.0f;
	const float SafeDayDuration = FMath::Max(GameDayDurationSec, 1.0f);
	const float DeltaDays = DeltaSecondsReal / SafeDayDuration;
	const float DeltaHours = DeltaDays * 24.0f;

	// Walk back-to-front so we can remove naturally-healed entries safely.
	for (int32 i = ActiveConditions.Num() - 1; i >= 0; --i)
	{
		FUWActiveCondition& Condition = ActiveConditions[i];

		UUWConditionDef* Def = Condition.Def.Get();
		if (!Def)
		{
			Def = Condition.Def.LoadSynchronous();
		}
		if (!Def)
		{
			continue;
		}

		Condition.ElapsedHours += DeltaHours;

		const float NetPerDay = Def->SeverityPerDay - Def->SeverityHealPerDay;
		if (!FMath::IsNearlyZero(NetPerDay))
		{
			const float OldSeverity = Condition.Severity;
			const float NewSeverity = FMath::Clamp(OldSeverity + NetPerDay * DeltaDays, 0.0f, Def->MaxSeverity);

			if (!FMath::IsNearlyEqual(OldSeverity, NewSeverity))
			{
				const int32 OldStage = Condition.ActiveStageIndex;
				const int32 NewStage = Def->GetStageIndexForSeverity(NewSeverity);

				Condition.Severity = NewSeverity;
				Condition.ActiveStageIndex = NewStage;

				if (OldStage != NewStage)
				{
					OnStageChanged.Broadcast(Condition.ConditionTag, OldStage, NewStage);
				}
			}
		}

		// Healed below zero → drop from list.
		if (Condition.Severity <= 0.0f && Def->SeverityHealPerDay > 0.0f)
		{
			const FGameplayTag RemovedTag = Condition.ConditionTag;
			ActiveConditions.RemoveAt(i);
			OnConditionRemoved.Broadcast(RemovedTag);
		}
	}
}

void UUWConditionComponent::BroadcastConditionApplied(const FUWActiveCondition& Condition) const
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	UUWGameplayMessageSubsystem* Bus = UUWGameplayMessageSubsystem::Get(Owner);
	if (!Bus)
	{
		return;
	}

	FUWGameplayMessage Msg;
	Msg.Channel = UWTags::Event_ConditionApplied;
	Msg.Source = Owner;
	Msg.Target = Owner;
	Msg.Value = Condition.Severity;
	Msg.Location = Owner->GetActorLocation();
	Msg.ContextTags.AddTag(Condition.ConditionTag);
	if (Condition.BodyPartTag.IsValid())
	{
		Msg.ContextTags.AddTag(Condition.BodyPartTag);
	}

	Bus->BroadcastMessage(UWTags::Event_ConditionApplied, Msg);
}
