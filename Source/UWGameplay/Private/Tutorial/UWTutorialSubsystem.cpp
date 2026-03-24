// Copyright NALWorlds Team. All Rights Reserved.

#include "Tutorial/UWTutorialSubsystem.h"
#include "Tutorial/UWHintVolume.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformFileManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "UWGameplay.h"

// ============================================================================
// Lifecycle
// ============================================================================

void UUWTutorialSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	RegisterMessageListeners();

	UE_LOG(LogUWGameplay, Log, TEXT("TutorialSubsystem initialized"));
}

void UUWTutorialSubsystem::Deinitialize()
{
	UnregisterMessageListeners();

	Super::Deinitialize();
}

// ============================================================================
// FTickableGameObject
// ============================================================================

TStatId UUWTutorialSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWTutorialSubsystem, STATGROUP_Tickables);
}

void UUWTutorialSubsystem::Tick(float DeltaTime)
{
	if (ActiveTutorials.Num() == 0)
	{
		return;
	}

	// Iterate a copy of the keys because CompleteCurrentStep may modify the map
	TArray<FString> PlayerKeys;
	ActiveTutorials.GetKeys(PlayerKeys);

	for (const FString& PlayerKey : PlayerKeys)
	{
		FUWActiveTutorialState* State = ActiveTutorials.Find(PlayerKey);
		if (!State || !State->IsValid())
		{
			continue;
		}

		// Look up the player controller
		TWeakObjectPtr<APlayerController>* WeakPC = PlayerControllerMap.Find(PlayerKey);
		if (!WeakPC || !WeakPC->IsValid())
		{
			continue;
		}

		APlayerController* Player = WeakPC->Get();

		// Look up the sequence
		const FUWTutorialSequenceData* Sequence = RegisteredSequences.Find(State->SequenceID);
		if (!Sequence || !Sequence->Steps.IsValidIndex(State->CurrentStepIndex))
		{
			continue;
		}

		const FUWTutorialStep& CurrentStep = Sequence->Steps[State->CurrentStepIndex];

		if (CheckStepCondition(Player, CurrentStep, *State))
		{
			CompleteCurrentStep(PlayerKey, Player);
		}
	}

	// Clear per-frame notification buffers
	PendingInteractions.Empty();
	PendingItemCollections.Empty();
	PendingZoneEntries.Empty();
}

// ============================================================================
// Sequence Registration
// ============================================================================

void UUWTutorialSubsystem::RegisterSequence(const FUWTutorialSequenceData& Sequence)
{
	if (Sequence.SequenceID.IsNone())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("TutorialSubsystem: Cannot register sequence with empty ID"));
		return;
	}

	if (RegisteredSequences.Contains(Sequence.SequenceID))
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("TutorialSubsystem: Sequence '%s' already registered, ignoring"),
			*Sequence.SequenceID.ToString());
		return;
	}

	RegisteredSequences.Add(Sequence.SequenceID, Sequence);

	UE_LOG(LogUWGameplay, Log, TEXT("TutorialSubsystem: Registered sequence '%s' with %d steps"),
		*Sequence.SequenceID.ToString(), Sequence.Steps.Num());
}

void UUWTutorialSubsystem::UnregisterSequence(FName SequenceID)
{
	if (!RegisteredSequences.Contains(SequenceID))
	{
		return;
	}

	// Abort any active tutorials on this sequence
	TArray<FString> KeysToRemove;
	for (auto& Pair : ActiveTutorials)
	{
		if (Pair.Value.SequenceID == SequenceID)
		{
			KeysToRemove.Add(Pair.Key);
		}
	}
	for (const FString& Key : KeysToRemove)
	{
		ActiveTutorials.Remove(Key);
	}

	RegisteredSequences.Remove(SequenceID);

	UE_LOG(LogUWGameplay, Log, TEXT("TutorialSubsystem: Unregistered sequence '%s'"), *SequenceID.ToString());
}

