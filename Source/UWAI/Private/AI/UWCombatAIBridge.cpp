// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWCombatAIBridge.h"
#include "AI/UWAIPerceptionComponent.h"
#include "AI/UWAIMemoryComponent.h"
#include "AI/UWAISubsystem.h"
#include "AI/UWRpaiStateAdapter.h"
#include "AI/UWOpinionComponent.h"
#include "AI/UWEpisodicMemoryComponent.h"
#include "AI/UWEmotionComponent.h"
#include "AI/UWAITypes.h"
#include "AI/UWAITags.h"
#include "AI/UWInfluenceMapSubsystem.h"
#include "AI/UWInfluenceMapTypes.h"
#include "Components/UWAggroComponent.h"
#include "Character/UWCharacter.h"
#include "UWAI.h"

UUWCombatAIBridge::UUWCombatAIBridge()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWCombatAIBridge::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Default damage stimulus tag
	if (!DamageStimulusTag.IsValid())
	{
		DamageStimulusTag = UWTags::AI_Stimulus_Damage;
	}

	// Cache sibling components
	AggroComp = Owner->FindComponentByClass<UUWAggroComponent>();
	PerceptionComp = Owner->FindComponentByClass<UUWAIPerceptionComponent>();
	MemoryComp = Owner->FindComponentByClass<UUWAIMemoryComponent>();
	StateAdapter = Owner->FindComponentByClass<UUWRpaiStateAdapter>();

	BindToDamageEvents();

	UE_LOG(LogUWAI, Log, TEXT("UWCombatAIBridge [%s]: Initialized (Aggro=%s, Perception=%s, Memory=%s)"),
		*Owner->GetName(),
		AggroComp ? TEXT("yes") : TEXT("no"),
		PerceptionComp ? TEXT("yes") : TEXT("no"),
		MemoryComp ? TEXT("yes") : TEXT("no"));
}

void UUWCombatAIBridge::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindFromDamageEvents();

	// Clean up all threat sources from the influence map
	if (UWorld* World = GetWorld())
	{
		if (UUWInfluenceMapSubsystem* InfluenceMap = World->GetSubsystem<UUWInfluenceMapSubsystem>())
		{
			for (const auto& Pair : ThreatSourceHandles)
			{
				InfluenceMap->RemoveSource(UWTags::AI_Influence_Threat, Pair.Value);
			}
		}

		// Clear all decay timers
		for (const auto& Pair : ThreatDecayTimers)
		{
			World->GetTimerManager().ClearTimer(Pair.Value);
		}
	}
	ThreatSourceHandles.Empty();
	ThreatDecayTimers.Empty();

	Super::EndPlay(EndPlayReason);
}

void UUWCombatAIBridge::BindToDamageEvents()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Bind to the generic UE OnTakeAnyDamage — this captures all damage sources
	// including weapon, melee, projectile, and environmental damage
	Owner->OnTakeAnyDamage.AddDynamic(this, &UUWCombatAIBridge::OnOwnerTakeAnyDamage);
}

void UUWCombatAIBridge::UnbindFromDamageEvents()
{
	AActor* Owner = GetOwner();
	if (Owner)
	{
		Owner->OnTakeAnyDamage.RemoveDynamic(this, &UUWCombatAIBridge::OnOwnerTakeAnyDamage);
	}
}

void UUWCombatAIBridge::OnOwnerTakeAnyDamage(AActor* DamagedActor, float DamageAmount,
	const UDamageType* InDamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	// Determine attacker — prefer the instigator's pawn, fall back to damage causer
	AActor* Attacker = nullptr;
	if (InstigatedBy)
	{
		Attacker = InstigatedBy->GetPawn();
	}
	if (!Attacker)
	{
		Attacker = DamageCauser;
	}

	HandleDamage(Attacker, DamageAmount);
}

void UUWCombatAIBridge::NotifyDamageReceived(AActor* Attacker, float DamageAmount, const FGameplayTag& DamageType)
{
	HandleDamage(Attacker, DamageAmount);
}

