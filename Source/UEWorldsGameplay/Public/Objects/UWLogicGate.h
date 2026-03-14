// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWLogicGate.generated.h"

UENUM(BlueprintType)
enum class EUWLogicGateType : uint8
{
	/** All inputs must be true */
	AND,
	/** Any input must be true */
	OR,
	/** Inverts single input */
	NOT,
	/** Odd number of true inputs */
	XOR,
	/** NOT AND */
	NAND,
	/** NOT OR */
	NOR
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWLogicGateOutputDelegate, AUWLogicGate*, Gate, bool, bNewOutput);

/**
 * UWLogicGate - Combines signals from multiple input primitives using logic operations.
 * Supports AND, OR, NOT, XOR, NAND, NOR gate types.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWLogicGate : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWLogicGate();

	// ========== Settings ==========

	/** Type of logic gate */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LogicGate|Settings")
	EUWLogicGateType GateType = EUWLogicGateType::AND;

	/** Input primitives wired into this gate */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LogicGate|Settings")
	TArray<TSoftObjectPtr<AUWPrimitive>> InputPrimitives;

	// ========== State ==========

	/** Current output of the gate */
	UPROPERTY(BlueprintReadOnly, Category = "UW LogicGate|State", ReplicatedUsing = OnRep_CurrentOutput)
	bool bCurrentOutput = false;

	/** Current state of each input */
	UPROPERTY(BlueprintReadOnly, Category = "UW LogicGate|State")
	TArray<bool> InputStates;

	/** Get the current gate output */
	UFUNCTION(BlueprintPure, Category = "UW LogicGate|State")
	bool GetOutput() const { return bCurrentOutput; }

	/** Get the number of true inputs */
	UFUNCTION(BlueprintPure, Category = "UW LogicGate|State")
	int32 GetTrueInputCount() const;

	/** Get the total number of inputs */
	UFUNCTION(BlueprintPure, Category = "UW LogicGate|State")
	int32 GetInputCount() const { return InputStates.Num(); }

	// ========== Events ==========

	/** Called when gate output changes */
	UPROPERTY(BlueprintAssignable, Category = "UW LogicGate|Events")
	FUWLogicGateOutputDelegate OnOutputChanged;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW LogicGate|Events", meta = (DisplayName = "On Output Changed"))
	void K2_OnOutputChanged(bool bNewOutput);

	UFUNCTION()
	void OnRep_CurrentOutput();

private:
	/** Find the index of a sender in InputPrimitives */
	int32 FindInputIndex(AUWPrimitive* Sender) const;

	/** Evaluate the gate logic and update output */
	void Evaluate();

	/** Compute the gate result from InputStates */
	bool ComputeGateResult() const;
};