TArray<FName> UUWTutorialSubsystem::GetAllSequences() const
{
	TArray<FName> Result;
	RegisteredSequences.GetKeys(Result);
	return Result;
}

bool UUWTutorialSubsystem::GetSequence(FName SequenceID, FUWTutorialSequenceData& OutSequence) const
{
	const FUWTutorialSequenceData* Found = RegisteredSequences.Find(SequenceID);
	if (Found)
	{
		OutSequence = *Found;
		return true;
	}
	return false;
}

// ============================================================================
// Tutorial Control
// ============================================================================

bool UUWTutorialSubsystem::StartTutorial(FName SequenceID, APlayerController* Player)
{
	if (!Player)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("TutorialSubsystem: StartTutorial called with null player"));
		return false;
	}

	const FUWTutorialSequenceData* Sequence = RegisteredSequences.Find(SequenceID);
	if (!Sequence)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("TutorialSubsystem: Sequence '%s' not registered"), *SequenceID.ToString());
		return false;
	}

	if (Sequence->Steps.Num() == 0)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("TutorialSubsystem: Sequence '%s' has no steps"), *SequenceID.ToString());
		return false;
	}

	const FString PlayerKey = GetPlayerKey(Player);
	CachePlayerController(Player);

	// Check if already active
	if (const FUWActiveTutorialState* Existing = ActiveTutorials.Find(PlayerKey))
	{
		if (Existing->IsValid())
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("TutorialSubsystem: Player %s already has an active tutorial '%s'"),
				*PlayerKey, *Existing->SequenceID.ToString());
			return false;
		}
	}

	// Check if already completed (and not replayable)
	if (!Sequence->bReplayable)
	{
		if (const TSet<FName>* Completed = CompletedTutorials.Find(PlayerKey))
		{
			if (Completed->Contains(SequenceID))
			{
				UE_LOG(LogUWGameplay, Verbose, TEXT("TutorialSubsystem: Player %s already completed non-replayable sequence '%s'"),
					*PlayerKey, *SequenceID.ToString());
				return false;
			}
		}
	}

	// Create active state
	FUWActiveTutorialState NewState;
	NewState.SequenceID = SequenceID;
	NewState.CurrentStepIndex = 0;
	const UGameInstance* GI = GetGameInstance();
	const UWorld* World = GI ? GI->GetWorld() : nullptr;
	NewState.StartTime = World ? World->GetTimeSeconds() : 0.0f;
	NewState.StepStartTime = NewState.StartTime;

	ActiveTutorials.Add(PlayerKey, NewState);

	// Fire events
	OnTutorialStarted.Broadcast(SequenceID, Player);
	OnStepChanged.Broadcast(SequenceID, Sequence->Steps[0], Player);

	UE_LOG(LogUWGameplay, Log, TEXT("TutorialSubsystem: Started tutorial '%s' for player %s"),
		*SequenceID.ToString(), *PlayerKey);

	return true;
}

void UUWTutorialSubsystem::SkipTutorial(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	const FString PlayerKey = GetPlayerKey(Player);
	FUWActiveTutorialState* State = ActiveTutorials.Find(PlayerKey);
	if (!State || !State->IsValid())
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("TutorialSubsystem: No active tutorial to skip for player %s"), *PlayerKey);
		return;
	}

	const FName SequenceID = State->SequenceID;

	MarkSkipped(PlayerKey, SequenceID);
	ActiveTutorials.Remove(PlayerKey);

	OnTutorialSkipped.Broadcast(SequenceID, Player);

	UE_LOG(LogUWGameplay, Log, TEXT("TutorialSubsystem: Player %s skipped tutorial '%s'"),
		*PlayerKey, *SequenceID.ToString());
}

void UUWTutorialSubsystem::AdvanceStep(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	const FString PlayerKey = GetPlayerKey(Player);
	CachePlayerController(Player);

	if (!ActiveTutorials.Contains(PlayerKey))
	{
		return;
	}

	CompleteCurrentStep(PlayerKey, Player);
}

