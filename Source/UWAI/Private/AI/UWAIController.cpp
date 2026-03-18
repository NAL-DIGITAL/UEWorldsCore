// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWAIController.h"
#include "AI/UWAINPCData.h"
#include "AI/UWAISubsystem.h"
#include "AI/UWAIPerceptionComponent.h"
#include "AI/UWAIMemoryComponent.h"
#include "AI/UWRpaiStateAdapter.h"
#include "AI/UWPersonalityComponent.h"
#include "AI/UWEmotionComponent.h"
#include "AI/UWOpinionComponent.h"
#include "AI/UWEpisodicMemoryComponent.h"
#include "AI/UWTacticalComponent.h"
#include "AI/UWStrategicComponent.h"
#include "AI/UWGraphMemoryBridge.h"
#include "AI/UWReflectiveComponent.h"
#include "AI/UWSteeringComponent.h"
#include "AI/UWBossComponent.h"
#include "AI/UWNPCGroupSubsystem.h"
#include "AI/UWNPCCombatProfile.h"
#include "AI/UWNPCSwarmConfig.h"
#include "AI/UWNPCLocomotionConfig.h"
#include "AI/UWNPCTypes.h"
#include "Composer/RPAIComposerBrainComponent.h"
#include "Composer/RpaiComposerBehavior.h"
#include "Character/UWCharacter.h"
#include "UWAI.h"

AUWAIController::AUWAIController()
{
}

void AUWAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (!InPawn)
	{
		return;
	}

	// Create perception, memory, and state adapter on the pawn
	InitializeComponents(InPawn);

	// Initialize NPC system components (steering, boss, group registration)
	InitializeNPCSystemComponents(InPawn);

	// Register with AI subsystem
	AUWCharacter* UWChar = Cast<AUWCharacter>(InPawn);
	if (UWChar && NPCData)
	{
		if (UUWAISubsystem* AISub = GetWorld()->GetSubsystem<UUWAISubsystem>())
		{
			AISub->RegisterNPC(UWChar, NPCData);
		}
	}

	// Set up RPAI brain
	InitializeRpaiBrain(InPawn);

	UE_LOG(LogUWAI, Log, TEXT("UWAIController [%s]: Possessed %s"), *GetName(), *InPawn->GetName());

	OnNPCInitialized();
}

void AUWAIController::OnUnPossess()
{
	APawn* PawnToUnregister = GetPawn();
	AUWCharacter* UWChar = PawnToUnregister ? Cast<AUWCharacter>(PawnToUnregister) : nullptr;
	if (UWChar)
	{
		if (UUWAISubsystem* AISub = GetWorld()->GetSubsystem<UUWAISubsystem>())
		{
			AISub->UnregisterNPC(UWChar);
		}
	}

	// Unregister from NPC group subsystem
	if (PawnToUnregister)
	{
		const FUWNPCHandle Handle(PawnToUnregister->GetUniqueID());
		if (UUWNPCGroupSubsystem* GroupSys = GetWorld()->GetSubsystem<UUWNPCGroupSubsystem>())
		{
			GroupSys->LeaveGroup(Handle);
			GroupSys->UnregisterNPCActor(Handle);
		}
	}

	// Stop RPAI brain
	if (RpaiBrain)
	{
		RpaiBrain->StopLogic(TEXT("Unpossessed"));
	}

	Super::OnUnPossess();
}

void AUWAIController::OnNPCInitialized_Implementation()
{
	// Default: nothing. Subclasses can override.
}

