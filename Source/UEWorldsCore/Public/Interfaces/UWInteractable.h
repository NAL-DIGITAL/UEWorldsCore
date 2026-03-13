// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "UObject/Interface.h"
#include "UWInteractable.generated.h"

UINTERFACE(BlueprintType, MinimalAPI)
class UUWInteractable : public UInterface { GENERATED_BODY() };

class UEWORLDSCORE_API IUWInteractable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Interaction")
	bool CanInteract(AActor* Instigator) const;
	virtual bool CanInteract_Implementation(AActor* Instigator) const { return true; }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Interaction")
	bool Interact(AActor* Instigator);
	virtual bool Interact_Implementation(AActor* Instigator) { return false; }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Interaction")
	FText GetInteractionText() const;
	virtual FText GetInteractionText_Implementation() const { return FText::GetEmpty(); }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Interaction")
	int32 GetInteractionPriority() const;
	virtual int32 GetInteractionPriority_Implementation() const { return 0; }
};
