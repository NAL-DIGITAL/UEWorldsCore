// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWLogicGate.h"
#include "Net/UnrealNetwork.h"
#include "UEWorldsGameplay.h"

AUWLogicGate::AUWLogicGate()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
}

void AUWLogicGate::BeginPlay()
{
	Super::BeginPlay();

	// Initialize input states array to match input primitives
	InputStates.SetNumZeroed(InputPrimitives.Num());

	// Auto-wire: ensure each input primitive has this gate in its ConnectedPrimitives
	// so that signals sent by input primitives are forwarded to us via ReceiveSignal.
	for (int32 i = 0; i < InputPrimitives.Num(); i++)
	{
		AUWPrimitive* InputPrim = InputPrimitives[i].Get();
		if (InputPrim)
		{
			// Check if already connected to avoid duplicates
			bool bAlreadyConnected = false;
			for (const TSoftObjectPtr<AUWPrimitive>& Existing : InputPrim->ConnectedPrimitives)
			{
				if (Existing.Get() == this)
				{
					bAlreadyConnected = true;
					break;
				}
			}

			if (!bAlreadyConnected)
			{
				InputPrim->ConnectedPrimitives.Add(TSoftObjectPtr<AUWPrimitive>(this));
			}
		}
		else
		{
			UE_LOG(LogUEWorldsGameplay, Warning,
				TEXT("LogicGate %s: Input primitive at index %d is null"), *GetName(), i);
		}
	}

	// Evaluate initial state
	Evaluate();
}

void AUWLogicGate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWLogicGate, bCurrentOutput);
}

void AUWLogicGate::OnRep_CurrentOutput()
{
	OnOutputChanged.Broadcast(this, bCurrentOutput);
}

int32 AUWLogicGate::GetTrueInputCount() const
{
	int32 Count = 0;
	for (bool State : InputStates)
	{
		if (State)
		{
			Count++;
		}
	}
	return Count;
}

void AUWLogicGate::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	// If signal comes from one of our inputs via direct connection, update that input
	const int32 Index = FindInputIndex(Sender);
	if (Index != INDEX_NONE)
	{
		InputStates[Index] = Payload.bBoolValue;
		Evaluate();
	}
	else if (SignalName == FName(TEXT("SetInput")))
	{
		// Allow external signal to set a specific input by index via CustomFloats
		const float* InputIndexPtr = Payload.CustomFloats.Find(FName(TEXT("InputIndex")));
		if (InputIndexPtr)
		{
			const int32 TargetIndex = FMath::RoundToInt32(*InputIndexPtr);
			if (InputStates.IsValidIndex(TargetIndex))
			{
				InputStates[TargetIndex] = Payload.bBoolValue;
				Evaluate();
			}
		}
	}
}

int32 AUWLogicGate::FindInputIndex(AUWPrimitive* Sender) const
{
	if (!Sender)
	{
		return INDEX_NONE;
	}

	for (int32 i = 0; i < InputPrimitives.Num(); i++)
	{
		if (InputPrimitives[i].Get() == Sender)
		{
			return i;
		}
	}

	return INDEX_NONE;
}

void AUWLogicGate::Evaluate()
{
	if (IsDisabled())
	{
		return;
	}

	const bool bNewOutput = ComputeGateResult();

	if (bNewOutput != bCurrentOutput)
	{
		bCurrentOutput = bNewOutput;
		OnOutputChanged.Broadcast(this, bCurrentOutput);
		K2_OnOutputChanged(bCurrentOutput);

		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("GateOutput"));
		Payload.bBoolValue = bCurrentOutput;
		Payload.Value = bCurrentOutput ? 1.0f : 0.0f;
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("GateOutput")), Payload);

		UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("LogicGate %s (%s): Output = %s"),
			*GetName(),
			*UEnum::GetValueAsString(GateType),
			bCurrentOutput ? TEXT("TRUE") : TEXT("FALSE"));
	}
}

bool AUWLogicGate::ComputeGateResult() const
{
	const int32 NumInputs = InputStates.Num();

	// Edge case: no inputs
	if (NumInputs == 0)
	{
		// NOT with no input defaults to true (inverting false)
		return GateType == EUWLogicGateType::NOT ||
		       GateType == EUWLogicGateType::NAND ||
		       GateType == EUWLogicGateType::NOR;
	}

	switch (GateType)
	{
	case EUWLogicGateType::AND:
		{
			for (bool State : InputStates)
			{
				if (!State)
				{
					return false;
				}
			}
			return true;
		}

	case EUWLogicGateType::OR:
		{
			for (bool State : InputStates)
			{
				if (State)
				{
					return true;
				}
			}
			return false;
		}

	case EUWLogicGateType::NOT:
		{
			// NOT operates on the first input only
			return !InputStates[0];
		}

	case EUWLogicGateType::XOR:
		{
			int32 TrueCount = 0;
			for (bool State : InputStates)
			{
				if (State)
				{
					TrueCount++;
				}
			}
			return (TrueCount % 2) == 1;
		}

	case EUWLogicGateType::NAND:
		{
			for (bool State : InputStates)
			{
				if (!State)
				{
					return true;
				}
			}
			return false;
		}

	case EUWLogicGateType::NOR:
		{
			for (bool State : InputStates)
			{
				if (State)
				{
					return false;
				}
			}
			return true;
		}
	}

	return false;
}

void AUWLogicGate::Reset()
{
	Super::Reset();

	for (int32 i = 0; i < InputStates.Num(); i++)
	{
		InputStates[i] = false;
	}

	const bool bPrevOutput = bCurrentOutput;
	bCurrentOutput = ComputeGateResult();

	if (bPrevOutput != bCurrentOutput)
	{
		OnOutputChanged.Broadcast(this, bCurrentOutput);

		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("GateOutput"));
		Payload.bBoolValue = bCurrentOutput;
		Payload.Value = bCurrentOutput ? 1.0f : 0.0f;
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("GateOutput")), Payload);
	}
}
