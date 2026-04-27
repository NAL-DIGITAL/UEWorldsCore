// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWGameModeBase.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "Character/UWCharacter.h"
#include "GameModes/UWPlayerStart.h"
#include "GameModes/UWScoreHUD.h"
#include "Core/UWGameplayTags.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "Core/UWCoreDelegates.h"
#include "Mutators/UWMutatorSubsystem.h"
// Note: UWSharedAuthoritySubsystem is in UWConnect which depends on UWGameplay (circular).
// Shared mode activation uses runtime class lookup to avoid hard dependency.
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/UWMessageTags.h"
#include "GameMode/ModularExperienceDefinition.h"
#include "ActorComponent/ModularExperienceComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "EngineUtils.h"
#include "Net/Core/PushModel/PushModel.h"

AUWGameModeBase::AUWGameModeBase()
{
	GameStateClass = AUWGameStateBase::StaticClass();
	PlayerStateClass = AUWPlayerState::StaticClass();
	DefaultPawnClass = AUWCharacter::StaticClass();
	HUDClass = AUWScoreHUD::StaticClass();
}

void AUWGameModeBase::BeginPlay()
{
	Super::BeginPlay();

	// Apply data-driven config if assigned
	if (ModeConfig)
	{
		ApplyModeConfig(ModeConfig);
	}
}

void AUWGameModeBase::InitGameState()
{
	Super::InitGameState();

	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->InitializeTeams(NumTeams);
	}

	// Load experience if configured
	LoadExperience();
}

AUWGameStateBase* AUWGameModeBase::GetUWGameState() const
{
	return Cast<AUWGameStateBase>(GameState);
}

void AUWGameModeBase::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	// Assign to team if team game
	if (IsTeamGame())
	{
		int32 Team = ChooseTeamForPlayer(NewPlayer);
		AssignPlayerToTeam(NewPlayer, Team);
	}

	// Check if we can auto-start
	if (bAutoStartMatch && CanStartMatch())
	{
		if (AUWGameStateBase* UWGS = GetUWGameState())
		{
			if (UWGS->GetMatchState() == EUWMatchState::WaitingToStart)
			{
				// Start warmup
				UWGS->SetMatchState(EUWMatchState::Warmup);

				GetWorldTimerManager().SetTimer(WarmupTimerHandle, [this]()
				{
					StartMatch();
				}, WarmupTime, false);
			}
		}
	}
}

void AUWGameModeBase::Logout(AController* Exiting)
{
	// Clear respawn timer
	if (FTimerHandle* Timer = RespawnTimers.Find(Exiting))
	{
		GetWorldTimerManager().ClearTimer(*Timer);
		RespawnTimers.Remove(Exiting);
	}

	Super::Logout(Exiting);
}

APlayerController* AUWGameModeBase::SpawnPlayerController(ENetRole InRemoteRole, const FString& Options)
{
	return Super::SpawnPlayerController(InRemoteRole, Options);
}

bool AUWGameModeBase::CanStartMatch()
{
	return GetNumPlayers() >= MinPlayersToStart;
}

void AUWGameModeBase::StartMatch()
{
	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->SetMatchState(EUWMatchState::InProgress);
	}

	// Broadcast match started message
	BroadcastGameplayMessage(UWTags::Message_Match_Started);

	// Reset all player stats
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			if (AUWPlayerState* PS = Cast<AUWPlayerState>(PC->PlayerState))
			{
				PS->ResetStats();
			}
		}
	}
}

void AUWGameModeBase::EndMatch()
{
	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->SetMatchState(EUWMatchState::PostMatch);
	}

	// Broadcast match ended message
	BroadcastGameplayMessage(UWTags::Message_Match_Ended);
}

void AUWGameModeBase::RestartMatch()
{
	// Reset game state
	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->InitializeTeams(NumTeams);
		UWGS->SetMatchState(EUWMatchState::WaitingToStart);
	}

	// Reset all players
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			if (AUWPlayerState* PS = Cast<AUWPlayerState>(PC->PlayerState))
			{
				PS->ResetStats();
			}
			RespawnPlayer(PC);
		}
	}

	// Check auto-start
	if (bAutoStartMatch && CanStartMatch())
	{
		if (AUWGameStateBase* UWGS = GetUWGameState())
		{
			UWGS->SetMatchState(EUWMatchState::Warmup);
			GetWorldTimerManager().SetTimer(WarmupTimerHandle, [this]()
			{
				StartMatch();
			}, WarmupTime, false);
		}
	}
}