// ============================================================================
// Queries
// ============================================================================

bool UUWTutorialSubsystem::GetCurrentStep(APlayerController* Player, FUWTutorialStep& OutStep) const
{
	if (!Player)
	{
		return false;
	}

	const FString PlayerKey = GetPlayerKey(Player);
	const FUWActiveTutorialState* State = ActiveTutorials.Find(PlayerKey);
	if (!State || !State->IsValid())
	{
		return false;
	}

	const FUWTutorialSequenceData* Sequence = RegisteredSequences.Find(State->SequenceID);
	if (!Sequence || !Sequence->Steps.IsValidIndex(State->CurrentStepIndex))
	{
		return false;
	}

	OutStep = Sequence->Steps[State->CurrentStepIndex];
	return true;
}

bool UUWTutorialSubsystem::GetActiveTutorialState(APlayerController* Player, FUWActiveTutorialState& OutState) const
{
	if (!Player)
	{
		return false;
	}

	const FString PlayerKey = GetPlayerKey(Player);
	const FUWActiveTutorialState* State = ActiveTutorials.Find(PlayerKey);
	if (!State || !State->IsValid())
	{
		return false;
	}

	OutState = *State;
	return true;
}

EUWTutorialState UUWTutorialSubsystem::GetTutorialState(APlayerController* Player, FName SequenceID) const
{
	if (!Player)
	{
		return EUWTutorialState::NotStarted;
	}

	const FString PlayerKey = GetPlayerKey(Player);

	// Check if currently active
	if (const FUWActiveTutorialState* State = ActiveTutorials.Find(PlayerKey))
	{
		if (State->IsValid() && State->SequenceID == SequenceID)
		{
			return EUWTutorialState::InProgress;
		}
	}

	// Check if completed
	if (const TSet<FName>* Completed = CompletedTutorials.Find(PlayerKey))
	{
		if (Completed->Contains(SequenceID))
		{
			return EUWTutorialState::Completed;
		}
	}

	// Check if skipped
	if (const TSet<FName>* Skipped = SkippedTutorials.Find(PlayerKey))
	{
		if (Skipped->Contains(SequenceID))
		{
			return EUWTutorialState::Skipped;
		}
	}

	return EUWTutorialState::NotStarted;
}

bool UUWTutorialSubsystem::IsTutorialComplete(APlayerController* Player, FName SequenceID) const
{
	if (!Player)
	{
		return false;
	}

	const FString PlayerKey = GetPlayerKey(Player);
	const TSet<FName>* Completed = CompletedTutorials.Find(PlayerKey);
	return Completed && Completed->Contains(SequenceID);
}

// ============================================================================
// Notifications from External Systems
// ============================================================================

void UUWTutorialSubsystem::NotifyInteraction(APlayerController* Player, AActor* InteractedActor)
{
	if (!Player || !InteractedActor)
	{
		return;
	}

	const FString PlayerKey = GetPlayerKey(Player);
	CachePlayerController(Player);
	PendingInteractions.Add(PlayerKey, InteractedActor);
}

void UUWTutorialSubsystem::NotifyItemCollected(APlayerController* Player, AActor* ItemActor)
{
	if (!Player || !ItemActor)
	{
		return;
	}

	const FString PlayerKey = GetPlayerKey(Player);
	CachePlayerController(Player);
	PendingItemCollections.Add(PlayerKey, ItemActor);
}

void UUWTutorialSubsystem::NotifyZoneEntered(APlayerController* Player, AUWHintVolume* Zone)
{
	if (!Player || !Zone)
	{
		return;
	}

	const FString PlayerKey = GetPlayerKey(Player);
	CachePlayerController(Player);
	PendingZoneEntries.Add(PlayerKey, Zone);
}

// ============================================================================
// Condition Checking
// ============================================================================

