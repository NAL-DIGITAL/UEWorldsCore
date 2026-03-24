// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWCodeLock.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UWObjects.h"

AUWCodeLock::AUWCodeLock()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	LockMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LockMesh"));
	LockMesh->SetupAttachment(Root);
	LockMesh->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(Root);
	InteractionBox->SetBoxExtent(FVector(100.0f, 100.0f, 100.0f));
	InteractionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionBox->SetGenerateOverlapEvents(true);
}

void AUWCodeLock::BeginPlay()
{
	Super::BeginPlay();
}

void AUWCodeLock::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWCodeLock, EnteredCode);
	DOREPLIFETIME(AUWCodeLock, FailedAttempts);
	DOREPLIFETIME(AUWCodeLock, bLockedOut);
	DOREPLIFETIME(AUWCodeLock, bUnlocked);
}

void AUWCodeLock::OnRep_EnteredCode()
{
	// Client visual update for entered digits
}

void AUWCodeLock::OnRep_LockedOut()
{
	if (bLockedOut)
	{
		K2_OnLockoutStarted();
	}
	else
	{
		K2_OnLockoutEnded();
	}
}

void AUWCodeLock::OnRep_Unlocked()
{
	if (bUnlocked)
	{
		K2_OnCodeUnlocked();
	}
}

void AUWCodeLock::EnterDigit(int32 Digit)
{
	if (!HasAuthority())
	{
		return;
	}

	if (bUnlocked || bLockedOut || IsDisabled() || !IsActive())
	{
		return;
	}

	// Clamp digit to 0-9
	Digit = FMath::Clamp(Digit, 0, 9);

	EnteredCode += FString::FromInt(Digit);
	K2_OnDigitEntered(Digit, EnteredCode);

	UE_LOG(LogUWObjects, Verbose, TEXT("CodeLock %s: Digit %d entered, current entry: %s"),
		*GetName(), Digit, *EnteredCode);

	// Auto-check when we reach the code length
	if (EnteredCode.Len() >= Code.Len())
	{
		CheckCode();
	}
}

void AUWCodeLock::ClearEntry()
{
	if (!HasAuthority())
	{
		return;
	}

	EnteredCode.Empty();
	CurrentDigitCycle = 0;
}

void AUWCodeLock::CheckCode()
{
	if (EnteredCode == Code)
	{
		// Correct code!
		bUnlocked = true;

		OnCodeUnlocked.Broadcast(this);
		K2_OnCodeUnlocked();

		// Send unlock signal
		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("Unlocked"));
		Payload.bBoolValue = true;
		Payload.Value = 1.0f;
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("Unlocked")), Payload);

		UE_LOG(LogUWObjects, Log, TEXT("CodeLock %s: UNLOCKED!"), *GetName());

		if (bResetOnSuccess)
		{
			// Schedule a re-lock
			bUnlocked = false;
			EnteredCode.Empty();
			FailedAttempts = 0;
		}
		else
		{
			EnteredCode.Empty();
		}
	}
	else
	{
		// Wrong code
		FailedAttempts++;
		const int32 Remaining = FMath::Max(0, MaxAttempts - FailedAttempts);

		OnCodeFailed.Broadcast(this, Remaining);
		K2_OnCodeFailed(Remaining);

		// Send failed signal
		FUWSignalPayload FailPayload;
		FailPayload.SignalName = FName(TEXT("Failed"));
		FailPayload.bBoolValue = false;
		FailPayload.Value = static_cast<float>(Remaining);
		FailPayload.RelatedActor = this;
		SendSignal(FName(TEXT("Failed")), FailPayload);

		EnteredCode.Empty();

		UE_LOG(LogUWObjects, Verbose, TEXT("CodeLock %s: Wrong code. %d attempts remaining."),
			*GetName(), Remaining);

		// Check for lockout
		if (FailedAttempts >= MaxAttempts)
		{
			bLockedOut = true;

			OnLockout.Broadcast(this);
			K2_OnLockoutStarted();

			// Send lockout signal
			FUWSignalPayload LockoutPayload;
			LockoutPayload.SignalName = FName(TEXT("LockedOut"));
			LockoutPayload.bBoolValue = true;
			LockoutPayload.RelatedActor = this;
			SendSignal(FName(TEXT("LockedOut")), LockoutPayload);

			// Start lockout timer
			if (GetWorld() && LockoutTime > 0.0f)
			{
				GetWorld()->GetTimerManager().SetTimer(
					LockoutTimerHandle,
					this,
					&AUWCodeLock::EndLockout,
					LockoutTime,
					false
				);
			}

			UE_LOG(LogUWObjects, Log, TEXT("CodeLock %s: LOCKED OUT for %.1f seconds"),
				*GetName(), LockoutTime);
		}
	}
}

