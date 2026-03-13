// Copyright NALWorlds Team. All Rights Reserved.
#include "Core/UWHUDSubsystem.h"
#include "Blueprint/UserWidget.h"

void UUWHUDSubsystem::RegisterHUDWidget(FGameplayTag SlotTag, TSubclassOf<UUserWidget> WidgetClass)
{
	if (SlotTag.IsValid() && WidgetClass)
	{
		RegisteredWidgets.Add(SlotTag, WidgetClass);
		OnWidgetRegistered.Broadcast(SlotTag, WidgetClass);
	}
}

void UUWHUDSubsystem::UnregisterHUDWidget(FGameplayTag SlotTag)
{
	RegisteredWidgets.Remove(SlotTag);
}

TSubclassOf<UUserWidget> UUWHUDSubsystem::GetWidgetClassForSlot(FGameplayTag SlotTag) const
{
	if (const TSubclassOf<UUserWidget>* Found = RegisteredWidgets.Find(SlotTag))
	{
		return *Found;
	}
	return nullptr;
}

void UUWHUDSubsystem::ShowNotification(const FText& Message, float Duration)
{
	OnNotificationRequested.Broadcast(Message);
}