int32 AUWGameModeBase::ChooseTeamForPlayer(AController* Player)
{
	if (!IsTeamGame())
	{
		return UWTeam::None;
	}

	AUWGameStateBase* UWGS = GetUWGameState();
	if (!UWGS)
	{
		return UWTeam::Team1;
	}

	// Find team with fewest players
	int32 BestTeam = UWTeam::Team1;
	int32 MinPlayers = INT_MAX;

	for (int32 i = 1; i <= NumTeams; ++i)
	{
		int32 PlayerCount = UWGS->GetPlayerCountOnTeam(i);

		if (PlayerCount < MinPlayers)
		{
			MinPlayers = PlayerCount;
			BestTeam = i;
		}
	}

	return BestTeam;
}

void AUWGameModeBase::AssignPlayerToTeam(AController* Player, int32 TeamId)
{
	if (!Player)
	{
		return;
	}

	if (AUWPlayerState* PS = Cast<AUWPlayerState>(Player->PlayerState))
	{
		PS->SetTeamId(TeamId);
	}
}

AActor* AUWGameModeBase::FindPlayerStart_Implementation(AController* Player, const FString& IncomingName)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return Super::FindPlayerStart_Implementation(Player, IncomingName);
	}

	// Find best UWPlayerStart
	AUWPlayerStart* BestStart = nullptr;
	float BestScore = -MAX_FLT;

	for (TActorIterator<AUWPlayerStart> It(World); It; ++It)
	{
		AUWPlayerStart* Start = *It;
		if (!Start)
		{
			continue;
		}

		float Score = Start->GetSpawnScore(Player);
		if (Score > BestScore)
		{
			BestScore = Score;
			BestStart = Start;
		}
	}

	if (BestStart)
	{
		return BestStart;
	}

	// Fallback to default
	return Super::FindPlayerStart_Implementation(Player, IncomingName);
}

void AUWGameModeBase::RespawnPlayer(AController* Player)
{
	if (!Player)
	{
		return;
	}

	// Clear any existing respawn timer
	if (FTimerHandle* Timer = RespawnTimers.Find(Player))
	{
		GetWorldTimerManager().ClearTimer(*Timer);
	}

	// Find spawn point and respawn
	AActor* StartSpot = FindPlayerStart(Player);
	if (StartSpot)
	{
		RestartPlayerAtPlayerStart(Player, StartSpot);
	}
}

void AUWGameModeBase::OnGameEvent(const FUWScoreEventData& Event)
{
	AUWGameStateBase* UWGS = GetUWGameState();
	if (!UWGS)
	{
		return;
	}

	// Route kill events to the existing ProcessKill pipeline
	if (Event.EventType.MatchesTag(UWTags::Score_Kill))
	{
		AUWPlayerState* KillerPS = Event.Instigator.IsValid()
			? Cast<AUWPlayerState>(Event.Instigator.Get()) : nullptr;
		AUWPlayerState* VictimPS = Event.Victim.IsValid()
			? Cast<AUWPlayerState>(Event.Victim.Get()) : nullptr;

		const bool bHeadshot = Event.ContextTags.HasTag(UWTags::Context_Kill_Headshot);
		UWGS->ProcessKill(KillerPS, VictimPS, bHeadshot);

		// Broadcast kill message on the new message system
		FGameplayTag KillChannel = bHeadshot ? UWTags::Message_Kill_Headshot : UWTags::Message_Kill;
		AActor* KillerActor = KillerPS ? Cast<AActor>(KillerPS->GetOwner()) : nullptr;
		AActor* VictimActor = VictimPS ? Cast<AActor>(VictimPS->GetOwner()) : nullptr;
		BroadcastGameplayMessage(KillChannel, KillerActor, VictimActor, 0.0f, 0, Event.ContextTags);
	}
	// Subclasses can override to handle additional event types (Objective, Custom, etc.)
}

PRAGMA_DISABLE_DEPRECATION_WARNINGS
void AUWGameModeBase::OnPlayerKilled(AController* Killer, AController* Victim, bool bHeadshot)
{
	// Deprecated wrapper — build an FUWScoreEventData and route through OnGameEvent.
	FUWScoreEventData Event;
	Event.EventType = UWTags::Score_Kill;
	Event.Instigator = Killer ? Killer->PlayerState : nullptr;
	Event.Victim = Victim ? Victim->PlayerState : nullptr;
	Event.Timestamp = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (bHeadshot)
	{
		Event.ContextTags.AddTag(UWTags::Context_Kill_Headshot);
	}
	OnGameEvent(Event);
}
PRAGMA_ENABLE_DEPRECATION_WARNINGS

