// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWHUDSubsystem.generated.h"

class UCommonActivatableWidget;

UCLASS()
class UWCOMMONUI_API UUWHUDSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category = "UW|HUD")
	void RegisterHUDWidget(FGameplayTag SlotTag, TSubclassOf<UUserWidget> WidgetClass);

	UFUNCTION(BlueprintCallable, Category = "UW|HUD")
	void UnregisterHUDWidget(FGameplayTag SlotTag);

	UFUNCTION(BlueprintCallable, Category = "UW|HUD")
	TSubclassOf<UUserWidget> GetWidgetClassForSlot(FGameplayTag SlotTag) const;

	UFUNCTION(BlueprintCallable, Category = "UW|HUD")
	void ShowNotification(const FText& Message, float Duration = 3.0f);

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWWidgetRegistered, FGameplayTag, SlotTag, TSubclassOf<UUserWidget>, WidgetClass);
	UPROPERTY(BlueprintAssignable) FUWWidgetRegistered OnWidgetRegistered;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWNotificationRequested, const FText&, Message);
	UPROPERTY(BlueprintAssignable) FUWNotificationRequested OnNotificationRequested;

protected:
	TMap<FGameplayTag, TSubclassOf<UUserWidget>> RegisteredWidgets;
};