void AUWCodeLock::EndLockout()
{
	bLockedOut = false;
	FailedAttempts = 0;
	EnteredCode.Empty();

	K2_OnLockoutEnded();

	UE_LOG(LogUWObjects, Verbose, TEXT("CodeLock %s: Lockout ended"), *GetName());
}

void AUWCodeLock::ForceUnlock()
{
	if (!HasAuthority())
	{
		return;
	}

	bUnlocked = true;
	bLockedOut = false;
	EnteredCode.Empty();

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(LockoutTimerHandle);
	}

	OnCodeUnlocked.Broadcast(this);
	K2_OnCodeUnlocked();

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Unlocked"));
	Payload.bBoolValue = true;
	Payload.Value = 1.0f;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("Unlocked")), Payload);
}

void AUWCodeLock::ForceLock()
{
	if (!HasAuthority())
	{
		return;
	}

	bUnlocked = false;
	EnteredCode.Empty();
	FailedAttempts = 0;
	bLockedOut = false;

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(LockoutTimerHandle);
	}

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Locked"));
	Payload.bBoolValue = false;
	Payload.Value = 0.0f;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("Locked")), Payload);
}

bool AUWCodeLock::CanInteract_Implementation(AActor* InInstigator) const
{
	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (bUnlocked || bLockedOut)
	{
		return false;
	}

	return true;
}

bool AUWCodeLock::Interact_Implementation(AActor* InInstigator)
{
	if (!CanInteract_Implementation(InInstigator))
	{
		return false;
	}

	// Each interaction cycles through digits 0-9
	EnterDigit(CurrentDigitCycle);
	CurrentDigitCycle = (CurrentDigitCycle + 1) % 10;

	return true;
}

FText AUWCodeLock::GetInteractionText_Implementation() const
{
	if (bUnlocked)
	{
		return FText::FromString(TEXT("(Unlocked)"));
	}

	if (bLockedOut)
	{
		return FText::FromString(TEXT("(Locked Out)"));
	}

	if (EnteredCode.Len() > 0)
	{
		// Show entered digits as asterisks
		FString Display;
		for (int32 i = 0; i < EnteredCode.Len(); ++i)
		{
			Display += TEXT("*");
		}
		for (int32 i = EnteredCode.Len(); i < Code.Len(); ++i)
		{
			Display += TEXT("_");
		}
		return FText::Format(NSLOCTEXT("UWCodeLock", "EntryFormat", "Code: {0}"), FText::FromString(Display));
	}

	return InteractionPrompt;
}

void AUWCodeLock::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("EnterDigit")))
	{
		EnterDigit(static_cast<int32>(Payload.Value));
	}
	else if (SignalName == FName(TEXT("Clear")))
	{
		ClearEntry();
	}
	else if (SignalName == FName(TEXT("ForceUnlock")))
	{
		ForceUnlock();
	}
	else if (SignalName == FName(TEXT("ForceLock")))
	{
		ForceLock();
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
}

void AUWCodeLock::Reset()
{
	Super::Reset();

	bUnlocked = false;
	bLockedOut = false;
	FailedAttempts = 0;
	EnteredCode.Empty();
	CurrentDigitCycle = 0;

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(LockoutTimerHandle);
	}
}
