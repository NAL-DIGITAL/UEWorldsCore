// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWExtractionZone.h"
#include "Engine/OverlapResult.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWStashComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/SpectatorPawn.h"
#include "GenericTeamAgentInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Net/Core/PushModel/PushModel.h"
#include "EngineUtils.h"
#include "UWObjects.h"

namespace
{
	// Resolve the team identifier for a player using IGenericTeamAgentInterface
	// (PC or Pawn may implement it). Falls back to PlayerId if no team interface
	// is exposed — this means FFA worlds still get a stable per-player bucket.
	int32 ResolveTeamId(APlayerController* PC)
	{
		if (!PC)
		{
			return -1;
		}

		if (IGenericTeamAgentInterface* TI = Cast<IGenericTeamAgentInterface>(PC))
		{
			return static_cast<int32>(TI->GetGenericTeamId().GetId());
		}

		if (APawn* Pawn = PC->GetPawn())
		{
			if (IGenericTeamAgentInterface* TIPawn = Cast<IGenericTeamAgentInterface>(Pawn))
			{
				return static_cast<int32>(TIPawn->GetGenericTeamId().GetId());
			}
		}

		if (APlayerState* PS = PC->PlayerState)
		{
			return PS->GetPlayerId();
		}
		return -1;
	}
}

AUWExtractionZone::AUWExtractionZone()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;

	// Extraction trigger volume
	ExtractionTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("ExtractionTrigger"));
	RootComponent = ExtractionTrigger;
	ExtractionTrigger->SetBoxExtent(FVector(200.0f, 200.0f, 150.0f));
	ExtractionTrigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	ExtractionTrigger->SetGenerateOverlapEvents(true);

	// Optional visual mesh
	ZoneMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ZoneMesh"));
	ZoneMesh->SetupAttachment(ExtractionTrigger);
	ZoneMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AUWExtractionZone::BeginPlay()
{
	Super::BeginPlay();

	ExtractionTrigger->OnComponentBeginOverlap.AddDynamic(this, &AUWExtractionZone::OnOverlapBegin);
	ExtractionTrigger->OnComponentEndOverlap.AddDynamic(this, &AUWExtractionZone::OnOverlapEnd);
}

void AUWExtractionZone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ExtractionProgress.Empty();
	PlayersInZone.Empty();

	Super::EndPlay(EndPlayReason);
}

void AUWExtractionZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWExtractionZone, bZoneActive);
	DOREPLIFETIME(AUWExtractionZone, ZoneState);
}

// ========== Tick ==========

void AUWExtractionZone::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Only tick on server
	if (!HasAuthority())
	{
		return;
	}

	// No players extracting — disable tick
	if (ExtractionProgress.Num() == 0)
	{
		SetActorTickEnabled(false);
		return;
	}

	// Check contest state once per tick
	const bool bCurrentlyContested = bContested && CheckContested();

	// Update extraction progress for each player in zone
	TArray<TWeakObjectPtr<APlayerController>> PlayersToCancel;
	TArray<TWeakObjectPtr<APlayerController>> PlayersToComplete;

	for (auto& Pair : ExtractionProgress)
	{
		APlayerController* PC = Pair.Key.Get();
		if (!PC || !PlayersInZone.Contains(PC))
		{
			PlayersToCancel.Add(Pair.Key);
			continue;
		}

		if (bCurrentlyContested)
		{
			// Contested: cancel all extractions
			PlayersToCancel.Add(Pair.Key);
			continue;
		}

		// Accumulate progress
		Pair.Value += DeltaTime;

		if (Pair.Value >= ExtractionTime)
		{
			PlayersToComplete.Add(Pair.Key);
		}
	}

	// Process completions
	for (const TWeakObjectPtr<APlayerController>& WeakPC : PlayersToComplete)
	{
		if (APlayerController* PC = WeakPC.Get())
		{
			CompleteExtraction(PC);
		}
	}

	// Process cancellations
	for (const TWeakObjectPtr<APlayerController>& WeakPC : PlayersToCancel)
	{
		if (APlayerController* PC = WeakPC.Get())
		{
			CancelExtraction(PC);
		}
		else
		{
			// Player was destroyed — clean up
			ExtractionProgress.Remove(WeakPC);
		}
	}
}

