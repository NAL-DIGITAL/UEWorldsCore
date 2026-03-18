// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWNPCCharacter.h"
#include "AI/UWAINPCData.h"
#include "AI/UWPersonalityComponent.h"
#include "AI/UWEmotionComponent.h"
#include "AI/UWOpinionComponent.h"
#include "AI/UWEpisodicMemoryComponent.h"
#include "AI/UWSteeringComponent.h"
#include "AI/UWBossComponent.h"
#include "AI/UWRpaiStateAdapter.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"

AUWNPCCharacter::AUWNPCCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PersonalityComp = CreateDefaultSubobject<UUWPersonalityComponent>(TEXT("Personality"));
	EmotionComp = CreateDefaultSubobject<UUWEmotionComponent>(TEXT("Emotion"));
	OpinionComp = CreateDefaultSubobject<UUWOpinionComponent>(TEXT("Opinion"));
	EpisodicComp = CreateDefaultSubobject<UUWEpisodicMemoryComponent>(TEXT("EpisodicMemory"));
	SteeringComp = CreateDefaultSubobject<UUWSteeringComponent>(TEXT("Steering"));
	BossComp = CreateDefaultSubobject<UUWBossComponent>(TEXT("Boss"));
}

FName AUWNPCCharacter::GetSaveID_Implementation() const
{
	return *FString::Printf(TEXT("NPC_%d"), GetUniqueID());
}

void AUWNPCCharacter::WriteSaveData_Implementation(FUWActorSaveData& OutData)
{
	OutData.SaveID = GetSaveID_Implementation();
	OutData.ActorClass = GetClass();
	OutData.Transform = GetActorTransform();

	// Serialize NPC-specific data
	FMemoryWriter Writer(OutData.SerializedData);

	// NPCData path
	FString NPCDataPath = NPCData ? NPCData->GetPathName() : FString();
	Writer << NPCDataPath;

	// Health
	float HealthPct = 1.0f;
	if (UUWRpaiStateAdapter* Adapter = FindComponentByClass<UUWRpaiStateAdapter>())
	{
		// Read cached health from the adapter
		HealthPct = 1.0f; // Will be properly set when GAS integration is complete
	}
	Writer << HealthPct;

	// Boss phase
	int32 Phase = BossComp ? BossComp->GetCurrentPhase() : 0;
	Writer << Phase;
}

void AUWNPCCharacter::ReadSaveData_Implementation(const FUWActorSaveData& InData)
{
	SetActorTransform(InData.Transform);

	if (InData.SerializedData.Num() == 0) return;

	FMemoryReader Reader(InData.SerializedData);

	// NPCData path
	FString NPCDataPath;
	Reader << NPCDataPath;
	if (!NPCDataPath.IsEmpty())
	{
		NPCData = Cast<UUWAINPCData>(StaticLoadObject(UUWAINPCData::StaticClass(), nullptr, *NPCDataPath));
	}

	// Health
	float HealthPct = 1.0f;
	Reader << HealthPct;
	if (UUWRpaiStateAdapter* Adapter = FindComponentByClass<UUWRpaiStateAdapter>())
	{
		Adapter->SetHealthPercent(HealthPct);
	}

	// Boss phase — restored when BossComponent initializes from CombatProfile
	int32 Phase = 0;
	Reader << Phase;
}