void AUWGameModeBase::OnPlayerDeath(AController* Player, AActor* Killer)
{
	if (!Player)
	{
		return;
	}

	// Drop inventory at death location if extraction shooter mode is enabled
	if (bDropInventoryOnDeath)
	{
		FVector DeathLocation = FVector::ZeroVector;
		if (APawn* Pawn = Player->GetPawn())
		{
			DeathLocation = Pawn->GetActorLocation();
		}
		DropPlayerInventory(Player, DeathLocation);
	}

	AUWGameStateBase* UWGS = GetUWGameState();

	// Only respawn during active match
	if (UWGS && UWGS->IsMatchInProgress())
	{
		// Schedule respawn — capture weak pointer to guard against disconnect during delay
		FTimerHandle& Timer = RespawnTimers.FindOrAdd(Player);
		TWeakObjectPtr<AController> WeakPlayer(Player);
		GetWorldTimerManager().SetTimer(Timer, [this, WeakPlayer]()
		{
			if (AController* P = WeakPlayer.Get())
			{
				HandleRespawn(P);
			}
		}, RespawnDelay, false);
	}
}

void AUWGameModeBase::HandleRespawn(AController* Player)
{
	RespawnTimers.Remove(Player);
	RespawnPlayer(Player);
}

void AUWGameModeBase::TickWarmup(float DeltaTime)
{
	// Can be overridden for warmup logic
}


void AUWGameModeBase::ApplyModeConfig(const UUWGameModeConfig* Config)
{
	if (!Config)
	{
		return;
	}

	const FUWGameModeCommonConfig& Common = Config->Common;
	NumTeams = Common.NumTeams;
	RespawnDelay = Common.RespawnDelay;
	WarmupTime = Common.WarmupTime;
	MinPlayersToStart = Common.MinPlayersToStart;
	bAutoStartMatch = Common.bAutoStartMatch;

	// Apply to game state
	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->MatchTimeLimit = Common.MatchTimeLimit;
		UWGS->ScoreLimit = Common.ScoreLimit;
		UWGS->ScoreConfig = Common.ScoreConfig;
		MARK_PROPERTY_DIRTY_FROM_NAME(AUWGameStateBase, MatchTimeLimit, UWGS);
		MARK_PROPERTY_DIRTY_FROM_NAME(AUWGameStateBase, ScoreLimit, UWGS);
	}

	// Apply network topology — resolve UWSharedAuthoritySubsystem at runtime
	// to avoid circular dependency (UWConnect depends on UWGameplay), and
	// broadcast through FUWCoreDelegates so UWConnect can subscribe and react
	// without UWGameplay needing to know about it. TODO(UWConnect): wire
	// UUWSharedAuthoritySubsystem to FUWCoreDelegates::OnSharedModeRequested.
	if (Config->NetworkTopology == EUWNetworkTopology::Shared)
	{
		UObject* SharedAuthSubsystem = nullptr;
		if (UGameInstance* GI = GetGameInstance())
		{
			static UClass* SharedAuthClass = FindObject<UClass>(nullptr, TEXT("/Script/UWConnect.UWSharedAuthoritySubsystem"));
			if (SharedAuthClass)
			{
				SharedAuthSubsystem = GI->GetSubsystemBase(SharedAuthClass);
			}
		}

		UE_LOG(LogTemp, Log, TEXT("GameMode: Shared mode requested for %s (subsystem %s)"),
			*Config->GameModeTag.ToString(),
			SharedAuthSubsystem ? TEXT("found") : TEXT("missing — broadcasting anyway"));

		FUWCoreDelegates::OnSharedModeRequested.Broadcast(SharedAuthSubsystem);
	}
}

UUWMutatorSubsystem* AUWGameModeBase::GetMutatorSubsystem() const
{
	if (const UGameInstance* GI = GetGameInstance())
	{
		return GI->GetSubsystem<UUWMutatorSubsystem>();
	}
	return nullptr;
}

UUWGameplayMessageSubsystem* AUWGameModeBase::GetMessageSubsystem() const
{
	if (!CachedMessageSubsystem.IsValid())
	{
		CachedMessageSubsystem = UUWGameplayMessageSubsystem::Get(this);
	}
	return CachedMessageSubsystem.Get();
}

void AUWGameModeBase::BroadcastGameplayMessage(FGameplayTag Channel, AActor* Source, AActor* Target,
	float Value, int32 IntValue, const FGameplayTagContainer& ContextTags)
{
	UUWGameplayMessageSubsystem* MsgSys = GetMessageSubsystem();
	if (!MsgSys)
	{
		return;
	}

	FUWGameplayMessage Msg;
	Msg.Channel = Channel;
	Msg.Source = Source;
	Msg.Target = Target;
	Msg.Value = Value;
	Msg.IntValue = IntValue;
	Msg.ContextTags = ContextTags;
	MsgSys->BroadcastMessage(Channel, Msg);
}

