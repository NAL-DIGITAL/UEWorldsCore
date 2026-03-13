// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_Character.h"
#include "Character/UWCharacter.h"
#include "Core/UWGameplayTags.h"
#include "UWFlowNodes.h"

// ========== Base ==========

UUWFlowNode_CharacterBase::UUWFlowNode_CharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Character");
#endif
}

AUWCharacter* UUWFlowNode_CharacterBase::FindCharacter() const
{
	// Try flow owner first
	if (AActor* Owner = TryGetRootFlowActorOwner())
	{
		if (AUWCharacter* Character = Cast<AUWCharacter>(Owner))
		{
			return Character;
		}
	}

	// Try player pawn
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				return Cast<AUWCharacter>(Pawn);
			}
		}
	}

	return nullptr;
}

#if WITH_EDITOR
FString UUWFlowNode_CharacterBase::GetNodeDescription() const
{
	return TEXT("");
}
#endif

// ========== Modify Metric ==========

UUWFlowNode_ModifyMetric::UUWFlowNode_ModifyMetric(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("NoCharacter"))
	};
}

void UUWFlowNode_ModifyMetric::ExecuteInput(const FName& PinName)
{
	AUWCharacter* Character = FindCharacter();
	if (!Character)
	{
		TriggerOutput(TEXT("NoCharacter"), true);
		return;
	}

	Character->ModifyMetric(MetricName, Delta, nullptr, bIsDamage);
	TriggerOutput(TEXT("Success"), true);
}

#if WITH_EDITOR
FString UUWFlowNode_ModifyMetric::GetNodeDescription() const
{
	FString Sign = Delta >= 0 ? TEXT("+") : TEXT("");
	return FString::Printf(TEXT("%s %s%.1f%s"),
		*MetricName.ToString(), *Sign, Delta, bIsDamage ? TEXT(" (damage)") : TEXT(""));
}
#endif

// ========== Set Metric ==========

UUWFlowNode_SetMetric::UUWFlowNode_SetMetric(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("NoCharacter"))
	};
}

void UUWFlowNode_SetMetric::ExecuteInput(const FName& PinName)
{
	AUWCharacter* Character = FindCharacter();
	if (!Character)
	{
		TriggerOutput(TEXT("NoCharacter"), true);
		return;
	}

	Character->SetMetricValue(MetricName, Value, nullptr);
	TriggerOutput(TEXT("Success"), true);
}

#if WITH_EDITOR
FString UUWFlowNode_SetMetric::GetNodeDescription() const
{
	return FString::Printf(TEXT("%s = %.1f"), *MetricName.ToString(), Value);
}
#endif

// ========== Check Metric ==========

UUWFlowNode_CheckMetric::UUWFlowNode_CheckMetric(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("True")),
		FFlowPin(TEXT("False")),
		FFlowPin(TEXT("NoCharacter"))
	};
}

void UUWFlowNode_CheckMetric::ExecuteInput(const FName& PinName)
{
	AUWCharacter* Character = FindCharacter();
	if (!Character)
	{
		TriggerOutput(TEXT("NoCharacter"), true);
		return;
	}

	const float CurrentValue = Character->GetMetricValue(MetricName);

	bool bConditionMet;
	if (bCheckGreaterOrEqual)
	{
		bConditionMet = CurrentValue >= Threshold;
	}
	else
	{
		bConditionMet = CurrentValue < Threshold;
	}

	TriggerOutput(bConditionMet ? TEXT("True") : TEXT("False"), true);
}

#if WITH_EDITOR
FString UUWFlowNode_CheckMetric::GetNodeDescription() const
{
	FString Op = bCheckGreaterOrEqual ? TEXT(">=") : TEXT("<");
	return FString::Printf(TEXT("%s %s %.1f"), *MetricName.ToString(), *Op, Threshold);
}
#endif

// ========== Apply Modifier ==========

UUWFlowNode_ApplyModifier::UUWFlowNode_ApplyModifier(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("NoCharacter"))
	};
}