bool UUWTutorialSubsystem::CheckStepCondition(APlayerController* Player, const FUWTutorialStep& Step,
	const FUWActiveTutorialState& State) const
{
	if (!Player)
	{
		return false;
	}

	const FString PlayerKey = GetPlayerKey(Player);

	switch (Step.Condition)
	{
	case EUWTutorialStepCondition::EnterZone:
	{
		// Fulfilled when the player enters any UWHintVolume (notified via NotifyZoneEntered)
		return PendingZoneEntries.Contains(PlayerKey);
	}

	case EUWTutorialStepCondition::InteractWith:
	{
		// Check if the player interacted with the specific target actor
		const TWeakObjectPtr<AActor>* PendingActor = PendingInteractions.Find(PlayerKey);
		if (!PendingActor || !PendingActor->IsValid())
		{
			return false;
		}

		AActor* TargetActor = Step.ConditionTarget.Get();
		if (!TargetActor)
		{
			// If no specific target set, any interaction counts
			return true;
		}

		return PendingActor->Get() == TargetActor;
	}

	case EUWTutorialStepCondition::CollectItem:
	{
		return PendingItemCollections.Contains(PlayerKey);
	}

	case EUWTutorialStepCondition::ReachLocation:
	{
		APawn* Pawn = Player->GetPawn();
		if (!Pawn)
		{
			return false;
		}

		const float DistSq = FVector::DistSquared(Pawn->GetActorLocation(), Step.ConditionLocation);
		return DistSq <= FMath::Square(Step.ConditionRadius);
	}

	case EUWTutorialStepCondition::WaitTime:
	{
		const UGameInstance* GI = GetGameInstance();
		const UWorld* World = GI ? GI->GetWorld() : nullptr;
		if (!World)
		{
			return false;
		}

		const float ElapsedTime = World->GetTimeSeconds() - State.StepStartTime;
		return ElapsedTime >= Step.WaitDuration;
	}

	case EUWTutorialStepCondition::CustomTag:
	{
		// CustomTag conditions are checked via OnGameplayMessage callback
		// which calls CompleteCurrentStep directly. Here we return false
		// because if we reach this point, no matching message was received.
		return false;
	}

	case EUWTutorialStepCondition::KillEnemy:
	{
		// Kill conditions are event-driven via GameplayMessage system.
		// The OnGameplayMessage handler checks for kill messages.
		return false;
	}

	case EUWTutorialStepCondition::UseAbility:
	{
		// Ability conditions are event-driven via GameplayMessage system.
		return false;
	}

	default:
		return false;
	}
}

// ============================================================================
// Step Completion
// ============================================================================

