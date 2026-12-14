// Copyright NALWorlds Team. All Rights Reserved.

#include "Jobs/UWJobSubsystem.h"

#include "Core/UWGameplayMessageSubsystem.h"
#include "Core/UWJobGameplayTags.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectIterator.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Quest/UWQuest.h"
#include "Quest/UWQuestComponent.h"

// Economy and levelling are still reached by reflection: UWGameplay has no
// dependency on the modules that own them, and adding one for two calls would
// couple the game-mode layer to the progression layer wholesale.
//
// Quests are NOT one of those cases, and used to be treated as if they were.
// UWGameplay already lists UWProgression as a public dependency (UWSaveHelpers.h
// includes UWQuestComponent.h), so the quest bridge below is a direct call. The
// reflection version looked for a class that does not exist and therefore never
// dispatched anything -- see UWLife/docs/DUPLICATES_AND_OWNERSHIP.md section 3.
//
// Paycheck observation: rather than wait for FUWCoreDelegates to gain a
// permanent slot, UUWJobSubsystem now declares a local static
// FOnPaycheckPaid delegate (see UWJobSubsystem.h) and broadcasts it whenever
// a paycheck is credited.  Subscribers that previously had no hook (analytics,
// achievement systems) can bind via UUWJobSubsystem::GetOnPaycheckPaidDelegate().

// Definition of the static delegate declared in the header.
FOnPaycheckPaid UUWJobSubsystem::OnPaycheckPaid;

void UUWJobSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UUWJobSubsystem::Deinitialize()
{
	Super::Deinitialize();
}

// ---------------------------------------------------------------------------
// Save / Load
// ---------------------------------------------------------------------------

void UUWJobSubsystem::WriteSaveData(FMemoryWriter& Ar)
{
	FString CurrentJobPath = CurrentJob.ToSoftObjectPath().ToString();
	Ar << CurrentJobPath;
	Ar << ShiftStartTime;
	Ar << CompletedShiftsCount;

	int32 NumRecords = CareerHistory.Num();
	Ar << NumRecords;
	for (FUWJobRecord& Record : CareerHistory)
	{
		Ar << Record.JobID;
		Ar << Record.CompletedAt;
		Ar << Record.PaymentReceived;
		Ar << Record.XPReceived;
	}

	int32 NumCompleted = CompletedJobIDs.Num();
	Ar << NumCompleted;
	for (FName Name : CompletedJobIDs)
	{
		Ar << Name;
	}
}

void UUWJobSubsystem::ReadSaveData(FMemoryReader& Ar)
{
	FString CurrentJobPath;
	Ar << CurrentJobPath;
	CurrentJob = TSoftObjectPtr<UUWJobDefinition>(FSoftObjectPath(CurrentJobPath));

	Ar << ShiftStartTime;
	Ar << CompletedShiftsCount;

	CareerHistory.Reset();
	int32 NumRecords = 0;
	Ar << NumRecords;
	for (int32 i = 0; i < NumRecords; ++i)
	{
		FUWJobRecord Record;
		Ar << Record.JobID;
		Ar << Record.CompletedAt;
		Ar << Record.PaymentReceived;
		Ar << Record.XPReceived;
		CareerHistory.Add(Record);
	}

	CompletedJobIDs.Reset();
	int32 NumCompleted = 0;
	Ar << NumCompleted;
	for (int32 i = 0; i < NumCompleted; ++i)
	{
		FName Name;
		Ar << Name;
		CompletedJobIDs.Add(Name);
	}
}

// ---------------------------------------------------------------------------
// Operations
// ---------------------------------------------------------------------------

bool UUWJobSubsystem::StartShift(UUWJobDefinition* Job)
{
	if (!Job)
	{
		return false;
	}

	if (!IsEligibleForJob(Job))
	{
		return false;
	}

	if (!CurrentJob.IsNull())
	{
		// Already on a shift — caller must EndShift first.
		return false;
	}

	CurrentJob = Job;
	ShiftStartTime = FDateTime::UtcNow();

	DispatchJobTasks(*Job);

	OnShiftStarted.Broadcast(Job);

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UUWGameplayMessageSubsystem* Bus = GI->GetSubsystem<UUWGameplayMessageSubsystem>())
		{
			FUWGameplayMessage Message;
			Message.Channel = UWTags::Job_Event_ShiftStarted;
			Message.Metadata.Add(TEXT("JobID"), Job->JobID.ToString());
			Bus->BroadcastMessage(UWTags::Job_Event_ShiftStarted, Message);
		}
	}

	return true;
}