void AUWGameModeBase::DropPlayerInventory(AController* Player, const FVector& DeathLocation)
{
	if (!Player)
	{
		return;
	}

	APawn* Pawn = Player->GetPawn();
	if (!Pawn)
	{
		return;
	}

	UUWInventoryComponent* Inventory = Pawn->FindComponentByClass<UUWInventoryComponent>();
	if (!Inventory)
	{
		return;
	}

	// Check if inventory has anything to drop
	const TArray<FUWInventorySlot>& Slots = Inventory->GetSlots();
	bool bHasItems = false;
	for (const FUWInventorySlot& Slot : Slots)
	{
		if (!Slot.IsEmpty())
		{
			bHasItems = true;
			break;
		}
	}

	if (!bHasItems)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Spawn loot container at death location (slightly above ground to avoid clipping)
	const FVector SpawnLocation = DeathLocation + FVector(0.0f, 0.0f, 30.0f);
	const FRotator SpawnRotation = FRotator::ZeroRotator;

	AActor* LootContainer = nullptr;

	if (DroppedLootContainerClass)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		LootContainer = World->SpawnActor<AActor>(DroppedLootContainerClass, SpawnLocation, SpawnRotation, SpawnParams);
	}

	if (!LootContainer)
	{
		UE_LOG(LogTemp, Warning, TEXT("DropInventoryOnDeath: DroppedLootContainerClass is not set or spawn failed for player %s. Items lost."),
			*Player->GetName());
		Inventory->ClearAll();
		return;
	}

	// Transfer items to the loot container's inventory component
	UUWInventoryComponent* ContainerInventory = LootContainer->FindComponentByClass<UUWInventoryComponent>();
	if (!ContainerInventory)
	{
		UE_LOG(LogTemp, Warning, TEXT("DropInventoryOnDeath: Loot container %s has no UUWInventoryComponent. Items lost."),
			*LootContainer->GetName());
		Inventory->ClearAll();
		return;
	}

	// Ensure the container has enough slots
	int32 ItemsTransferred = 0;

	for (int32 i = 0; i < Slots.Num(); i++)
	{
		if (!Slots[i].IsEmpty())
		{
			if (ContainerInventory->AddItemStack(Slots[i].ItemStack))
			{
				ItemsTransferred++;
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("DropInventoryOnDeath: Container full — %d x %s dropped on ground"),
					Slots[i].ItemStack.Count,
					Slots[i].ItemStack.Item ? *Slots[i].ItemStack.Item->DisplayName.ToString() : TEXT("Unknown"));
			}
		}
	}

	// Clear the dead player's inventory
	Inventory->ClearAll();

	// Broadcast death loot drop on the Death message channel
	BroadcastGameplayMessage(UWTags::Message_Death, Pawn, LootContainer,
		static_cast<float>(ItemsTransferred));

	UE_LOG(LogTemp, Log, TEXT("DropInventoryOnDeath: Player %s dropped %d item stacks at %s"),
		*Player->GetName(), ItemsTransferred, *SpawnLocation.ToString());
}

void AUWGameModeBase::LoadExperience()
{
	if (DefaultExperience.IsNull())
	{
		return;
	}

	AGameStateBase* GS = GameState;
	if (!GS)
	{
		return;
	}

	// Find or add the experience component on the GameState
	UModularExperienceComponent* ExperienceComp = GS->FindComponentByClass<UModularExperienceComponent>();
	if (!ExperienceComp)
	{
		ExperienceComp = NewObject<UModularExperienceComponent>(GS, TEXT("ExperienceComponent"));
		ExperienceComp->RegisterComponent();
	}

	// Convert TSoftObjectPtr to FPrimaryAssetId for experience loading
	const UModularExperienceDefinition* ExpDef = DefaultExperience.LoadSynchronous();
	if (!ExpDef)
	{
		return;
	}

	FPrimaryAssetId ExperienceId = ExpDef->GetPrimaryAssetId();
	ExperienceComp->SetCurrentExperience(ExperienceId);

	// Register callback for when experience finishes loading
	ExperienceComp->CallOrRegister_OnExperienceLoaded(
		FOnModularExperienceLoaded::FDelegate::CreateUObject(this, &AUWGameModeBase::OnExperienceLoaded));
}

void AUWGameModeBase::OnExperienceLoaded(const UModularExperienceDefinition* Experience)
{
	// Base implementation: log that experience loaded.
	// Subclasses can override to apply experience-specific configuration
	// (e.g., read pawn data, apply game feature settings).
	UE_LOG(LogTemp, Log, TEXT("UWGameMode: Experience loaded — %s"),
		Experience ? *Experience->GetName() : TEXT("NULL"));
}
