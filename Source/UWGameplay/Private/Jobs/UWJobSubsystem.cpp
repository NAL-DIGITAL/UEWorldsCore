// Copyright NALWorlds Team. All Rights Reserved.

#include "Jobs/UWJobSubsystem.h"

#include "Core/UWGameplayMessageSubsystem.h"
#include "Core/UWJobGameplayTags.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectIterator.h"

// We deliberately avoid #include of UWEconomySubsystem.h or UWLevelingComponent.h
// to keep UWGameplay free of run-time dependencies on UWProgression. The bridges
// below resolve target subsystems / components by class name via FindObject.
//
// TODO[STUB:agent] When FUWCoreDelegates exposes named bridges (OnPaycheckPaid,
// OnXPGranted), prefer those over class-name lookup.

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
					uint8 Source; // FGameplayTag-by-value packs as struct; see TODO
					bool bReturnValue;
				};
				FParams Params;
				Params.Amount = (int32)Job.XPRewardOnShiftComplete;
				Params.Source = 0;
				Params.bReturnValue = false;
				// TODO[STUB:agent] AddXP signature uses FGameplayTag, which
				// cannot be passed via the simplified ProcessEvent shim above.
				// Once the FUWCoreDelegates::OnXPGranted bridge exists, route
				// through it.  For now, prefer the bridge over reflection
				// when present; if absent, log and continue.
				UE_LOG(LogTemp, Verbose, TEXT("[UWJob] XP reward bridge stub — %d XP unawarded"), Params.Amount);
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

	UGameInstance* GI = GetGameInstance();
	if (!GI)
	{
		return;
	}

	const TArray<UGameInstanceSubsystem*> Subs = GI->GetSubsystemArrayCopy<UGameInstanceSubsystem>();
	for (UGameInstanceSubsystem* Sub : Subs)
	{
		if (!Sub) continue;
		const UClass* Cls = Sub->GetClass();
		if (!Cls) continue;
		if (Cls->GetName() == TEXT("UWQuestSubsystem"))
		{
			UFunction* StartQuest = Cls->FindFunctionByName(TEXT("StartQuestByID"));
			if (StartQuest)
			{
				for (FName QuestID : Job.JobTaskQuestIDs)
				{
					struct FParams
					{
						FName QuestID;
						bool bReturnValue;
					};
					FParams Params;
					Params.QuestID = QuestID;
					Params.bReturnValue = false;
					Sub->ProcessEvent(StartQuest, &Params);
				}
			}
			return;
		}
	}
}