void UUWTutorialSubsystem::CompleteCurrentStep(const FString& PlayerKey, APlayerController* Player)
{
	FUWActiveTutorialState* State = ActiveTutorials.Find(PlayerKey);
	if (!State || !State->IsValid())
	{
		return;
	}

	const FUWTutorialSequenceData* Sequence = RegisteredSequences.Find(State->SequenceID);
	if (!Sequence)
	{
		ActiveTutorials.Remove(PlayerKey);
		return;
	}

	const FName SequenceID = State->SequenceID;
	const int32 CompletedStepIndex = State->CurrentStepIndex;

	if (!Sequence->Steps.IsValidIndex(CompletedStepIndex))
	{
		ActiveTutorials.Remove(PlayerKey);
		return;
	}

	const FName CompletedStepID = Sequence->Steps[CompletedStepIndex].StepID;

	// Fire step completed event
	OnStepCompleted.Broadcast(SequenceID, CompletedStepID, Player);

	UE_LOG(LogUWGameplay, Verbose, TEXT("TutorialSubsystem: Player %s completed step '%s' in '%s'"),
		*PlayerKey, *CompletedStepID.ToString(), *SequenceID.ToString());

	// Advance to the next step
	const int32 NextStepIndex = CompletedStepIndex + 1;

	if (NextStepIndex >= Sequence->Steps.Num())
	{
		// All steps completed — tutorial is done
		MarkCompleted(PlayerKey, SequenceID);
		ActiveTutorials.Remove(PlayerKey);

		OnTutorialCompleted.Broadcast(SequenceID, Player);

		// Broadcast completion reward as a GameplayMessage if configured
		if (Sequence->CompletionReward.IsValid())
		{
			if (UUWGameplayMessageSubsystem* MsgSub = UUWGameplayMessageSubsystem::Get(this))
			{
				FUWGameplayMessage Msg;
				Msg.Channel = Sequence->CompletionReward;
				Msg.Source = Player->GetPawn();
				Msg.Target = Player->GetPawn();
				Msg.bFlag = true;
				MsgSub->BroadcastMessage(Sequence->CompletionReward, Msg);
			}
		}

		UE_LOG(LogUWGameplay, Log, TEXT("TutorialSubsystem: Player %s completed tutorial '%s'"),
			*PlayerKey, *SequenceID.ToString());
	}
	else
	{
		// Move to the next step
		State->CurrentStepIndex = NextStepIndex;
		const UGameInstance* GI = GetGameInstance();
		const UWorld* World = GI ? GI->GetWorld() : nullptr;
		State->StepStartTime = World ? World->GetTimeSeconds() : 0.0f;

		OnStepChanged.Broadcast(SequenceID, Sequence->Steps[NextStepIndex], Player);

		UE_LOG(LogUWGameplay, Verbose, TEXT("TutorialSubsystem: Player %s advanced to step %d ('%s') in '%s'"),
			*PlayerKey, NextStepIndex, *Sequence->Steps[NextStepIndex].StepID.ToString(), *SequenceID.ToString());
	}
}

// ============================================================================
// Completion Tracking
// ============================================================================

void UUWTutorialSubsystem::MarkCompleted(const FString& PlayerKey, FName SequenceID)
{
	CompletedTutorials.FindOrAdd(PlayerKey).Add(SequenceID);
	// Remove from skipped if it was there
	if (TSet<FName>* Skipped = SkippedTutorials.Find(PlayerKey))
	{
		Skipped->Remove(SequenceID);
	}
}

void UUWTutorialSubsystem::MarkSkipped(const FString& PlayerKey, FName SequenceID)
{
	SkippedTutorials.FindOrAdd(PlayerKey).Add(SequenceID);
}

// ============================================================================
// Gameplay Message Integration
// ============================================================================

void UUWTutorialSubsystem::RegisterMessageListeners()
{
	UUWGameplayMessageSubsystem* MsgSub = UUWGameplayMessageSubsystem::Get(this);
	if (!MsgSub)
	{
		return;
	}

	// Listen on broad channels that cover kill, ability, and custom tag events.
	// We use the root UW.Message tag to capture all gameplay messages,
	// then filter inside OnGameplayMessage based on the active tutorial steps.
	const FGameplayTag RootMessageTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Message")), false);
	if (RootMessageTag.IsValid())
	{
		FUWMessageListenerHandle Handle = MsgSub->ListenForMessage(RootMessageTag,
			[this](FGameplayTag Channel, const FUWGameplayMessage& Message)
			{
				OnGameplayMessage(Channel, Message);
			});
		MessageListenerHandles.Add(Handle);
	}
}

void UUWTutorialSubsystem::UnregisterMessageListeners()
{
	UUWGameplayMessageSubsystem* MsgSub = UUWGameplayMessageSubsystem::Get(this);
	if (!MsgSub)
	{
		MessageListenerHandles.Empty();
		return;
	}

	for (const FUWMessageListenerHandle& Handle : MessageListenerHandles)
	{
		MsgSub->StopListening(Handle);
	}
	MessageListenerHandles.Empty();
}

