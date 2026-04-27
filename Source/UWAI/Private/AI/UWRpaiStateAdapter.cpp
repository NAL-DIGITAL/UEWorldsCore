// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWRpaiStateAdapter.h"
#include "AI/UWAIPerceptionComponent.h"
#include "AI/UWAIMemoryComponent.h"
#include "AI/UWPersonalityComponent.h"
#include "AI/UWEmotionComponent.h"
#include "AI/UWOpinionComponent.h"
#include "AI/UWNPCGroupSubsystem.h"
#include "AI/UWBossComponent.h"
#include "AI/UWNPCTypes.h"
#include "AI/UWAITypes.h"
#include "AI/UWAITags.h"
#include "AI/UWAISubsystem.h"
#include "AI/UWNPCCharacter.h"
#include "Core/RpaiState.h"
#include "GameplayTagAssetInterface.h"
#include "EngineUtils.h"
#include "UWAI.h"

UUWRpaiStateAdapter::UUWRpaiStateAdapter()
{
	PrimaryComponentTick.bCanEverTick = false; // State is pulled on demand, not pushed
}

void UUWRpaiStateAdapter::BeginPlay()
{
	Super::BeginPlay();

	// Record spawn location as home
	if (HomeLocation.IsZero())
	{
		HomeLocation = GetOwner()->GetActorLocation();
	}
}