void AUWAIController::InitializeComponents(APawn* InPawn)
{
	// Perception
	PerceptionComp = InPawn->FindComponentByClass<UUWAIPerceptionComponent>();
	if (!PerceptionComp)
	{
		PerceptionComp = NewObject<UUWAIPerceptionComponent>(InPawn, TEXT("UWAIPerception"));
		PerceptionComp->RegisterComponent();
	}

	// Memory
	MemoryComp = InPawn->FindComponentByClass<UUWAIMemoryComponent>();
	if (!MemoryComp)
	{
		MemoryComp = NewObject<UUWAIMemoryComponent>(InPawn, TEXT("UWAIMemory"));
		MemoryComp->RegisterComponent();
	}

	// State Adapter
	StateAdapter = InPawn->FindComponentByClass<UUWRpaiStateAdapter>();
	if (!StateAdapter)
	{
		StateAdapter = NewObject<UUWRpaiStateAdapter>(InPawn, TEXT("UWRpaiStateAdapter"));
		StateAdapter->RegisterComponent();
	}

	// Personality
	PersonalityComp = InPawn->FindComponentByClass<UUWPersonalityComponent>();
	if (!PersonalityComp)
	{
		PersonalityComp = NewObject<UUWPersonalityComponent>(InPawn, TEXT("UWPersonality"));
		PersonalityComp->RegisterComponent();
	}
	if (NPCData)
	{
		FUWPersonalityProfile Profile = NPCData->DefaultPersonality;
		if (NPCData->bRandomizePersonality)
		{
			auto Randomize = [&](float& Val) {
				Val = FMath::Clamp(Val + FMath::FRandRange(
					-NPCData->PersonalityRandomRange, NPCData->PersonalityRandomRange), 0.0f, 1.0f);
			};
			Randomize(Profile.Stability);
			Randomize(Profile.Optimism);
			Randomize(Profile.Sensitivity);
			Randomize(Profile.Assertiveness);
			Randomize(Profile.Discipline);
			Randomize(Profile.RiskTolerance);
			Randomize(Profile.Warmth);
			Randomize(Profile.Trust);
			Randomize(Profile.Morality);
		}
		PersonalityComp->InitializeFromProfile(Profile);
	}

	// Emotion
	EmotionComp = InPawn->FindComponentByClass<UUWEmotionComponent>();
	if (!EmotionComp)
	{
		EmotionComp = NewObject<UUWEmotionComponent>(InPawn, TEXT("UWEmotion"));
		EmotionComp->RegisterComponent();
	}

	// Opinion
	OpinionComp = InPawn->FindComponentByClass<UUWOpinionComponent>();
	if (!OpinionComp)
	{
		OpinionComp = NewObject<UUWOpinionComponent>(InPawn, TEXT("UWOpinion"));
		OpinionComp->RegisterComponent();
	}

	// Episodic Memory
	EpisodicComp = InPawn->FindComponentByClass<UUWEpisodicMemoryComponent>();
	if (!EpisodicComp)
	{
		EpisodicComp = NewObject<UUWEpisodicMemoryComponent>(InPawn, TEXT("UWEpisodicMemory"));
		EpisodicComp->RegisterComponent();
	}

	// Tactical (personality-modulated action scoring)
	TacticalComp = InPawn->FindComponentByClass<UUWTacticalComponent>();
	if (!TacticalComp)
	{
		TacticalComp = NewObject<UUWTacticalComponent>(InPawn, TEXT("UWTactical"));
		TacticalComp->RegisterComponent();
	}

	// Strategic (goal management — only active at Tier 3+)
	StrategicComp = InPawn->FindComponentByClass<UUWStrategicComponent>();
	if (!StrategicComp)
	{
		StrategicComp = NewObject<UUWStrategicComponent>(InPawn, TEXT("UWStrategic"));
		StrategicComp->RegisterComponent();
	}

	// Graph Memory Bridge (Layer 3 — external graph service, fire-and-forget)
	GraphBridgeComp = InPawn->FindComponentByClass<UUWGraphMemoryBridge>();
	if (!GraphBridgeComp)
	{
		GraphBridgeComp = NewObject<UUWGraphMemoryBridge>(InPawn, TEXT("UWGraphBridge"));
		GraphBridgeComp->RegisterComponent();
	}

	// Reflective (personality drift from episodic analysis — only active at Tier 4)
	ReflectiveComp = InPawn->FindComponentByClass<UUWReflectiveComponent>();
	if (!ReflectiveComp)
	{
		ReflectiveComp = NewObject<UUWReflectiveComponent>(InPawn, TEXT("UWReflective"));
		ReflectiveComp->RegisterComponent();
	}
}