void UUWTutorialSubsystem::OnGameplayMessage(FGameplayTag Channel, const FUWGameplayMessage& Message)
{
	if (ActiveTutorials.Num() == 0)
	{
		return;
	}

	// Check each active tutorial to see if this message fulfills a condition
	TArray<FString> PlayerKeys;
	ActiveTutorials.GetKeys(PlayerKeys);

	for (const FString& PlayerKey : PlayerKeys)
	{
		FUWActiveTutorialState* State = ActiveTutorials.Find(PlayerKey);
		if (!State || !State->IsValid())
		{
			continue;
		}

		TWeakObjectPtr<APlayerController>* WeakPC = PlayerControllerMap.Find(PlayerKey);
		if (!WeakPC || !WeakPC->IsValid())
		{
			continue;
		}

		APlayerController* Player = WeakPC->Get();

		const FUWTutorialSequenceData* Sequence = RegisteredSequences.Find(State->SequenceID);
		if (!Sequence || !Sequence->Steps.IsValidIndex(State->CurrentStepIndex))
		{
			continue;
		}

		const FUWTutorialStep& CurrentStep = Sequence->Steps[State->CurrentStepIndex];

		// Check if the message source belongs to this player
		bool bIsPlayerMessage = false;
		if (Message.Source && Player->GetPawn())
		{
			bIsPlayerMessage = (Message.Source == Player->GetPawn());
		}

		switch (CurrentStep.Condition)
		{
		case EUWTutorialStepCondition::CustomTag:
		{
			// Check if the message channel matches the condition tag (hierarchical match)
			if (CurrentStep.ConditionTag.IsValid() && Channel.MatchesTag(CurrentStep.ConditionTag))
			{
				if (bIsPlayerMessage || !Message.Source)
				{
					CompleteCurrentStep(PlayerKey, Player);
				}
			}
			break;
		}

		case EUWTutorialStepCondition::KillEnemy:
		{
			// Look for kill-related message channels
			static const FGameplayTag KillTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Message.Kill")), false);
			if (KillTag.IsValid() && Channel.MatchesTag(KillTag) && bIsPlayerMessage)
			{
				CompleteCurrentStep(PlayerKey, Player);
			}
			break;
		}

		case EUWTutorialStepCondition::UseAbility:
		{
			// Look for ability activation messages
			static const FGameplayTag AbilityTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Message.Ability")), false);
			if (AbilityTag.IsValid() && Channel.MatchesTag(AbilityTag) && bIsPlayerMessage)
			{
				CompleteCurrentStep(PlayerKey, Player);
			}
			break;
		}

		default:
			break;
		}
	}
}

// ============================================================================
// Internal Helpers
// ============================================================================

FString UUWTutorialSubsystem::GetPlayerKey(APlayerController* PC)
{
	if (!PC)
	{
		return FString();
	}

	if (PC->PlayerState)
	{
		return PC->PlayerState->GetUniqueId().ToString();
	}

	return PC->GetName();
}

void UUWTutorialSubsystem::CachePlayerController(APlayerController* PC)
{
	if (!PC)
	{
		return;
	}

	const FString Key = GetPlayerKey(PC);
	PlayerControllerMap.Add(Key, PC);
}

// ============================================================================
// Persistence
// ============================================================================

FString UUWTutorialSubsystem::GetSaveFilePath(const FString& PlayerKey) const
{
	// Sanitize player key for filesystem
	FString SafeKey = PlayerKey;
	SafeKey.ReplaceCharInline(TEXT(':'), TEXT('_'));
	SafeKey.ReplaceCharInline(TEXT('/'), TEXT('_'));
	SafeKey.ReplaceCharInline(TEXT('\\'), TEXT('_'));
	SafeKey.ReplaceCharInline(TEXT('|'), TEXT('_'));

	return FPaths::ProjectSavedDir() / TEXT("Tutorials") / FString::Printf(TEXT("%s.json"), *SafeKey);
}