// ========== Overlap Handling ==========

void AUWExtractionZone::OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!HasAuthority())
	{
		return;
	}

	if (ZoneState != EUWExtractionState::Available || !bZoneActive)
	{
		return;
	}

	APlayerController* PC = GetPlayerControllerFromActor(OtherActor);
	if (!PC)
	{
		return;
	}

	// Already tracking this player
	if (PlayersInZone.Contains(PC))
	{
		return;
	}

	PlayersInZone.Add(PC);

	// Start extraction timer for this player
	ExtractionProgress.Add(PC, 0.0f);
	SetActorTickEnabled(true);

	// Fire events
	OnExtractionStarted.Broadcast(this, PC);
	K2_OnExtractionStarted(PC);
	SendExtractionSignal(FName(TEXT("ExtractionStarted")), PC);

	UE_LOG(LogUWObjects, Log, TEXT("ExtractionZone %s: Player %s began extraction"),
		*PrimitiveID.ToString(), *PC->GetName());
}

void AUWExtractionZone::OnOverlapEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!HasAuthority())
	{
		return;
	}

	APlayerController* PC = GetPlayerControllerFromActor(OtherActor);
	if (!PC)
	{
		return;
	}

	if (PlayersInZone.Remove(PC) > 0)
	{
		// Cancel extraction if they were actively extracting
		if (ExtractionProgress.Contains(PC))
		{
			CancelExtraction(PC);
		}
	}
}

APlayerController* AUWExtractionZone::GetPlayerControllerFromActor(AActor* Actor) const
{
	if (!Actor)
	{
		return nullptr;
	}

	APawn* Pawn = Cast<APawn>(Actor);
	if (!Pawn)
	{
		return nullptr;
	}

	return Cast<APlayerController>(Pawn->GetController());
}

// ========== State Queries ==========

float AUWExtractionZone::GetExtractionProgress(APlayerController* Player) const
{
	if (!Player || ExtractionTime <= 0.0f)
	{
		return 0.0f;
	}

	const float* Progress = ExtractionProgress.Find(Player);
	if (!Progress)
	{
		return 0.0f;
	}

	return FMath::Clamp(*Progress / ExtractionTime, 0.0f, 1.0f);
}

bool AUWExtractionZone::IsPlayerExtracting(APlayerController* Player) const
{
	return Player && ExtractionProgress.Contains(Player);
}

TArray<APlayerController*> AUWExtractionZone::GetPlayersInZone() const
{
	TArray<APlayerController*> Result;
	for (const TWeakObjectPtr<APlayerController>& WeakPC : PlayersInZone)
	{
		if (APlayerController* PC = WeakPC.Get())
		{
			Result.Add(PC);
		}
	}
	return Result;
}

bool AUWExtractionZone::IsContested() const
{
	if (!bContested)
	{
		return false;
	}
	return CheckContested();
}

