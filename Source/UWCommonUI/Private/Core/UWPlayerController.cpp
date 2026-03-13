// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWPlayerController.h"
#include "Character/UWCharacter.h"
#include "Inventory/UWInventoryComponent.h"
#include "Quest/UWQuestComponent.h"
#include "UWCommonUI.h"

AUWPlayerController::AUWPlayerController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

AUWCharacter* AUWPlayerController::GetUWCharacter() const
{
	return CachedUWCharacter.Get();
}

UUWInventoryComponent* AUWPlayerController::GetInventoryComponent() const
{
	if (APawn* CurrentPawn = GetPawn())
	{
		return CurrentPawn->FindComponentByClass<UUWInventoryComponent>();
	}
	return nullptr;
}

UUWQuestComponent* AUWPlayerController::GetQuestComponent() const
{
	if (APawn* CurrentPawn = GetPawn())
	{
		return CurrentPawn->FindComponentByClass<UUWQuestComponent>();
	}
	return nullptr;
}

void AUWPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	AUWCharacter* NewUWCharacter = Cast<AUWCharacter>(InPawn);
	if (CachedUWCharacter.Get() != NewUWCharacter)
	{
		CachedUWCharacter = NewUWCharacter;
		HandleUWCharacterChanged(NewUWCharacter);
		OnUWCharacterChanged.Broadcast(this, NewUWCharacter);
	}
}

void AUWPlayerController::OnUnPossess()
{
	if (CachedUWCharacter.IsValid())
	{
		CachedUWCharacter.Reset();
		HandleUWCharacterChanged(nullptr);
		OnUWCharacterChanged.Broadcast(this, nullptr);
	}

	Super::OnUnPossess();
}

void AUWPlayerController::HandleUWCharacterChanged_Implementation(AUWCharacter* NewCharacter)
{
	// Blueprint can override for custom handling
	if (NewCharacter)
	{
		UE_LOG(LogUWCommonUI, Verbose, TEXT("UWPlayerController: Possessed UW character %s"), *NewCharacter->GetName());
	}
	else
	{
		UE_LOG(LogUWCommonUI, Verbose, TEXT("UWPlayerController: Unpossessed UW character"));
	}
}
