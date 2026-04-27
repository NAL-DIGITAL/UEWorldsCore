// Copyright NALWorlds Team. All Rights Reserved.

#include "Jobs/UWJobBoard.h"
#include "Jobs/UWJobDefinition.h"

#include "Character/UWCharacter.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "Core/UWJobGameplayTags.h"
#include "Engine/World.h"

AUWJobBoard::AUWJobBoard()
{
	PrimaryActorTick.bCanEverTick = false;

	BoardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoardMesh"));
	if (BoardMesh)
	{
		BoardMesh->SetMobility(EComponentMobility::Movable);
		RootComponent = BoardMesh;
	}

	InteractionVolume = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionVolume"));
	if (InteractionVolume && BoardMesh)
	{
		InteractionVolume->SetupAttachment(BoardMesh);
		InteractionVolume->SetSphereRadius(200.f);
		InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		InteractionVolume->SetCollisionResponseToAllChannels(ECR_Overlap);
	}
}

void AUWJobBoard::BeginPlay()
{
	Super::BeginPlay();
}

void AUWJobBoard::Interact(AUWCharacter* Character)
{
	if (!HasAuthority())
	{
		ServerInteract(Character);
		return;
	}

	BroadcastBoardOpened(Character);
}

void AUWJobBoard::ServerInteract_Implementation(AUWCharacter* Character)
{
	BroadcastBoardOpened(Character);
}

void AUWJobBoard::BroadcastBoardOpened(AUWCharacter* Character)
{
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UUWGameplayMessageSubsystem* Bus = GI->GetSubsystem<UUWGameplayMessageSubsystem>())
			{
				FUWGameplayMessage Message;
				Message.Channel = UWTags::Job_Event_BoardOpened;
				Message.Source = this;
				Message.Target = Character;
				Message.Location = GetActorLocation();
				Message.IntValue = AvailableJobs.Num();
				Bus->BroadcastMessage(UWTags::Job_Event_BoardOpened, Message);
			}
		}
	}

	// Also send a signal so wired primitives can react (e.g. lights, NPCs).
	FUWSignalPayload Payload;
	Payload.SignalName = TEXT("OnBoardOpened");
	Payload.RelatedActor = Character;
	Payload.Location = GetActorLocation();
	Payload.Value = (float)AvailableJobs.Num();
	SendSignal(TEXT("OnBoardOpened"), Payload);
}

void AUWJobBoard::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (HasAuthority())
	{
		BroadcastBoardOpened(Cast<AUWCharacter>(Payload.RelatedActor));
	}
}