void UUWRpaiStateAdapter::SyncToRpaiState(URpaiState* State) const
{
	if (!State || !GetOwner())
	{
		return;
	}

	const AActor* Owner = GetOwner();
	const FVector OwnerLocation = Owner->GetActorLocation();

	// --- Perception ---
	UUWAIPerceptionComponent* Perception = Owner->FindComponentByClass<UUWAIPerceptionComponent>();
	const TArray<FUWAIPerceivedActor> Perceived = Perception ? Perception->GetPerceivedActors() : TArray<FUWAIPerceivedActor>();
	const bool bHasTarget = Perceived.Num() > 0;

	State->SetBool(UWAIStateKeys::HasTarget, bHasTarget);
	State->SetInt(UWAIStateKeys::PerceivedEnemyCount, Perceived.Num());

	if (bHasTarget)
	{
		// Pick nearest as primary target
		AActor* NearestTarget = Perception->GetNearestPerceivedActor(FGameplayTag());
		if (NearestTarget)
		{
			const float Dist = FVector::Dist(OwnerLocation, NearestTarget->GetActorLocation());
			State->SetFloat(UWAIStateKeys::TargetDistance, Dist);
			State->SetObject(UWAIStateKeys::TargetActor, NearestTarget);
			State->SetVector(UWAIStateKeys::TargetLocation, NearestTarget->GetActorLocation());
		}
	}
	else
	{
		State->SetFloat(UWAIStateKeys::TargetDistance, 0.0f);
	}

	// --- Health ---
	const float HealthPct = GetOwnerHealthPercent();
	State->SetFloat(UWAIStateKeys::HealthPercent, HealthPct);
	State->SetBool(UWAIStateKeys::IsInCombat, bHasTarget && HealthPct < 1.0f);

	// --- Navigation & Home ---
	const float HomeDist = FVector::Dist(OwnerLocation, HomeLocation);
	State->SetBool(UWAIStateKeys::IsAtHome, HomeDist <= HomeRadius);
	State->SetFloat(UWAIStateKeys::HomeDistance, HomeDist);
	State->SetVector(UWAIStateKeys::HomeLocation, HomeLocation);

	// --- Patrol ---
	State->SetBool(UWAIStateKeys::HasPatrolPath, PatrolPoints.Num() > 0);
	State->SetInt(UWAIStateKeys::PatrolIndex, CurrentPatrolIndex);

	// --- Alert Level ---
	State->SetInt(UWAIStateKeys::AlertLevel, CalculateAlertLevel());

	// --- Threat Level ---
	// Simple threat: number of enemies * inverse health
	const float ThreatLevel = bHasTarget ? Perceived.Num() * (1.0f - HealthPct + 0.5f) : 0.0f;
	State->SetFloat(UWAIStateKeys::ThreatLevel, FMath::Clamp(ThreatLevel, 0.0f, 10.0f));

	// --- Investigation ---
	UUWAIMemoryComponent* Memory = Owner->FindComponentByClass<UUWAIMemoryComponent>();
	if (Memory)
	{
		TArray<FUWAIMemoryEntry> InvestigateMemories = Memory->RecallByTag(UWTags::AI_Memory_InvestigatePoint);
		const bool bHasInvestigatePoint = InvestigateMemories.Num() > 0;
		State->SetBool(UWAIStateKeys::HasInvestigatePoint, bHasInvestigatePoint);
		if (bHasInvestigatePoint)
		{
			State->SetVector(UWAIStateKeys::InvestigateLocation, InvestigateMemories[0].Location);
		}
	}

	// --- Personality ---
	if (const UUWPersonalityComponent* Personality = Owner->FindComponentByClass<UUWPersonalityComponent>())
	{
		State->SetFloat(UWAIStateKeys::Stability, Personality->Profile.Stability);
		State->SetFloat(UWAIStateKeys::Optimism, Personality->Profile.Optimism);
		State->SetFloat(UWAIStateKeys::Sensitivity, Personality->Profile.Sensitivity);
		State->SetFloat(UWAIStateKeys::Assertiveness, Personality->Profile.Assertiveness);
		State->SetFloat(UWAIStateKeys::Discipline, Personality->Profile.Discipline);
		State->SetFloat(UWAIStateKeys::RiskTolerance, Personality->Profile.RiskTolerance);
		State->SetFloat(UWAIStateKeys::Warmth, Personality->Profile.Warmth);
		State->SetFloat(UWAIStateKeys::PersonalityTrust, Personality->Profile.Trust);
		State->SetFloat(UWAIStateKeys::Morality, Personality->Profile.Morality);
	}

	// --- Emotion ---
	if (const UUWEmotionComponent* Emotion = Owner->FindComponentByClass<UUWEmotionComponent>())
	{
		const FUWActiveEmotion Dominant = Emotion->GetDominantEmotion();
		State->SetNameValue(UWAIStateKeys::DominantEmotion,
			Dominant.EmotionTag.IsValid() ? Dominant.EmotionTag.GetTagName() : NAME_None);
		State->SetFloat(UWAIStateKeys::EmotionIntensity, Dominant.Intensity);
	}

	// --- Opinion (about current target) ---
	if (const UUWOpinionComponent* OpinionComp = Owner->FindComponentByClass<UUWOpinionComponent>())
	{
		// Get nearest target from perception to query opinion about
		AActor* NearestTarget = nullptr;
		if (Perception && bHasTarget)
		{
			NearestTarget = Perception->GetNearestPerceivedActor(FGameplayTag());
		}
		if (NearestTarget)
		{
			const FUWOpinion Op = OpinionComp->GetOpinion(NearestTarget);
			State->SetFloat(UWAIStateKeys::OpinionTrust, Op.Trust);
			State->SetFloat(UWAIStateKeys::OpinionRespect, Op.Respect);
			State->SetFloat(UWAIStateKeys::OpinionFear, Op.Fear);
			State->SetFloat(UWAIStateKeys::OpinionAffection, Op.Affection);
			State->SetFloat(UWAIStateKeys::OpinionRivalry, Op.Rivalry);
		}
	}

	// --- NPC System Extension (Phase A) ---

	// Combat profile state — defaults for NPCs without CombatProfile
	State->SetBool(UWAIStateKeys::IsInCover, false); // Updated by FindCover task
	State->SetBool(UWAIStateKeys::HasAmmo, true);     // Default: unlimited
	State->SetBool(UWAIStateKeys::CooldownReady, true);

	// Melee/Fire range check against target
	if (bHasTarget && Perception)
	{
		AActor* NearTarget = Perception->GetNearestPerceivedActor(FGameplayTag());
		const float TargetDist = NearTarget ? FVector::Dist(OwnerLocation, NearTarget->GetActorLocation()) : 0.0f;
		State->SetBool(UWAIStateKeys::TargetInMeleeRange, TargetDist <= 250.0f);
		State->SetBool(UWAIStateKeys::TargetInFireRange, TargetDist <= 2000.0f && TargetDist > 200.0f);
	}
	else
	{
		State->SetBool(UWAIStateKeys::TargetInMeleeRange, false);
		State->SetBool(UWAIStateKeys::TargetInFireRange, false);
	}

	// Group state
	if (UWorld* World = Owner->GetWorld())
	{
		if (UUWNPCGroupSubsystem* GroupSys = World->GetSubsystem<UUWNPCGroupSubsystem>())
		{
			const FUWGroupHandle GroupHandle = GroupSys->GetNPCGroup(FUWNPCHandle(Owner->GetUniqueID()));
			const bool bInGroup = GroupHandle.IsValid();
			State->SetBool(UWAIStateKeys::IsInGroup, bInGroup);

			if (bInGroup)
			{
				if (const FUWNPCGroup* Group = GroupSys->GetGroup(GroupHandle))
				{
					State->SetInt(UWAIStateKeys::GroupSize, Group->Members.Num());
					State->SetBool(UWAIStateKeys::IsGroupLeader, Group->LeaderHandle == FUWNPCHandle(Owner->GetUniqueID()));
				}
			}
			else
			{
				State->SetInt(UWAIStateKeys::GroupSize, 0);
				State->SetBool(UWAIStateKeys::IsGroupLeader, false);
			}
		}
	}

	// Ally state — count nearby allies in the same group or with matching NPCType tags
	int32 AllyCount = 0;
	float LowestAllyHP = 1.0f;
	if (UWorld* AllyWorld = Owner->GetWorld())
	{
		if (UUWAISubsystem* AISub = AllyWorld->GetSubsystem<UUWAISubsystem>())
		{
			// Query NPCs within ally detection range
			constexpr float AllyDetectionRadius = 2000.0f;
			TArray<AUWCharacter*> NearbyNPCs = AISub->GetNPCsInRange(OwnerLocation, AllyDetectionRadius);

			// Get our group handle (if any) for group-based ally detection
			FUWGroupHandle MyGroupHandle;
			if (UUWNPCGroupSubsystem* GroupSys = AllyWorld->GetSubsystem<UUWNPCGroupSubsystem>())
			{
				MyGroupHandle = GroupSys->GetNPCGroup(FUWNPCHandle(Owner->GetUniqueID()));
			}

			for (AUWCharacter* NearbyNPC : NearbyNPCs)
			{
				if (!NearbyNPC || NearbyNPC == Owner)
				{
					continue;
				}

				// Check if ally: same group, or same NPCType tag (faction)
				bool bIsAlly = false;

				// Group-based check
				if (MyGroupHandle.IsValid())
				{
					if (UUWNPCGroupSubsystem* GroupSys = AllyWorld->GetSubsystem<UUWNPCGroupSubsystem>())
					{
						FUWGroupHandle TheirGroup = GroupSys->GetNPCGroup(FUWNPCHandle(NearbyNPC->GetUniqueID()));
						if (TheirGroup == MyGroupHandle)
						{
							bIsAlly = true;
						}
					}
				}

				// Tag-based check: NPC with matching NPCType (e.g., both are Guards)
				if (!bIsAlly)
				{
					const AUWNPCCharacter* MyNPC = Cast<AUWNPCCharacter>(Owner);
					const AUWNPCCharacter* OtherNPC = Cast<AUWNPCCharacter>(NearbyNPC);
					if (MyNPC && OtherNPC && MyNPC->NPCData && OtherNPC->NPCData)
					{
						if (MyNPC->NPCData->NPCType.IsValid() &&
							MyNPC->NPCData->NPCType == OtherNPC->NPCData->NPCType)
						{
							bIsAlly = true;
						}
					}
				}

				if (bIsAlly)
				{
					++AllyCount;
					// Track lowest ally health
					if (UUWRpaiStateAdapter* AllyAdapter = NearbyNPC->FindComponentByClass<UUWRpaiStateAdapter>())
					{
						const float AllyHP = AllyAdapter->GetOwnerHealthPercent();
						LowestAllyHP = FMath::Min(LowestAllyHP, AllyHP);
					}
				}
			}
		}
	}
	State->SetInt(UWAIStateKeys::NearbyAllyCount, AllyCount);
	State->SetFloat(UWAIStateKeys::LowestAllyHealth, LowestAllyHP);

	// Boss state
	if (const UUWBossComponent* BossComp = Owner->FindComponentByClass<UUWBossComponent>())
	{
		State->SetBool(UWAIStateKeys::IsBoss, true);
		State->SetInt(UWAIStateKeys::BossPhaseIndex, BossComp->GetCurrentPhase());
	}
	else
	{
		State->SetBool(UWAIStateKeys::IsBoss, false);
		State->SetInt(UWAIStateKeys::BossPhaseIndex, 0);
	}

	// Affordance — count nearby actors with UW affordance tags (Interact, Use, etc.)
	int32 AffordanceCount = 0;
	if (UWorld* AffordWorld = Owner->GetWorld())
	{
		constexpr float AffordanceRadius = 1500.0f;
		const float AffordRadiusSq = AffordanceRadius * AffordanceRadius;

		for (TActorIterator<AActor> It(AffordWorld); It; ++It)
		{
			AActor* CandidateActor = *It;
			if (!CandidateActor || CandidateActor == Owner || CandidateActor->IsPendingKillPending())
			{
				continue;
			}

			if (FVector::DistSquared(OwnerLocation, CandidateActor->GetActorLocation()) > AffordRadiusSq)
			{
				continue;
			}

			const IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(CandidateActor);
			if (!TagInterface)
			{
				continue;
			}

			FGameplayTagContainer ActorTags;
			TagInterface->GetOwnedGameplayTags(ActorTags);

			// Check for any UW.Affordance.* tag
			const FGameplayTag AffordanceParent = FGameplayTag::RequestGameplayTag(TEXT("UW.Affordance"), false);
			if (AffordanceParent.IsValid() && ActorTags.HasTag(AffordanceParent))
			{
				++AffordanceCount;
			}
		}
	}
	State->SetInt(UWAIStateKeys::NearbyAffordanceCount, AffordanceCount);
}

