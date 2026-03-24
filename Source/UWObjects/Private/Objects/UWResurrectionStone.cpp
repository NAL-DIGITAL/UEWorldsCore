// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWResurrectionStone.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "GameplayTagAssetInterface.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UWObjects.h"

AUWResurrectionStone::AUWResurrectionStone()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	StoneMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StoneMesh"));
	StoneMesh->SetupAttachment(Root);
	StoneMesh->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(Root);
	InteractionBox->SetBoxExtent(FVector(150.0f, 150.0f, 200.0f));
	InteractionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionBox->SetGenerateOverlapEvents(true);
}

void AUWResurrectionStone::BeginPlay()
{
	Super::BeginPlay();

	// If activation is not required, auto-activate
	if (!bRequiresActivation && HasAuthority())
	{
		bIsActivated = true;
	}
}

void AUWResurrectionStone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWResurrectionStone, bIsActivated);
	DOREPLIFETIME(AUWResurrectionStone, ActivatedByPlayerID);
}

void AUWResurrectionStone::OnRep_IsActivated()
{
	if (bIsActivated)
	{
		K2_OnActivationVisual();
	}
}

FVector AUWResurrectionStone::GetSpawnLocation() const
{
	// Spawn slightly above and in front of the stone
	return GetActorLocation() + FVector(0.0f, 0.0f, 100.0f) + GetActorForwardVector() * 150.0f;
}

FRotator AUWResurrectionStone::GetSpawnRotation() const
{
	// Face away from the stone
	return GetActorRotation();
}

int32 AUWResurrectionStone::GetPlayerIDFromActor(AActor* Actor) const
{
	if (!Actor)
	{
		return -1;
	}

	APawn* Pawn = Cast<APawn>(Actor);
	if (!Pawn)
	{
		return -1;
	}

	APlayerState* PS = Pawn->GetPlayerState();
	if (PS)
	{
		return PS->GetPlayerId();
	}

	APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
	if (PC)
	{
		PS = PC->GetPlayerState<APlayerState>();
		if (PS)
		{
			return PS->GetPlayerId();
		}
	}

	return -1;
}

bool AUWResurrectionStone::ActivateStone(AActor* InstigatorActor)
{
	if (!HasAuthority())
	{
		return false;
	}

	if (bIsActivated)
	{
		// Already activated — reactivation for a different player
		const int32 NewPlayerID = GetPlayerIDFromActor(InstigatorActor);
		if (NewPlayerID == ActivatedByPlayerID)
		{
			return false; // Same player, no change
		}
		ActivatedByPlayerID = NewPlayerID;
	}
	else
	{
		bIsActivated = true;
		ActivatedByPlayerID = GetPlayerIDFromActor(InstigatorActor);
	}

	OnStoneActivated.Broadcast(this, InstigatorActor);
	K2_OnStoneActivated(InstigatorActor);
	K2_OnActivationVisual();

	// Send activated signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("StoneActivated"));
	Payload.bBoolValue = true;
	Payload.Value = static_cast<float>(ActivatedByPlayerID);
	Payload.RelatedActor = InstigatorActor;
	Payload.Location = GetActorLocation();
	SendSignal(FName(TEXT("StoneActivated")), Payload);

	UE_LOG(LogUWObjects, Log, TEXT("ResurrectionStone %s: Activated by player %d"),
		*GetName(), ActivatedByPlayerID);

	return true;
}