void UUWCombatAIBridge::HandleDamage(AActor* Attacker, float DamageAmount)
{
	if (DamageAmount <= 0.0f)
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// 1. Add threat to aggro table
	if (AggroComp && Attacker)
	{
		AggroComp->AddThreat(Attacker, DamageAmount * ThreatPerDamage);
	}

	// 2. Create perception stimulus for the attacker
	if (PerceptionComp && Attacker)
	{
		FUWAIStimulus Stimulus;
		Stimulus.StimulusType = DamageStimulusTag;
		Stimulus.Source = TWeakObjectPtr<AActor>(Attacker);
		Stimulus.Location = Attacker->GetActorLocation();
		Stimulus.Strength = FMath::Clamp(DamageAmount / 100.0f, 0.2f, 1.0f);
		Stimulus.Timestamp = GetWorld()->GetTimeSeconds();

		PerceptionComp->ReceiveStimulus(Stimulus);
	}

	// 3. Store attacker in memory
	if (MemoryComp && Attacker)
	{
		MemoryComp->Remember(Attacker, UWTags::AI_Memory_Attacker, Attacker->GetActorLocation(), DamageAmount, 60.0f);
	}

	// 4. Broadcast combat stimulus to nearby NPCs
	if (DamageStimulusTag.IsValid() && DamageStimulusRange > 0.0f)
	{
		if (UUWAISubsystem* AISub = GetWorld()->GetSubsystem<UUWAISubsystem>())
		{
			AISub->BroadcastStimulus(
				Owner->GetActorLocation(),
				DamageStimulusRange,
				DamageStimulusTag,
				Attacker);
		}
	}

	// 5. Update opinion: damage received reduces trust, increases fear
	if (Attacker)
	{
		if (UUWOpinionComponent* OpinionComp = Owner->FindComponentByClass<UUWOpinionComponent>())
		{
			OpinionComp->ApplyOpinionEvent(Attacker, UWTags::AI_Stimulus_Damage);
		}
	}

	// 6. Record combat episode if damage significant
	if (UUWEpisodicMemoryComponent* EpisodicComp = Owner->FindComponentByClass<UUWEpisodicMemoryComponent>())
	{
		const float Impact = FMath::Clamp(DamageAmount / 100.0f, 0.1f, 1.0f);
		TArray<AActor*> Actors;
		if (Attacker) Actors.Add(Attacker);
		EpisodicComp->RecordEpisode(UWTags::AI_Stimulus_Damage, Actors,
			Owner->GetActorLocation(), Impact, FGameplayTag());
	}

	// 7. Trigger emotional response
	if (UUWEmotionComponent* EmotionComp = Owner->FindComponentByClass<UUWEmotionComponent>())
	{
		const float Severity = FMath::Clamp(DamageAmount / 100.0f, 0.1f, 1.0f);
		EmotionComp->AddEmotion(UWTags::AI_Emotion_Fear, Severity * 0.6f, 0.05f);
		EmotionComp->AddEmotion(UWTags::AI_Emotion_Anger, Severity * 0.4f, 0.08f);
	}

	// 8. Register/update threat source on influence map
	if (Attacker && ThreatInfluenceRadius > 0.0f)
	{
		if (UUWInfluenceMapSubsystem* InfluenceMap = GetWorld()->GetSubsystem<UUWInfluenceMapSubsystem>())
		{
			const FVector AttackerPos = Attacker->GetActorLocation();
			const float Scale = DamageAmount * ThreatPerDamage / 50.0f;
			const TWeakObjectPtr<AActor> WeakAttacker(Attacker);

			if (uint32* ExistingHandle = ThreatSourceHandles.Find(WeakAttacker))
			{
				// Already tracking this attacker — move source to new position
				InfluenceMap->MoveSource(UWTags::AI_Influence_Threat, *ExistingHandle, AttackerPos);
			}
			else
			{
				// New threat — add source to influence map
				const uint32 Handle = InfluenceMap->AddSource(
					UWTags::AI_Influence_Threat,
					AttackerPos,
					ThreatInfluenceRadius,
					Scale,
					EUWInfluenceFalloff::Quadratic);
				ThreatSourceHandles.Add(WeakAttacker, Handle);
			}

			// Reset or set decay timer for auto-removal
			if (FTimerHandle* ExistingTimer = ThreatDecayTimers.Find(WeakAttacker))
			{
				GetWorld()->GetTimerManager().ClearTimer(*ExistingTimer);
			}

			FTimerHandle DecayTimer;
			FTimerDelegate TimerDelegate;
			TimerDelegate.BindUObject(this, &UUWCombatAIBridge::RemoveThreatSource, Attacker);
			GetWorld()->GetTimerManager().SetTimer(
				DecayTimer,
				TimerDelegate,
				ThreatInfluenceDecayTime,
				/*bLoop=*/false);
			ThreatDecayTimers.Add(WeakAttacker, DecayTimer);
		}
	}

	UE_LOG(LogUWAI, Verbose, TEXT("UWCombatAIBridge [%s]: Took %.1f damage from %s"),
		*Owner->GetName(), DamageAmount, Attacker ? *Attacker->GetName() : TEXT("unknown"));
}

void UUWCombatAIBridge::RemoveThreatSource(AActor* Attacker)
{
	if (!Attacker)
	{
		return;
	}

	const TWeakObjectPtr<AActor> WeakAttacker(Attacker);

	if (const uint32* Handle = ThreatSourceHandles.Find(WeakAttacker))
	{
		if (UWorld* World = GetWorld())
		{
			if (UUWInfluenceMapSubsystem* InfluenceMap = World->GetSubsystem<UUWInfluenceMapSubsystem>())
			{
				InfluenceMap->RemoveSource(UWTags::AI_Influence_Threat, *Handle);
			}
		}
		ThreatSourceHandles.Remove(WeakAttacker);
	}

	ThreatDecayTimers.Remove(WeakAttacker);
}
