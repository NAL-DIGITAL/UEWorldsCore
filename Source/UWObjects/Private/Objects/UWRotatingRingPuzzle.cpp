// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWRotatingRingPuzzle.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWRotatingRingPuzzle::AUWRotatingRingPuzzle()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	PuzzleRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PuzzleRoot"));
	RootComponent = PuzzleRoot;
}

void AUWRotatingRingPuzzle::BeginPlay()
{
	Super::BeginPlay();

	EnsureSolutionAngles();

	// Initialize current angles to zero
	CurrentAngles.SetNum(NumRings);
	for (int32 i = 0; i < NumRings; ++i)
	{
		CurrentAngles[i] = 0.0f;
	}

	// Spawn ring mesh components
	if (RingMesh)
	{
		RingMeshComponents.SetNum(NumRings);
		for (int32 i = 0; i < NumRings; ++i)
		{
			FName ComponentName = *FString::Printf(TEXT("Ring_%d"), i);
			UStaticMeshComponent* RingComp = NewObject<UStaticMeshComponent>(this, ComponentName);
			if (RingComp)
			{
				RingComp->SetStaticMesh(RingMesh);
				RingComp->SetupAttachment(PuzzleRoot);
				// Scale rings concentrically: outer rings are larger
				const float Scale = 1.0f + (static_cast<float>(i) * 0.3f);
				RingComp->SetRelativeScale3D(FVector(Scale, Scale, 1.0f));
				RingComp->RegisterComponent();
				RingMeshComponents[i] = RingComp;
			}
		}
	}
}

void AUWRotatingRingPuzzle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWRotatingRingPuzzle, CurrentAngles);
	DOREPLIFETIME(AUWRotatingRingPuzzle, SelectedRing);
	DOREPLIFETIME(AUWRotatingRingPuzzle, bIsSolved);
}

void AUWRotatingRingPuzzle::OnRep_CurrentAngles()
{
	UpdateRingVisuals();
}

void AUWRotatingRingPuzzle::OnRep_SelectedRing()
{
	// Client-side visual feedback could highlight the selected ring
}

void AUWRotatingRingPuzzle::EnsureSolutionAngles()
{
	if (SolutionAngles.Num() < NumRings)
	{
		const int32 OldNum = SolutionAngles.Num();
		SolutionAngles.SetNum(NumRings);
		for (int32 i = OldNum; i < NumRings; ++i)
		{
			// Default solution: each ring at a different multiple of AngleStep
			SolutionAngles[i] = AngleStep * static_cast<float>(i + 1);
		}
	}
}

void AUWRotatingRingPuzzle::RotateSelectedRing()
{
	if (bIsSolved)
	{
		return;
	}

	if (!HasAuthority())
	{
		return;
	}

	if (!CurrentAngles.IsValidIndex(SelectedRing))
	{
		return;
	}

	CurrentAngles[SelectedRing] = FMath::Fmod(CurrentAngles[SelectedRing] + AngleStep, 360.0f);

	UpdateRingVisuals();
	K2_OnRingRotated(SelectedRing, CurrentAngles[SelectedRing]);

	UE_LOG(LogUWObjects, Verbose, TEXT("RotatingRingPuzzle %s: Ring %d rotated to %.1f degrees"),
		*GetName(), SelectedRing, CurrentAngles[SelectedRing]);

	// Check solution after rotation
	if (CheckSolution())
	{
		bIsSolved = true;

		OnRingSolved.Broadcast(this, SelectedRing);
		K2_OnPuzzleSolved();

		// Send solved signal
		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("Solved"));
		Payload.bBoolValue = true;
		Payload.Value = 1.0f;
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("Solved")), Payload);

		UE_LOG(LogUWObjects, Log, TEXT("RotatingRingPuzzle %s: SOLVED!"), *GetName());
	}
	else if (bResetOnFail)
	{
		// Check if all rings have been rotated at least once and don't match
		// Only reset if the player has set all rings (simple heuristic: after a full rotation cycle)
		bool bAllRingsNonZero = true;
		for (int32 i = 0; i < NumRings; ++i)
		{
			if (FMath::IsNearlyZero(CurrentAngles[i]))
			{
				bAllRingsNonZero = false;
				break;
			}
		}

		// Don't auto-reset every rotation; only when explicitly failed via signal
	}
}