bool AUWResurrectionStone::ResurrectPlayer(AActor* PlayerActor)
{
	if (!HasAuthority() || !bIsActivated || !PlayerActor)
	{
		return false;
	}

	// Teleport to spawn location
	const FVector SpawnLoc = GetSpawnLocation();
	const FRotator SpawnRot = GetSpawnRotation();
	PlayerActor->SetActorLocationAndRotation(SpawnLoc, SpawnRot);

	// Restore health percentage
	// Try via IGameplayTagAssetInterface or direct health setting
	// Health restoration is best done through the combat/character system,
	// so we send a signal that the character system can respond to
	FUWSignalPayload HealthPayload;
	HealthPayload.SignalName = FName(TEXT("RestoreHealth"));
	HealthPayload.Value = RespawnHealthPercent;
	HealthPayload.RelatedActor = PlayerActor;
	SendSignal(FName(TEXT("RestoreHealth")), HealthPayload);

	// Grant invulnerability via tag
	if (bGrantInvulnerability && InvulnerabilityDuration > 0.0f)
	{
		// Add invulnerability tag to the actor's tag container
		if (IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(PlayerActor))
		{
			// Signal the character system to grant invulnerability
			FUWSignalPayload InvulPayload;
			InvulPayload.SignalName = FName(TEXT("GrantInvulnerability"));
			InvulPayload.Value = InvulnerabilityDuration;
			InvulPayload.RelatedActor = PlayerActor;
			SendSignal(FName(TEXT("GrantInvulnerability")), InvulPayload);
		}

		// Timer to remove invulnerability
		TWeakObjectPtr<AActor> WeakActor = PlayerActor;
		if (GetWorld())
		{
			GetWorld()->GetTimerManager().SetTimer(
				InvulnerabilityTimerHandle,
				[this, WeakActor]()
				{
					RemoveInvulnerability(WeakActor);
				},
				InvulnerabilityDuration,
				false
			);
		}
	}

	OnPlayerResurrected.Broadcast(this, PlayerActor);
	K2_OnPlayerResurrected(PlayerActor);

	// Send resurrected signal
	FUWSignalPayload ResPayload;
	ResPayload.SignalName = FName(TEXT("PlayerResurrected"));
	ResPayload.bBoolValue = true;
	ResPayload.Value = RespawnHealthPercent;
	ResPayload.RelatedActor = PlayerActor;
	ResPayload.Location = SpawnLoc;
	SendSignal(FName(TEXT("PlayerResurrected")), ResPayload);

	UE_LOG(LogUWObjects, Log, TEXT("ResurrectionStone %s: Player %s resurrected at %s"),
		*GetName(), *PlayerActor->GetName(), *SpawnLoc.ToString());

	return true;
}

void AUWResurrectionStone::RemoveInvulnerability(TWeakObjectPtr<AActor> WeakActor)
{
	AActor* Actor = WeakActor.Get();
	if (!Actor)
	{
		return;
	}

	// Signal the character system to remove invulnerability
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("RemoveInvulnerability"));
	Payload.RelatedActor = Actor;
	SendSignal(FName(TEXT("RemoveInvulnerability")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("ResurrectionStone %s: Invulnerability removed from %s"),
		*GetName(), *Actor->GetName());
}

void AUWResurrectionStone::ForceActivate(int32 PlayerID)
{
	if (!HasAuthority())
	{
		return;
	}

	bIsActivated = true;
	ActivatedByPlayerID = PlayerID;

	K2_OnActivationVisual();

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("StoneActivated"));
	Payload.bBoolValue = true;
	Payload.Value = static_cast<float>(PlayerID);
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("StoneActivated")), Payload);
}

bool AUWResurrectionStone::CanInteract_Implementation(AActor* InInstigator) const
{
	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	// Can interact to activate, or to set as spawn point
	return true;
}

bool AUWResurrectionStone::Interact_Implementation(AActor* InInstigator)
{
	if (!CanInteract_Implementation(InInstigator))
	{
		return false;
	}

	return ActivateStone(InInstigator);
}

FText AUWResurrectionStone::GetInteractionText_Implementation() const
{
	if (bIsActivated)
	{
		return FText::FromString(TEXT("(Active - Respawn Point)"));
	}

	if (ActivationCost > 0)
	{
		return FText::Format(NSLOCTEXT("UWResurrectionStone", "CostFormat", "{0} (Cost: {1})"),
			InteractionPrompt, FText::AsNumber(ActivationCost));
	}

	return InteractionPrompt;
}

void AUWResurrectionStone::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Activate")))
	{
		ForceActivate(static_cast<int32>(Payload.Value));
	}
	else if (SignalName == FName(TEXT("Resurrect")))
	{
		if (Payload.RelatedActor)
		{
			ResurrectPlayer(Payload.RelatedActor);
		}
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
}

void AUWResurrectionStone::Reset()
{
	Super::Reset();

	bIsActivated = !bRequiresActivation;
	ActivatedByPlayerID = -1;

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(InvulnerabilityTimerHandle);
	}
}
