// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWSafeLockbox.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Inventory/UWLootTable.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWSafeLockbox::AUWSafeLockbox()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	LockboxMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LockboxMesh"));
	LockboxMesh->SetupAttachment(Root);
	LockboxMesh->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(Root);
	InteractionBox->SetBoxExtent(FVector(100.0f, 100.0f, 80.0f));
	InteractionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionBox->SetGenerateOverlapEvents(true);
}

void AUWSafeLockbox::BeginPlay()
{
	Super::BeginPlay();
}

void AUWSafeLockbox::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWSafeLockbox, CurrentAttempts);
	DOREPLIFETIME(AUWSafeLockbox, bIsLocked);
	DOREPLIFETIME(AUWSafeLockbox, bIsLockedOut);
}

void AUWSafeLockbox::OnRep_CurrentAttempts()
{
	// Client-side feedback on attempt count change
}

void AUWSafeLockbox::OnRep_IsLocked()
{
	if (!bIsLocked)
	{
		OnUnlocked.Broadcast(this, nullptr);
	}
}

bool AUWSafeLockbox::TryUnlock(const FString& Code, AActor* Unlocker)
{
	if (!HasAuthority())
	{
		return false;
	}

	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (!bIsLocked)
	{
		return true; // Already unlocked
	}

	if (bIsLockedOut)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("SafeLockbox %s: Lockout active, rejecting attempt"), *GetName());
		return false;
	}

	if (Code == CombinationCode)
	{
		// Correct code
		bIsLocked = false;
		CurrentAttempts = 0;
		bIsLockedOut = false;

		OnUnlocked.Broadcast(this, Unlocker);
		K2_OnUnlocked(Unlocker);

		// Send signal
		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("Unlocked"));
		Payload.bBoolValue = true;
		Payload.Value = 1.0f;
		Payload.RelatedActor = Unlocker;
		SendSignal(FName(TEXT("Unlocked")), Payload);

		UE_LOG(LogUWObjects, Verbose, TEXT("SafeLockbox %s: Unlocked by %s"),
			*GetName(), Unlocker ? *Unlocker->GetName() : TEXT("NULL"));

		return true;
	}
	else
	{
		// Wrong code
		CurrentAttempts++;
		const int32 Remaining = GetRemainingAttempts();

		OnAttemptFailed.Broadcast(this, Remaining);
		K2_OnAttemptFailed(Remaining);

		// Send signal
		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("Failed"));
		Payload.bBoolValue = false;
		Payload.Value = static_cast<float>(Remaining);
		Payload.RelatedActor = Unlocker;
		SendSignal(FName(TEXT("Failed")), Payload);

		UE_LOG(LogUWObjects, Verbose, TEXT("SafeLockbox %s: Wrong code by %s (%d attempts remaining)"),
			*GetName(), Unlocker ? *Unlocker->GetName() : TEXT("NULL"), Remaining);

		// Check lockout
		if (CurrentAttempts >= MaxAttempts)
		{
			bIsLockedOut = true;
			K2_OnLockoutStarted();

			UE_LOG(LogUWObjects, Verbose, TEXT("SafeLockbox %s: Lockout started (%.1fs)"),
				*GetName(), LockoutDuration);

			if (LockoutDuration > 0.0f)
			{
				GetWorldTimerManager().SetTimer(LockoutTimerHandle, this, &AUWSafeLockbox::HandleLockoutExpired, LockoutDuration, false);
			}
		}

		return false;
	}
}

TArray<FUWItemStack> AUWSafeLockbox::GenerateLoot()
{
	if (!LootTable || bIsLocked)
	{
		return TArray<FUWItemStack>();
	}

	return LootTable->GenerateLoot();
}

void AUWSafeLockbox::HandleLockoutExpired()
{
	bIsLockedOut = false;
	CurrentAttempts = 0;

	UE_LOG(LogUWObjects, Verbose, TEXT("SafeLockbox %s: Lockout expired"), *GetName());
}

bool AUWSafeLockbox::CanInteract_Implementation(AActor* InInstigator) const
{
	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (!bIsLocked)
	{
		return false;
	}

	if (bIsLockedOut)
	{
		return false;
	}

	return true;
}

bool AUWSafeLockbox::Interact_Implementation(AActor* InInstigator)
{
	// Interaction opens a code-entry UI. The actual TryUnlock is called from UI.
	// For signal-based unlocking, we accept the code via signal payload.
	// Direct interact broadcasts an "InteractRequested" signal for UI binding.
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("InteractRequested"));
	Payload.RelatedActor = InInstigator;
	SendSignal(FName(TEXT("InteractRequested")), Payload);

	return true;
}

FText AUWSafeLockbox::GetInteractionText_Implementation() const
{
	if (!bIsLocked)
	{
		return FText::FromString(TEXT("(Unlocked)"));
	}

	if (bIsLockedOut)
	{
		return FText::FromString(TEXT("(Locked Out)"));
	}

	return InteractionPrompt;
}

void AUWSafeLockbox::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("TryCode")))
	{
		// Accept code from signal payload CustomStrings
		const FString* CodePtr = Payload.CustomStrings.Find(FName(TEXT("Code")));
		if (CodePtr)
		{
			TryUnlock(*CodePtr, Sender);
		}
	}
	else if (SignalName == FName(TEXT("ForceUnlock")))
	{
		// Force unlock without code
		if (HasAuthority() && bIsLocked)
		{
			bIsLocked = false;
			CurrentAttempts = 0;
			bIsLockedOut = false;

			OnUnlocked.Broadcast(this, Sender);
			K2_OnUnlocked(Sender);

			FUWSignalPayload OutPayload;
			OutPayload.SignalName = FName(TEXT("Unlocked"));
			OutPayload.bBoolValue = true;
			OutPayload.Value = 1.0f;
			OutPayload.RelatedActor = Sender;
			SendSignal(FName(TEXT("Unlocked")), OutPayload);
		}
	}
	else if (SignalName == FName(TEXT("Lock")))
	{
		if (HasAuthority())
		{
			bIsLocked = true;
			CurrentAttempts = 0;
			bIsLockedOut = false;
		}
	}
}

void AUWSafeLockbox::Reset()
{
	Super::Reset();

	bIsLocked = true;
	CurrentAttempts = 0;
	bIsLockedOut = false;
	GetWorldTimerManager().ClearTimer(LockoutTimerHandle);
}
