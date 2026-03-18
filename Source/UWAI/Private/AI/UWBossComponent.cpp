// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWBossComponent.h"
#include "AI/UWBossPhaseConfig.h"
#include "AI/UWNPCCombatProfile.h"
#include "AI/UWAISignalSubsystem.h"
#include "AI/UWAIDirectorSubsystem.h"
#include "AI/UWNPCTags.h"
#include "AI/UWSpawnWaveConfig.h"
#include "Animation/AnimInstance.h"

UUWBossComponent::UUWBossComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWBossComponent::InitFromCombatProfile(const UUWNPCCombatProfile* Profile)
{
	if (!Profile)
	{
		return;
	}

	PhaseConfigs = Profile->BossPhases;
	CurrentPhase = 0;
	bTransitioning = false;
}

void UUWBossComponent::OnHealthChanged(float NewHealthPercent)
{
	if (bTransitioning || PhaseConfigs.Num() == 0)
	{
		return;
	}

	// Find the highest phase whose threshold is at or above current HP
	// PhaseConfigs should be ordered by PhaseIndex, thresholds descending
	int32 TargetPhase = CurrentPhase;

	for (int32 i = PhaseConfigs.Num() - 1; i >= 0; --i)
	{
		const UUWBossPhaseConfig* Config = PhaseConfigs[i];
		if (Config && NewHealthPercent <= Config->HealthThreshold && i > TargetPhase)
		{
			TargetPhase = i;
			break;
		}
	}

	if (TargetPhase != CurrentPhase)
	{
		TransitionToPhase(TargetPhase);
	}
}

const UUWBossPhaseConfig* UUWBossComponent::GetCurrentPhaseConfig() const
{
	if (PhaseConfigs.IsValidIndex(CurrentPhase))
	{
		return PhaseConfigs[CurrentPhase];
	}
	return nullptr;
}

TArray<TSubclassOf<UGameplayAbility>> UUWBossComponent::GetCurrentAbilities() const
{
	const UUWBossPhaseConfig* Config = GetCurrentPhaseConfig();
	return Config ? Config->AvailableAbilities : TArray<TSubclassOf<UGameplayAbility>>();
}

bool UUWBossComponent::IsActionDisabled(const FGameplayTag& ActionTag) const
{
	const UUWBossPhaseConfig* Config = GetCurrentPhaseConfig();
	if (Config)
	{
		return Config->DisabledActions.HasTag(ActionTag);
	}
	return false;
}

float UUWBossComponent::GetCurrentAggressionOverride() const
{
	const UUWBossPhaseConfig* Config = GetCurrentPhaseConfig();
	if (Config)
	{
		return Config->AggressionOverride;
	}
	return -1.0f; // No override
}

void UUWBossComponent::TransitionToPhase(int32 NewPhaseIndex)
{
	if (!PhaseConfigs.IsValidIndex(NewPhaseIndex))
	{
		return;
	}

	bTransitioning = true;
	const int32 OldPhase = CurrentPhase;
	CurrentPhase = NewPhaseIndex;

	const UUWBossPhaseConfig* NewConfig = PhaseConfigs[NewPhaseIndex];
	if (!NewConfig)
	{
		bTransitioning = false;
		return;
	}

	// Play transition montage
	if (NewConfig->TransitionMontage)
	{
		if (AActor* Owner = GetOwner())
		{
			if (USkeletalMeshComponent* Mesh = Owner->FindComponentByClass<USkeletalMeshComponent>())
			{
				if (UAnimInstance* AnimInstance = Mesh->GetAnimInstance())
				{
					AnimInstance->Montage_Play(NewConfig->TransitionMontage);
				}
			}
		}
	}

	// Spawn reinforcement wave via Director
	if (NewConfig->SpawnWave)
	{
		if (UUWAIDirectorSubsystem* Director = GetWorld()->GetSubsystem<UUWAIDirectorSubsystem>())
		{
			Director->SpawnWave(NewConfig->SpawnWave, GetOwner()->GetActorLocation());
		}
	}

	// Broadcast BossPhaseChanged signal to nearby NPCs
	if (UUWAISignalSubsystem* SignalBus = GetWorld()->GetSubsystem<UUWAISignalSubsystem>())
	{
		FUWAISignal Signal;
		Signal.SignalType = UWTags::AI_Signal_BossPhaseChanged;
		Signal.Location = GetOwner()->GetActorLocation();
		Signal.Radius = 5000.0f; // Boss signals reach far
		Signal.Intensity = 1.0f;
		Signal.RelatedActor = GetOwner();
		SignalBus->BroadcastSignal(Signal);
	}

	// Fire delegate
	OnPhaseChanged.Broadcast(OldPhase, NewPhaseIndex);

	bTransitioning = false;
}
