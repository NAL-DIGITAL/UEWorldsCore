// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWOverlayWidgetController.h"
#include "AbilitySystemComponent.h"
#include "GAS/UWAttributeSet.h"
#include "Combat/UWShieldAttributeSet.h"

void UUWOverlayWidgetController::BroadcastInitialValues()
{
	UAbilitySystemComponent* ASC = GetASC();
	if (!ASC) return;

	if (const UUWAttributeSet* AS = ASC->GetSet<UUWAttributeSet>())
	{
		OnHealthChanged.Broadcast(AS->GetHealth());
		OnMaxHealthChanged.Broadcast(AS->GetMaxHealth());
		OnStaminaChanged.Broadcast(AS->GetStamina());
		OnMaxStaminaChanged.Broadcast(AS->GetMaxStamina());
	}

	if (const UUWShieldAttributeSet* Shield = ASC->GetSet<UUWShieldAttributeSet>())
	{
		OnShieldChanged.Broadcast(Shield->GetShield());
		OnMaxShieldChanged.Broadcast(Shield->GetMaxShield());
	}
}

void UUWOverlayWidgetController::BindCallbacksToDependencies()
{
	UAbilitySystemComponent* ASC = GetASC();
	if (!ASC) return;

	// Health & Stamina
	ASC->GetGameplayAttributeValueChangeDelegate(UUWAttributeSet::GetHealthAttribute())
		.AddUObject(this, &UUWOverlayWidgetController::OnAttributeChanged);
	ASC->GetGameplayAttributeValueChangeDelegate(UUWAttributeSet::GetMaxHealthAttribute())
		.AddUObject(this, &UUWOverlayWidgetController::OnAttributeChanged);
	ASC->GetGameplayAttributeValueChangeDelegate(UUWAttributeSet::GetStaminaAttribute())
		.AddUObject(this, &UUWOverlayWidgetController::OnAttributeChanged);
	ASC->GetGameplayAttributeValueChangeDelegate(UUWAttributeSet::GetMaxStaminaAttribute())
		.AddUObject(this, &UUWOverlayWidgetController::OnAttributeChanged);

	// Shield (optional — only binds if shield attribute set exists)
	if (ASC->GetSet<UUWShieldAttributeSet>())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UUWShieldAttributeSet::GetShieldAttribute())
			.AddUObject(this, &UUWOverlayWidgetController::OnAttributeChanged);
		ASC->GetGameplayAttributeValueChangeDelegate(UUWShieldAttributeSet::GetMaxShieldAttribute())
			.AddUObject(this, &UUWOverlayWidgetController::OnAttributeChanged);
	}
}

void UUWOverlayWidgetController::OnAttributeChanged(const FOnAttributeChangeData& Data) const
{
	if (Data.Attribute == UUWAttributeSet::GetHealthAttribute())
		OnHealthChanged.Broadcast(Data.NewValue);
	else if (Data.Attribute == UUWAttributeSet::GetMaxHealthAttribute())
		OnMaxHealthChanged.Broadcast(Data.NewValue);
	else if (Data.Attribute == UUWAttributeSet::GetStaminaAttribute())
		OnStaminaChanged.Broadcast(Data.NewValue);
	else if (Data.Attribute == UUWAttributeSet::GetMaxStaminaAttribute())
		OnMaxStaminaChanged.Broadcast(Data.NewValue);
	else if (Data.Attribute == UUWShieldAttributeSet::GetShieldAttribute())
		OnShieldChanged.Broadcast(Data.NewValue);
	else if (Data.Attribute == UUWShieldAttributeSet::GetMaxShieldAttribute())
		OnMaxShieldChanged.Broadcast(Data.NewValue);
}