void UUWFlowNode_ApplyModifier::ExecuteInput(const FName& PinName)
{
	AUWCharacter* Character = FindCharacter();
	if (!Character)
	{
		TriggerOutput(TEXT("NoCharacter"), true);
		return;
	}

	Character->ApplyModifier(Modifier);
	TriggerOutput(TEXT("Success"), true);
}

#if WITH_EDITOR
FString UUWFlowNode_ApplyModifier::GetNodeDescription() const
{
	if (!Modifier.ModifierID.IsNone())
	{
		return Modifier.ModifierID.ToString();
	}
	return TEXT("No Modifier ID");
}
#endif

// ========== Remove Modifier ==========

UUWFlowNode_RemoveModifier::UUWFlowNode_RemoveModifier(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("NoCharacter"))
	};
}

void UUWFlowNode_RemoveModifier::ExecuteInput(const FName& PinName)
{
	AUWCharacter* Character = FindCharacter();
	if (!Character)
	{
		TriggerOutput(TEXT("NoCharacter"), true);
		return;
	}

	Character->RemoveModifier(ModifierID);
	TriggerOutput(TEXT("Success"), true);
}

#if WITH_EDITOR
FString UUWFlowNode_RemoveModifier::GetNodeDescription() const
{
	return ModifierID.ToString();
}
#endif

// ========== Kill Character ==========

UUWFlowNode_KillCharacter::UUWFlowNode_KillCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Killed")),
		FFlowPin(TEXT("AlreadyDead")),
		FFlowPin(TEXT("NoCharacter"))
	};
}

void UUWFlowNode_KillCharacter::ExecuteInput(const FName& PinName)
{
	AUWCharacter* Character = FindCharacter();
	if (!Character)
	{
		TriggerOutput(TEXT("NoCharacter"), true);
		return;
	}

	if (!Character->IsAlive())
	{
		TriggerOutput(TEXT("AlreadyDead"), true);
		return;
	}

	Character->Kill(nullptr);
	TriggerOutput(TEXT("Killed"), true);
}

// ========== Respawn Character ==========

UUWFlowNode_RespawnCharacter::UUWFlowNode_RespawnCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Respawned")),
		FFlowPin(TEXT("NotDead")),
		FFlowPin(TEXT("NoCharacter"))
	};
}

void UUWFlowNode_RespawnCharacter::ExecuteInput(const FName& PinName)
{
	AUWCharacter* Character = FindCharacter();
	if (!Character)
	{
		TriggerOutput(TEXT("NoCharacter"), true);
		return;
	}

	if (!!Character->IsAlive())
	{
		TriggerOutput(TEXT("NotDead"), true);
		return;
	}

	Character->FinishRespawn();
	TriggerOutput(TEXT("Respawned"), true);
}

// ========== Check Death State ==========

UUWFlowNode_CheckDeathState::UUWFlowNode_CheckDeathState(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Alive")),
		FFlowPin(TEXT("Dying")),
		FFlowPin(TEXT("Dead")),
		FFlowPin(TEXT("Respawning")),
		FFlowPin(TEXT("NoCharacter"))
	};
}

void UUWFlowNode_CheckDeathState::ExecuteInput(const FName& PinName)
{
	AUWCharacter* Character = FindCharacter();
	if (!Character)
	{
		TriggerOutput(TEXT("NoCharacter"), true);
		return;
	}

	const FGameplayTag& LifeState = Character->CharacterLifeState;
	if (Character->IsAlive())
	{
		TriggerOutput(TEXT("Alive"), true);
	}
	else if (Character->IsDying())
	{
		TriggerOutput(TEXT("Dying"), true);
	}
	else if (Character->IsDead())
	{
		TriggerOutput(TEXT("Dead"), true);
	}
	else if (LifeState == UWTags::State_Character_Respawning)
	{
		TriggerOutput(TEXT("Respawning"), true);
	}
	else
	{
		TriggerOutput(TEXT("NoCharacter"), true);
	}
}