void AUWAIController::InitializeRpaiBrain(APawn* InPawn)
{
	if (!NPCData || !NPCData->RpaiBehavior)
	{
		UE_LOG(LogUWAI, Log, TEXT("UWAIController [%s]: No RPAI behavior assigned — running without planner"),
			*GetName());
		return;
	}

	// Find or create the RPAI Composer Brain on this controller
	RpaiBrain = FindComponentByClass<URpaiComposerBrainComponent>();
	if (!RpaiBrain)
	{
		RpaiBrain = NewObject<URpaiComposerBrainComponent>(this, TEXT("RpaiBrain"));
		RpaiBrain->RegisterComponent();
	}

	// Assign the behavior data asset
	RpaiBrain->SetReasonablePlanningBehavior(NPCData->RpaiBehavior);

	// Start the GOAP loop
	RpaiBrain->StartLogic();

	UE_LOG(LogUWAI, Log, TEXT("UWAIController [%s]: RPAI brain started with behavior %s"),
		*GetName(), *NPCData->RpaiBehavior->GetName());
}

void AUWAIController::InitializeNPCSystemComponents(APawn* InPawn)
{
	if (!NPCData || !InPawn)
	{
		return;
	}

	// --- Steering Component (flying/hybrid NPCs) ---
	SteeringComp = InPawn->FindComponentByClass<UUWSteeringComponent>();
	if (!SteeringComp && NPCData->LocomotionType != EUWLocomotionType::Ground)
	{
		SteeringComp = NewObject<UUWSteeringComponent>(InPawn, TEXT("UWSteering"));
		SteeringComp->RegisterComponent();
	}
	if (SteeringComp && NPCData->LocomotionConfig)
	{
		SteeringComp->InitFromConfig(NPCData->LocomotionConfig);
	}

	// --- Boss Component ---
	BossComp = InPawn->FindComponentByClass<UUWBossComponent>();
	if (NPCData->CombatProfile && NPCData->CombatProfile->IsBoss())
	{
		if (!BossComp)
		{
			BossComp = NewObject<UUWBossComponent>(InPawn, TEXT("UWBoss"));
			BossComp->RegisterComponent();
		}
		BossComp->InitFromCombatProfile(NPCData->CombatProfile);
	}

	// --- Group Subsystem Registration ---
	if (UUWNPCGroupSubsystem* GroupSys = GetWorld()->GetSubsystem<UUWNPCGroupSubsystem>())
	{
		const FUWNPCHandle Handle(InPawn->GetUniqueID());
		GroupSys->RegisterNPCActor(Handle, InPawn);

		// Auto-join or create group if SwarmConfig says so
		if (NPCData->SwarmConfig && NPCData->SwarmConfig->GroupStrategy != EUWGroupStrategy::Solitary)
		{
			// Look for nearby compatible groups to join
			TArray<FUWGroupHandle> NearbyGroups = GroupSys->FindGroupsNearby(
				InPawn->GetActorLocation(),
				2000.0f,
				NPCData->SwarmConfig->GroupTags);

			bool bJoined = false;
			for (const FUWGroupHandle& GroupHandle : NearbyGroups)
			{
				if (const FUWNPCGroup* Group = GroupSys->GetGroup(GroupHandle))
				{
					if (Group->Members.Num() < NPCData->SwarmConfig->MaxGroupSize)
					{
						GroupSys->JoinGroup(Handle, GroupHandle);
						bJoined = true;
						break;
					}
				}
			}

			// No compatible group found — create one if leader-eligible
			if (!bJoined && NPCData->SwarmConfig->bLeaderEligible)
			{
				GroupSys->CreateGroup(Handle,
					NPCData->SwarmConfig->GroupStrategy,
					NPCData->SwarmConfig->GroupTags,
					NPCData->SwarmConfig->FormationType);
			}
		}
	}

	UE_LOG(LogUWAI, Log, TEXT("UWAIController [%s]: NPC system components initialized (Locomotion=%d, Boss=%s, Group=%s)"),
		*GetName(),
		static_cast<int32>(NPCData->LocomotionType),
		NPCData->CombatProfile && NPCData->CombatProfile->IsBoss() ? TEXT("Yes") : TEXT("No"),
		NPCData->SwarmConfig ? TEXT("Yes") : TEXT("No"));
}
