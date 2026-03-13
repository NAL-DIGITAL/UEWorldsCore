// Copyright NALWorlds Team. All Rights Reserved.

#include "Widgets/UWHUDWidget.h"
#include "Character/UWCharacter.h"
#include "Types/UWDamageTypes.h"
#include "UWCommonUI.h"

// ========== UUWHUDWidget ==========

UUWHUDWidget::UUWHUDWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(false);
}

void UUWHUDWidget::BindToCharacter(AUWCharacter* InCharacter)
{
	UnbindFromCharacter();

	if (!InCharacter)
	{
		return;
	}

	BoundCharacter = InCharacter;

	// Bind to character events
	InCharacter->OnMetricChanged.AddDynamic(this, &UUWHUDWidget::HandleMetricChanged);
	InCharacter->OnDeath.AddDynamic(this, &UUWHUDWidget::HandleDeath);

	OnCharacterBound(InCharacter);
}

void UUWHUDWidget::UnbindFromCharacter()
{
	if (AUWCharacter* Character = BoundCharacter.Get())
	{
		Character->OnMetricChanged.RemoveAll(this);
		Character->OnDeath.RemoveAll(this);
	}

	BoundCharacter.Reset();
}

void UUWHUDWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	// Auto-bind to local player's character if not already bound
	if (!BoundCharacter.IsValid())
	{
		if (APlayerController* PC = GetOwningPlayer())
		{
			if (AUWCharacter* Character = Cast<AUWCharacter>(PC->GetPawn()))
			{
				BindToCharacter(Character);
			}
		}
	}
}

void UUWHUDWidget::NativeOnDeactivated()
{
	Super::NativeOnDeactivated();
}

void UUWHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	OnHUDTick(InDeltaTime);
}

void UUWHUDWidget::OnCharacterBound_Implementation(AUWCharacter* Character)
{
	// Blueprint should override
}

void UUWHUDWidget::OnMetricChanged_Implementation(const FUWMetricChangeInfo& ChangeInfo)
{
	// Blueprint should override
}

void UUWHUDWidget::OnCharacterDeath_Implementation(const FUWDeathContext& DeathContext)
{
	// Blueprint should override
}

void UUWHUDWidget::OnHUDTick_Implementation(float DeltaTime)
{
	// Blueprint should override
}

void UUWHUDWidget::HandleMetricChanged(AUWCharacter* Character, const FUWMetricChangeInfo& ChangeInfo)
{
	OnMetricChanged(ChangeInfo);
}

void UUWHUDWidget::HandleDeath(AUWCharacter* Character, const FUWDeathContext& DeathContext)
{
	OnCharacterDeath(DeathContext);
}

// ========== UUWMetricBarWidget ==========

void UUWMetricBarWidget::SetMetricName(FName InMetricName)
{
	MetricName = InMetricName;
}

void UUWMetricBarWidget::BindToCharacter(AUWCharacter* InCharacter)
{
	UnbindFromCharacter();

	BoundCharacter = InCharacter;

	if (InCharacter)
	{
		InCharacter->OnMetricChanged.AddDynamic(this, &UUWMetricBarWidget::HandleMetricChanged);

		// Initial update
		FUWCharacterMetric Metric = InCharacter->GetMetric(MetricName);
		UpdateValue(Metric.CurrentValue, Metric.MaxValue);
	}
}

void UUWMetricBarWidget::UnbindFromCharacter()
{
	if (AUWCharacter* Character = BoundCharacter.Get())
	{
		Character->OnMetricChanged.RemoveAll(this);
	}

	BoundCharacter.Reset();
}

void UUWMetricBarWidget::UpdateValue(float CurrentValue, float MaxValue)
{
	float Percent = MaxValue > 0.0f ? FMath::Clamp(CurrentValue / MaxValue, 0.0f, 1.0f) : 0.0f;
	OnValueChanged(CurrentValue, MaxValue, Percent);
}

void UUWMetricBarWidget::OnValueChanged_Implementation(float CurrentValue, float MaxValue, float Percent)
{
	// Blueprint should override to update progress bar, text, etc.
}

void UUWMetricBarWidget::HandleMetricChanged(AUWCharacter* Character, const FUWMetricChangeInfo& ChangeInfo)
{
	if (ChangeInfo.MetricName == MetricName)
	{
		// Get the full metric to have max value
		FUWCharacterMetric Metric = Character->GetMetric(MetricName);
		UpdateValue(ChangeInfo.NewValue, Metric.MaxValue);
	}
}
