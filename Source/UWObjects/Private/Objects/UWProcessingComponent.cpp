// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWProcessingComponent.h"

UUWProcessingComponent::UUWProcessingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f; // 10Hz is enough for processing
}

void UUWProcessingComponent::BeginPlay()
{
	Super::BeginPlay();

	if (bAutoProcess && Recipes.Num() > 0)
	{
		StartProcessing();
	}
}

void UUWProcessingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bProcessingEnabled)
	{
		return;
	}

	UpdateStatus();

	if (Status != EUWProcessingStatus::Processing)
	{
		return;
	}

	FUWProcessingRecipe Recipe;
	if (!GetActiveRecipe(Recipe))
	{
		return;
	}

	CycleElapsed += DeltaTime;

	if (CycleElapsed >= Recipe.CycleTime)
	{
		// Cycle complete — produce outputs
		ProduceOutputs(Recipe);
		OnCycleComplete.Broadcast(Recipe);
		CycleElapsed = 0.0f;

		// Try to start next cycle
		if (HasInputs(Recipe) && HasOutputSpace(Recipe))
		{
			ConsumeInputs(Recipe);
		}
		else
		{
			UpdateStatus();
		}
	}
}

float UUWProcessingComponent::AddResource(FGameplayTag ResourceTag, float Amount)
{
	if (!ResourceTag.IsValid() || Amount <= 0.0f)
	{
		return 0.0f;
	}

	float Current = GetResourceAmount(ResourceTag);
	float Space = StorageCapacity - Current;
	float ActualAdd = FMath::Min(Amount, FMath::Max(0.0f, Space));

	if (ActualAdd > 0.0f)
	{
		ResourceStorage.FindOrAdd(ResourceTag) += ActualAdd;
		OnResourceChanged.Broadcast(ResourceTag, GetResourceAmount(ResourceTag));
	}

	return ActualAdd;
}

float UUWProcessingComponent::ConsumeResource(FGameplayTag ResourceTag, float Amount)
{
	if (!ResourceTag.IsValid() || Amount <= 0.0f)
	{
		return 0.0f;
	}

	float* Current = ResourceStorage.Find(ResourceTag);
	if (!Current || *Current <= 0.0f)
	{
		return 0.0f;
	}

	float ActualConsume = FMath::Min(Amount, *Current);
	*Current -= ActualConsume;

	if (*Current <= KINDA_SMALL_NUMBER)
	{
		ResourceStorage.Remove(ResourceTag);
	}

	OnResourceChanged.Broadcast(ResourceTag, GetResourceAmount(ResourceTag));
	return ActualConsume;
}

float UUWProcessingComponent::GetResourceAmount(FGameplayTag ResourceTag) const
{
	if (const float* Amount = ResourceStorage.Find(ResourceTag))
	{
		return *Amount;
	}
	return 0.0f;
}

TArray<FUWResourceStack> UUWProcessingComponent::GetAllResources() const
{
	TArray<FUWResourceStack> Result;
	for (const auto& Pair : ResourceStorage)
	{
		if (Pair.Value > 0.0f)
		{
			FUWResourceStack Stack;
			Stack.ResourceTag = Pair.Key;
			Stack.Amount = Pair.Value;
			Result.Add(Stack);
		}
	}
	return Result;
}

void UUWProcessingComponent::SetActiveRecipe(int32 RecipeIndex)
{
	if (RecipeIndex >= -1 && RecipeIndex < Recipes.Num())
	{
		ActiveRecipeIndex = RecipeIndex;
		CycleElapsed = 0.0f;
		UpdateStatus();
	}
}

void UUWProcessingComponent::StartProcessing()
{
	bProcessingEnabled = true;

	FUWProcessingRecipe Recipe;
	if (GetActiveRecipe(Recipe) && HasInputs(Recipe))
	{
		ConsumeInputs(Recipe);
		SetStatus(EUWProcessingStatus::Processing);
	}
	else
	{
		UpdateStatus();
	}
}

void UUWProcessingComponent::StopProcessing()
{
	bProcessingEnabled = false;
	CycleElapsed = 0.0f;
	SetStatus(EUWProcessingStatus::Disabled);
}

float UUWProcessingComponent::GetCycleProgress() const
{
	FUWProcessingRecipe Recipe;
	if (GetActiveRecipe(Recipe) && Recipe.CycleTime > 0.0f)
	{
		return FMath::Clamp(CycleElapsed / Recipe.CycleTime, 0.0f, 1.0f);
	}
	return 0.0f;
}

bool UUWProcessingComponent::CanProcess() const
{
	FUWProcessingRecipe Recipe;
	if (!GetActiveRecipe(Recipe))
	{
		return false;
	}
	return HasInputs(Recipe) && HasOutputSpace(Recipe) && AvailablePower >= Recipe.PowerCost;
}

bool UUWProcessingComponent::GetActiveRecipe(FUWProcessingRecipe& OutRecipe) const
{
	if (ActiveRecipeIndex >= 0 && ActiveRecipeIndex < Recipes.Num())
	{
		OutRecipe = Recipes[ActiveRecipeIndex];
		return true;
	}
	return false;
}

void UUWProcessingComponent::SetStatus(EUWProcessingStatus NewStatus)
{
	if (Status != NewStatus)
	{
		EUWProcessingStatus OldStatus = Status;
		Status = NewStatus;
		OnStatusChanged.Broadcast(OldStatus, NewStatus);
	}
}

bool UUWProcessingComponent::HasInputs(const FUWProcessingRecipe& Recipe) const
{
	for (const FUWResourceStack& Input : Recipe.Inputs)
	{
		if (GetResourceAmount(Input.ResourceTag) < Input.Amount)
		{
			return false;
		}
	}
	return true;
}

bool UUWProcessingComponent::HasOutputSpace(const FUWProcessingRecipe& Recipe) const
{
	for (const FUWResourceStack& Output : Recipe.Outputs)
	{
		float Current = GetResourceAmount(Output.ResourceTag);
		if (Current + Output.Amount > StorageCapacity)
		{
			return false;
		}
	}
	return true;
}

void UUWProcessingComponent::ConsumeInputs(const FUWProcessingRecipe& Recipe)
{
	for (const FUWResourceStack& Input : Recipe.Inputs)
	{
		ConsumeResource(Input.ResourceTag, Input.Amount);
	}
}

void UUWProcessingComponent::ProduceOutputs(const FUWProcessingRecipe& Recipe)
{
	for (const FUWResourceStack& Output : Recipe.Outputs)
	{
		AddResource(Output.ResourceTag, Output.Amount);
	}
}

void UUWProcessingComponent::UpdateStatus()
{
	if (!bProcessingEnabled)
	{
		SetStatus(EUWProcessingStatus::Disabled);
		return;
	}

	FUWProcessingRecipe Recipe;
	if (!GetActiveRecipe(Recipe))
	{
		SetStatus(EUWProcessingStatus::Idle);
		return;
	}

	if (Recipe.PowerCost > 0.0f && AvailablePower < Recipe.PowerCost)
	{
		SetStatus(EUWProcessingStatus::PowerLoss);
		return;
	}

	if (!HasOutputSpace(Recipe))
	{
		SetStatus(EUWProcessingStatus::Blocked);
		return;
	}

	if (!HasInputs(Recipe) && CycleElapsed <= 0.0f)
	{
		SetStatus(EUWProcessingStatus::InputStarved);
		return;
	}

	SetStatus(EUWProcessingStatus::Processing);
}
