// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "UObject/Interface.h"
#include "GameplayTagContainer.h"
#include "UWProgressionSource.generated.h"

UINTERFACE(BlueprintType, MinimalAPI)
class UUWProgressionSource : public UInterface { GENERATED_BODY() };

class UEWORLDSCORE_API IUWProgressionSource
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Progression")
	void ReportProgressionEvent(FGameplayTag EventType, float Amount, AActor* Source);
	virtual void ReportProgressionEvent_Implementation(FGameplayTag EventType, float Amount, AActor* Source) {}

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Progression")
	float GetProgressionValue(FGameplayTag ProgressionType) const;
	virtual float GetProgressionValue_Implementation(FGameplayTag ProgressionType) const { return 0.0f; }
};