bool UUWJobSubsystem::EndShift()
{
	UUWJobDefinition* Job = CurrentJob.LoadSynchronous();
	if (!Job)
	{
		return false;
	}

	const float ElapsedSeconds = (float)(FDateTime::UtcNow() - ShiftStartTime).GetTotalSeconds();
	const float RequiredSeconds = FMath::Max(Job->ShiftDurationMinutes * 60.f, 1.f);
	if (ElapsedSeconds < RequiredSeconds)
	{
		return false;
	}

	const int64 Pay = Job->PaycheckAmount;
	const float XP = Job->XPRewardOnShiftComplete;

	ApplyPaycheck(*Job);
	ApplyXPReward(*Job);

	FUWJobRecord Record;
	Record.JobID = Job->JobID;
	Record.CompletedAt = FDateTime::UtcNow();
	Record.PaymentReceived = Pay;
	Record.XPReceived = XP;
	CareerHistory.Add(Record);

	CompletedShiftsCount += 1;
	const bool bFirstCompletion = !CompletedJobIDs.Contains(Job->JobID);
	CompletedJobIDs.Add(Job->JobID);

	const FName CompletedID = Job->JobID;
	CurrentJob.Reset();
	ShiftStartTime = FDateTime();

	OnShiftComplete.Broadcast(Pay, XP);

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UUWGameplayMessageSubsystem* Bus = GI->GetSubsystem<UUWGameplayMessageSubsystem>())
		{
			FUWGameplayMessage Message;
			Message.Channel = UWTags::Job_Event_ShiftComplete;
			Message.IntValue = (int32)Pay;
			Message.Value = XP;
			Message.Metadata.Add(TEXT("JobID"), CompletedID.ToString());
			Bus->BroadcastMessage(UWTags::Job_Event_ShiftComplete, Message);
		}
	}

	// Promotion check: any newly-eligible job whose entire prereq list now
	// passes triggers OnPromotionUnlocked.  We scan all loaded UUWJobDefinition
	// CDOs.  Heavy scans are gated behind first-completion of THIS job to
	// avoid per-shift cost.
	if (bFirstCompletion)
	{
		for (TObjectIterator<UUWJobDefinition> It; It; ++It)
		{
			UUWJobDefinition* Candidate = *It;
			if (!Candidate || Candidate == Job) continue;
			if (Candidate->PrerequisiteJobs.Num() == 0) continue;
			if (!Candidate->PrerequisiteJobs.Contains(CompletedID)) continue;
			if (IsEligibleForJob(Candidate))
			{
				OnPromotionUnlocked.Broadcast(Candidate);
			}
		}
	}

	return true;
}

float UUWJobSubsystem::GetTimeRemaining() const
{
	UUWJobDefinition* Job = CurrentJob.Get();
	if (!Job)
	{
		return 0.f;
	}

	const float Elapsed = (float)(FDateTime::UtcNow() - ShiftStartTime).GetTotalSeconds();
	const float Required = Job->ShiftDurationMinutes * 60.f;
	return FMath::Max(0.f, Required - Elapsed);
}

bool UUWJobSubsystem::IsEligibleForJob(UUWJobDefinition* Job) const
{
	if (!Job)
	{
		return false;
	}

	for (const FName& Prereq : Job->PrerequisiteJobs)
	{
		if (!CompletedJobIDs.Contains(Prereq))
		{
			return false;
		}
	}
	return true;
}

// ---------------------------------------------------------------------------
// Cross-module bridges (resolved by name to avoid hard deps)
// ---------------------------------------------------------------------------

void UUWJobSubsystem::ApplyPaycheck(const UUWJobDefinition& Job)
{
	if (Job.PaycheckCurrencyID.IsNone() || Job.PaycheckAmount <= 0)
	{
		return;
	}

	UGameInstance* GI = GetGameInstance();
	if (!GI)
	{
		return;
	}

	// UUWEconomySubsystem lives in UWProgression. Resolve it dynamically by
	// class name. If absent (e.g. GFP not loaded), the paycheck silently
	// no-ops — caller can hook OnShiftComplete to surface the failure.
	const TArray<UGameInstanceSubsystem*> Subs = GI->GetSubsystemArrayCopy<UGameInstanceSubsystem>();
	for (UGameInstanceSubsystem* Sub : Subs)
	{
		if (!Sub) continue;
		const UClass* Cls = Sub->GetClass();
		if (!Cls) continue;
		if (Cls->GetName() == TEXT("UWEconomySubsystem"))
		{
			// Find the AddCurrency function via reflection. Signature on the
			// real subsystem: bool AddCurrency(FName, int64, EUWTransactionType).
			UFunction* AddFn = Cls->FindFunctionByName(TEXT("AddCurrency"));
			if (AddFn)
			{
				struct FParams
				{
					FName CurrencyID;
					int64 Amount;
					uint8 Reason;
					bool bReturnValue;
				};
				FParams Params;
				Params.CurrencyID = Job.PaycheckCurrencyID;
				Params.Amount = Job.PaycheckAmount;
				Params.Reason = 0; // 0 = Reward in EUWTransactionType (defensive default)
				Params.bReturnValue = false;
				Sub->ProcessEvent(AddFn, &Params);

				if (Params.bReturnValue)
				{
					// Broadcast paycheck-paid so analytics / achievement
					// systems can react without round-tripping through BP.
					FString PlayerId;
					if (APlayerController* PC = GI->GetFirstLocalPlayerController())
					{
						if (APlayerState* PS = PC->PlayerState)
						{
							PlayerId = PS->GetUniqueId().ToString();
						}
						else
						{
							PlayerId = PC->GetName();
						}
					}
					OnPaycheckPaid.Broadcast(PlayerId, Job.JobID, (int32)Job.PaycheckAmount);
				}
			}
			break;
		}
	}
}