bool AUWExtractionZone::CheckContested() const
{
	if (!bContested || PlayersInZone.Num() == 0)
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const FVector ZoneCenter = GetActorLocation();

	// Collect team IDs (NOT player IDs!) of players currently in the extraction zone.
	// Two teammates standing in the zone is *not* a contest; two enemies is.
	TSet<int32> ExtractingTeams;
	for (const TWeakObjectPtr<APlayerController>& WeakPC : PlayersInZone)
	{
		if (APlayerController* PC = WeakPC.Get())
		{
			const int32 TeamId = ResolveTeamId(PC);
			if (TeamId != -1)
			{
				ExtractingTeams.Add(TeamId);
			}
		}
	}

	// Multiple teams already inside the zone → contested.
	if (ExtractingTeams.Num() >= 2)
	{
		return true;
	}

	// Check for any pawns within ContestRadius that belong to a different team
	// from those already extracting.
	TArray<FOverlapResult> Overlaps;
	FCollisionShape ContestSphere = FCollisionShape::MakeSphere(ContestRadius);
	World->OverlapMultiByChannel(Overlaps, ZoneCenter, FQuat::Identity,
		ECC_Pawn, ContestSphere);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* OverlapActor = Overlap.GetActor();
		if (!OverlapActor)
		{
			continue;
		}

		APawn* OtherPawn = Cast<APawn>(OverlapActor);
		if (!OtherPawn)
		{
			continue;
		}

		APlayerController* OtherPC = Cast<APlayerController>(OtherPawn->GetController());
		if (!OtherPC)
		{
			continue;
		}

		// Skip players already in the extraction zone
		if (PlayersInZone.Contains(OtherPC))
		{
			continue;
		}

		const int32 OtherTeamId = ResolveTeamId(OtherPC);
		// If the nearby player is on the SAME team as someone extracting, ignore them.
		if (OtherTeamId != -1 && ExtractingTeams.Contains(OtherTeamId))
		{
			continue;
		}

		// Another team's player is within contest radius — contested.
		return true;
	}

	return false;
}

// ========== Extraction Logic ==========

void AUWExtractionZone::CompleteExtraction(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	UE_LOG(LogUWObjects, Log, TEXT("ExtractionZone %s: Player %s extraction COMPLETE"),
		*PrimitiveID.ToString(), *Player->GetName());

	// Transfer inventory to stash
	APawn* Pawn = Player->GetPawn();
	if (Pawn)
	{
		UUWInventoryComponent* Inventory = Pawn->FindComponentByClass<UUWInventoryComponent>();
		UUWStashComponent* Stash = Pawn->FindComponentByClass<UUWStashComponent>();

		if (Inventory && Stash)
		{
			const int32 Transferred = Stash->TransferAllFromInventory(Inventory);
			Stash->SaveStash();

			UE_LOG(LogUWObjects, Log, TEXT("ExtractionZone: Transferred %d item stacks to stash for %s"),
				Transferred, *Player->GetName());
		}
		else if (Inventory && !Stash)
		{
			UE_LOG(LogUWObjects, Warning, TEXT("ExtractionZone: Player %s has inventory but no StashComponent — items not transferred!"),
				*Player->GetName());
		}
	}

	// Clean up tracking
	ExtractionProgress.Remove(Player);
	PlayersInZone.Remove(Player);

	// Fire events
	OnExtractionCompleted.Broadcast(this, Player);
	K2_OnExtractionCompleted(Player);
	SendExtractionSignal(FName(TEXT("ExtractionCompleted")), Player);

	// Remove player from active match — switch to spectator
	if (Pawn)
	{
		Player->UnPossess();
		Pawn->Destroy();
	}

	// Spawn a spectator pawn for the extracted player
	if (UWorld* World = GetWorld())
	{
		if (AGameModeBase* GM = World->GetAuthGameMode())
		{
			// Use engine's built-in spectator transition
			Player->ChangeState(NAME_Spectating);
		}
	}

	// Close zone if one-time use
	if (bOneTimeUse)
	{
		CloseZone();
	}
}

void AUWExtractionZone::CancelExtraction(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	const float PreviousProgress = ExtractionProgress.Contains(Player)
		? ExtractionProgress[Player] : 0.0f;

	ExtractionProgress.Remove(Player);

	UE_LOG(LogUWObjects, Log, TEXT("ExtractionZone %s: Player %s extraction CANCELLED (progress was %.1f/%.1f)"),
		*PrimitiveID.ToString(), *Player->GetName(), PreviousProgress, ExtractionTime);

	// Fire events
	OnExtractionCancelled.Broadcast(this, Player);
	K2_OnExtractionCancelled(Player);
	SendExtractionSignal(FName(TEXT("ExtractionCancelled")), Player);
}