FVector UUWRpaiStateAdapter::GetNextPatrolPoint()
{
	if (PatrolPoints.Num() == 0)
	{
		return HomeLocation;
	}

	const FVector Point = PatrolPoints[CurrentPatrolIndex];
	CurrentPatrolIndex = (CurrentPatrolIndex + 1) % PatrolPoints.Num();
	return Point;
}

float UUWRpaiStateAdapter::GetOwnerHealthPercent() const
{
	// Health percent is set externally via SetHealthPercent().
	// This avoids coupling UWAI to a specific GAS attribute set class.
	// UWCharacter or game mode code should update this when health changes.
	return CachedHealthPercent;
}

int32 UUWRpaiStateAdapter::CalculateAlertLevel() const
{
	UUWAIPerceptionComponent* Perception = GetOwner()->FindComponentByClass<UUWAIPerceptionComponent>();
	if (!Perception)
	{
		return 0; // Calm
	}

	const TArray<FUWAIPerceivedActor> Perceived = Perception->GetPerceivedActors();
	if (Perceived.Num() == 0)
	{
		// Check memory for recent stimuli
		UUWAIMemoryComponent* Memory = GetOwner()->FindComponentByClass<UUWAIMemoryComponent>();
		if (Memory && Memory->GetActiveMemoryCount() > 0)
		{
			return 1; // Suspicious — have memories but no current perception
		}
		return 0; // Calm
	}

	// Check if any perceived actor is close (combat range)
	const FVector OwnerLoc = GetOwner()->GetActorLocation();
	for (const FUWAIPerceivedActor& Entry : Perceived)
	{
		if (AActor* Actor = Entry.Actor.Get())
		{
			if (FVector::Dist(OwnerLoc, Actor->GetActorLocation()) < 500.0f)
			{
				return 3; // Combat
			}
		}
	}

	return 2; // Alert — see enemies but not in melee range
}
