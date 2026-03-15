// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/UWInventoryComponent.h"
#include "Quest/UWQuestComponent.h"
#include "UWPlayerController.generated.h"

class AUWCharacter;

/**
 * Base player controller for UW projects.
 */
UCLASS(Config = Game)
class UWCOMMONUI_API AUWPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AUWPlayerController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	// Get possessed UW character (may be null)
	UFUNCTION(BlueprintCallable, Category = "UW")
	AUWCharacter* GetUWCharacter() const;

	// Get inventory component from possessed pawn
	UFUNCTION(BlueprintCallable, Category = "UW|Inventory")
	UUWInventoryComponent* GetInventoryComponent() const;

	// Get quest component from possessed pawn
	UFUNCTION(BlueprintCallable, Category = "UW|Quest")
	UUWQuestComponent* GetQuestComponent() const;

	// Delegate called when UW character possession changes
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnUWCharacterChanged, AUWPlayerController*, Controller, AUWCharacter*, NewCharacter);
	UPROPERTY(BlueprintAssignable, Category = "UW")
	FOnUWCharacterChanged OnUWCharacterChanged;

protected:
	// APlayerController interface
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	// Called when UW character changes
	UFUNCTION(BlueprintNativeEvent, Category = "UW")
	void HandleUWCharacterChanged(AUWCharacter* NewCharacter);

private:
	// Cached UW character reference
	UPROPERTY()
	TWeakObjectPtr<AUWCharacter> CachedUWCharacter;
};