void AUWExtractionZone::CloseZone()
{
	ZoneState = EUWExtractionState::Closed;
	bZoneActive = false;
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWExtractionZone, ZoneState, this);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWExtractionZone, bZoneActive, this);

	// Cancel all in-progress extractions
	TArray<TWeakObjectPtr<APlayerController>> ToCancel;
	for (auto& Pair : ExtractionProgress)
	{
		ToCancel.Add(Pair.Key);
	}
	for (const TWeakObjectPtr<APlayerController>& WeakPC : ToCancel)
	{
		if (APlayerController* PC = WeakPC.Get())
		{
			CancelExtraction(PC);
		}
	}

	K2_OnZoneClosed();
	SendExtractionSignal(FName(TEXT("ExtractionZoneClosed")), nullptr);

	UE_LOG(LogUWObjects, Log, TEXT("ExtractionZone %s: Zone CLOSED (one-time use consumed)"),
		*PrimitiveID.ToString());
}

void AUWExtractionZone::SendExtractionSignal(FName SignalName, APlayerController* Player)
{
	FUWSignalPayload Payload;
	Payload.SignalName = SignalName;
	Payload.Location = GetActorLocation();
	Payload.bBoolValue = (ZoneState == EUWExtractionState::Available);

	if (Player && Player->GetPawn())
	{
		Payload.RelatedActor = Player->GetPawn();
	}

	if (Player)
	{
		Payload.Value = GetExtractionProgress(Player);
	}

	SendSignal(SignalName, Payload);
}

// ========== Primitive Overrides ==========

void AUWExtractionZone::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	// Allow signals to activate/deactivate the zone
	if (SignalName == FName(TEXT("Activate")) || SignalName == FName(TEXT("Enable")))
	{
		if (ZoneState != EUWExtractionState::Closed)
		{
			bZoneActive = true;
			ZoneState = EUWExtractionState::Available;
			MARK_PROPERTY_DIRTY_FROM_NAME(AUWExtractionZone, bZoneActive, this);
			MARK_PROPERTY_DIRTY_FROM_NAME(AUWExtractionZone, ZoneState, this);

			UE_LOG(LogUWObjects, Log, TEXT("ExtractionZone %s: Activated via signal"), *PrimitiveID.ToString());
		}
	}
	else if (SignalName == FName(TEXT("Deactivate")) || SignalName == FName(TEXT("Disable")))
	{
		bZoneActive = false;
		ZoneState = EUWExtractionState::Disabled;
		MARK_PROPERTY_DIRTY_FROM_NAME(AUWExtractionZone, bZoneActive, this);
		MARK_PROPERTY_DIRTY_FROM_NAME(AUWExtractionZone, ZoneState, this);

		// Cancel all in-progress extractions
		TArray<TWeakObjectPtr<APlayerController>> ToCancel;
		for (auto& Pair : ExtractionProgress)
		{
			ToCancel.Add(Pair.Key);
		}
		for (const TWeakObjectPtr<APlayerController>& WeakPC : ToCancel)
		{
			if (APlayerController* PC = WeakPC.Get())
			{
				CancelExtraction(PC);
			}
		}

		UE_LOG(LogUWObjects, Log, TEXT("ExtractionZone %s: Deactivated via signal"), *PrimitiveID.ToString());
	}
}

void AUWExtractionZone::Reset()
{
	Super::Reset();

	// Cancel all extractions
	TArray<TWeakObjectPtr<APlayerController>> ToCancel;
	for (auto& Pair : ExtractionProgress)
	{
		ToCancel.Add(Pair.Key);
	}
	for (const TWeakObjectPtr<APlayerController>& WeakPC : ToCancel)
	{
		if (APlayerController* PC = WeakPC.Get())
		{
			CancelExtraction(PC);
		}
	}

	ExtractionProgress.Empty();
	PlayersInZone.Empty();

	// Re-open zone
	ZoneState = EUWExtractionState::Available;
	bZoneActive = true;
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWExtractionZone, ZoneState, this);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWExtractionZone, bZoneActive, this);

	SetActorTickEnabled(false);
}

void AUWExtractionZone::OnRep_ZoneState()
{
	// Client-side visual updates can be handled in Blueprint
}