void UUWJobSubsystem::ApplyXPReward(const UUWJobDefinition& Job)
{
	if (Job.XPRewardOnShiftComplete <= 0.f)
	{
		return;
	}

	UGameInstance* GI = GetGameInstance();
	if (!GI)
	{
		return;
	}

	APlayerController* PC = GI->GetFirstLocalPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}

	// UUWLevelingComponent lives in UWProgression.  Find by class name.
	// AddXP signature: void AddXP(int32 Amount, FGameplayTag Source).
	// FGameplayTag is a USTRUCT — ProcessEvent serialises it correctly when
	// the params struct lays out the fields in declaration order, so we can
	// call it via reflection just like any other UFUNCTION (see
	// UWAgentCommands_Player.cpp::TryActivateAbilityByTag for the same
	// pattern with FGameplayTag-by-value).
	for (UActorComponent* Comp : Pawn->GetComponents())
	{
		if (!Comp) continue;
		const UClass* Cls = Comp->GetClass();
		if (!Cls) continue;
		if (Cls->GetName() == TEXT("UWLevelingComponent"))
		{
			UFunction* AddXP = Cls->FindFunctionByName(TEXT("AddXP"));
			if (AddXP)
			{
				struct FParams
				{
					int32 Amount;
					FGameplayTag Source;
				};
				FParams Params;
				Params.Amount = (int32)Job.XPRewardOnShiftComplete;

				// Build the FGameplayTag source.  Job definitions don't
				// currently expose an XP source tag, so fall back to the
				// generic shift-complete event tag when available.  The
				// real subsystem only needs a stable tag for analytics
				// bucketing, not a specific category.
				Params.Source = UWTags::Job_Event_ShiftComplete.GetTag();

				Comp->ProcessEvent(AddXP, &Params);
				UE_LOG(LogTemp, Verbose, TEXT("[UWJob] Awarded %d XP via UWLevelingComponent"), Params.Amount);
			}
			return;
		}
	}
}

void UUWJobSubsystem::DispatchJobTasks(const UUWJobDefinition& Job)
{
	if (Job.JobTaskQuestIDs.Num() == 0)
	{
		return;
	}

	// This used to hunt for a subsystem named "UWQuestSubsystem" by reflection.
	// No such class has ever existed in this plugin, so the loop always fell
	// through and every job silently dispatched zero quests. The live runtime is
	// UUWQuestComponent on the player's pawn — and UWGameplay already depends on
	// UWProgression publicly, so there was never a reason to go through
	// reflection at all.
	UUWQuestComponent* QuestComponent = nullptr;
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UWorld* World = GI->GetWorld())
		{
			if (const APlayerController* PC = World->GetFirstPlayerController())
			{
				if (const APawn* Pawn = PC->GetPawn())
				{
					QuestComponent = Pawn->FindComponentByClass<UUWQuestComponent>();
				}
			}
		}
	}

	if (!QuestComponent)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[UWJob] Job '%s' has %d task quest(s) but the player pawn has no UWQuestComponent; ")
			TEXT("no quests were dispatched."),
			*Job.JobID.ToString(), Job.JobTaskQuestIDs.Num());
		return;
	}

	for (FName QuestID : Job.JobTaskQuestIDs)
	{
		UUWQuest* Quest = UUWQuest::FindByID(QuestID);
		if (!Quest)
		{
			// Loud on purpose: a job pointing at a quest that does not exist is a
			// data error, and the previous silence is what hid it.
			UE_LOG(LogTemp, Warning,
				TEXT("[UWJob] Job '%s' references quest '%s', which no UWQuest asset declares."),
				*Job.JobID.ToString(), *QuestID.ToString());
			continue;
		}

		if (!QuestComponent->AcceptQuest(Quest))
		{
			UE_LOG(LogTemp, Verbose,
				TEXT("[UWJob] Quest '%s' was not accepted (already active, completed, or requirements unmet)."),
				*QuestID.ToString());
		}
	}
}