void UUWTutorialSubsystem::SaveProgress(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	const FString PlayerKey = GetPlayerKey(Player);
	const FString FilePath = GetSaveFilePath(PlayerKey);

	// Ensure directory exists
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	PlatformFile.CreateDirectoryTree(*FPaths::GetPath(FilePath));

	// Build JSON
	TSharedPtr<FJsonObject> RootObj = MakeShared<FJsonObject>();
	RootObj->SetStringField(TEXT("playerKey"), PlayerKey);
	RootObj->SetNumberField(TEXT("version"), 1);
	RootObj->SetStringField(TEXT("savedAt"), FDateTime::Now().ToIso8601());

	// Completed tutorials
	TArray<TSharedPtr<FJsonValue>> CompletedArray;
	if (const TSet<FName>* Completed = CompletedTutorials.Find(PlayerKey))
	{
		for (const FName& ID : *Completed)
		{
			CompletedArray.Add(MakeShared<FJsonValueString>(ID.ToString()));
		}
	}
	RootObj->SetArrayField(TEXT("completed"), CompletedArray);

	// Skipped tutorials
	TArray<TSharedPtr<FJsonValue>> SkippedArray;
	if (const TSet<FName>* Skipped = SkippedTutorials.Find(PlayerKey))
	{
		for (const FName& ID : *Skipped)
		{
			SkippedArray.Add(MakeShared<FJsonValueString>(ID.ToString()));
		}
	}
	RootObj->SetArrayField(TEXT("skipped"), SkippedArray);

	// Serialize
	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	if (FJsonSerializer::Serialize(RootObj.ToSharedRef(), Writer))
	{
		if (FFileHelper::SaveStringToFile(OutputString, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			UE_LOG(LogUWGameplay, Log, TEXT("TutorialSubsystem: Saved progress for player %s to %s"),
				*PlayerKey, *FilePath);
		}
		else
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("TutorialSubsystem: Failed to write save file '%s'"), *FilePath);
		}
	}
}

void UUWTutorialSubsystem::LoadProgress(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	const FString PlayerKey = GetPlayerKey(Player);
	CachePlayerController(Player);
	const FString FilePath = GetSaveFilePath(PlayerKey);

	FString JsonString;
	if (!FFileHelper::LoadFileToString(JsonString, *FilePath))
	{
		// No save file yet — first time player
		return;
	}

	TSharedPtr<FJsonObject> RootObj;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);
	if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("TutorialSubsystem: Failed to parse save file '%s'"), *FilePath);
		return;
	}

	// Load completed tutorials
	TSet<FName>& Completed = CompletedTutorials.FindOrAdd(PlayerKey);
	Completed.Empty();
	const TArray<TSharedPtr<FJsonValue>>* CompletedArray = nullptr;
	if (RootObj->TryGetArrayField(TEXT("completed"), CompletedArray) && CompletedArray)
	{
		for (const TSharedPtr<FJsonValue>& Val : *CompletedArray)
		{
			FString Str;
			if (Val.IsValid() && Val->TryGetString(Str))
			{
				Completed.Add(FName(*Str));
			}
		}
	}

	// Load skipped tutorials
	TSet<FName>& Skipped = SkippedTutorials.FindOrAdd(PlayerKey);
	Skipped.Empty();
	const TArray<TSharedPtr<FJsonValue>>* SkippedArray = nullptr;
	if (RootObj->TryGetArrayField(TEXT("skipped"), SkippedArray) && SkippedArray)
	{
		for (const TSharedPtr<FJsonValue>& Val : *SkippedArray)
		{
			FString Str;
			if (Val.IsValid() && Val->TryGetString(Str))
			{
				Skipped.Add(FName(*Str));
			}
		}
	}

	UE_LOG(LogUWGameplay, Log, TEXT("TutorialSubsystem: Loaded progress for player %s — %d completed, %d skipped"),
		*PlayerKey, Completed.Num(), Skipped.Num());
}