void AUWRotatingRingPuzzle::SelectNextRing()
{
	if (bIsSolved)
	{
		return;
	}

	SelectedRing = (SelectedRing + 1) % NumRings;

	UE_LOG(LogUWObjects, Verbose, TEXT("RotatingRingPuzzle %s: Selected ring %d"), *GetName(), SelectedRing);
}

void AUWRotatingRingPuzzle::SelectRing(int32 RingIndex)
{
	if (bIsSolved)
	{
		return;
	}

	if (RingIndex >= 0 && RingIndex < NumRings)
	{
		SelectedRing = RingIndex;
	}
}

bool AUWRotatingRingPuzzle::CheckSolution() const
{
	if (CurrentAngles.Num() != NumRings || SolutionAngles.Num() < NumRings)
	{
		return false;
	}

	for (int32 i = 0; i < NumRings; ++i)
	{
		float Diff = FMath::Abs(FMath::Fmod(CurrentAngles[i], 360.0f) - FMath::Fmod(SolutionAngles[i], 360.0f));
		// Handle wraparound (e.g., 359 vs 1 should differ by 2, not 358)
		if (Diff > 180.0f)
		{
			Diff = 360.0f - Diff;
		}
		if (Diff > AngleTolerance)
		{
			return false;
		}
	}

	return true;
}

void AUWRotatingRingPuzzle::UpdateRingVisuals()
{
	for (int32 i = 0; i < RingMeshComponents.Num() && i < CurrentAngles.Num(); ++i)
	{
		if (RingMeshComponents[i])
		{
			RingMeshComponents[i]->SetRelativeRotation(FRotator(0.0f, CurrentAngles[i], 0.0f));
		}
	}
}

bool AUWRotatingRingPuzzle::CanInteract_Implementation(AActor* InInstigator) const
{
	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (bIsSolved)
	{
		return false;
	}

	return true;
}

bool AUWRotatingRingPuzzle::Interact_Implementation(AActor* InInstigator)
{
	if (!CanInteract_Implementation(InInstigator))
	{
		return false;
	}

	RotateSelectedRing();
	return true;
}

FText AUWRotatingRingPuzzle::GetInteractionText_Implementation() const
{
	if (bIsSolved)
	{
		return FText::FromString(TEXT("(Solved)"));
	}
	return FText::Format(NSLOCTEXT("UWRotatingRingPuzzle", "PromptFormat", "{0} (Ring {1})"),
		InteractionPrompt, FText::AsNumber(SelectedRing + 1));
}

void AUWRotatingRingPuzzle::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Rotate")))
	{
		RotateSelectedRing();
	}
	else if (SignalName == FName(TEXT("SelectNext")))
	{
		SelectNextRing();
	}
	else if (SignalName == FName(TEXT("SelectRing")))
	{
		SelectRing(static_cast<int32>(Payload.Value));
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
	else if (SignalName == FName(TEXT("CheckFail")))
	{
		// Explicit fail check for bResetOnFail
		if (bResetOnFail && !CheckSolution())
		{
			K2_OnPuzzleFailed();

			FUWSignalPayload FailPayload;
			FailPayload.SignalName = FName(TEXT("Failed"));
			FailPayload.bBoolValue = false;
			FailPayload.RelatedActor = this;
			SendSignal(FName(TEXT("Failed")), FailPayload);

			// Reset all angles
			for (int32 i = 0; i < CurrentAngles.Num(); ++i)
			{
				CurrentAngles[i] = 0.0f;
			}
			UpdateRingVisuals();
			OnPuzzleReset.Broadcast(this);
			K2_OnPuzzleReset();
		}
	}
}

void AUWRotatingRingPuzzle::Reset()
{
	Super::Reset();

	bIsSolved = false;
	SelectedRing = 0;

	for (int32 i = 0; i < CurrentAngles.Num(); ++i)
	{
		CurrentAngles[i] = 0.0f;
	}

	UpdateRingVisuals();
	OnPuzzleReset.Broadcast(this);
	K2_OnPuzzleReset();
}
