// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Types/UWDamageTypes.h"
#include "UWDamageFeedbackComponent.generated.h"

class UUserWidget;

/**
 * Spawns visual feedback (damage numbers, hit direction indicators) when the
 * owning actor deals or receives damage.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCOMBAT_API UUWDamageFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWDamageFeedbackComponent();

	/** Widget class used to display floating damage numbers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|DamageFeedback")
	TSubclassOf<UUserWidget> DamageNumberWidgetClass;

	/** Widget class used to display hit-direction indicators on the HUD */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|DamageFeedback")
	TSubclassOf<UUserWidget> HitDirectionWidgetClass;

	/** Show feedback for damage this actor received */
	UFUNCTION(BlueprintCallable, Category = "UW|DamageFeedback")
	void ShowDamageReceived(const FUWDamageContext& Context, float FinalDamage);

	/** Show feedback for damage this actor dealt to another */
	UFUNCTION(BlueprintCallable, Category = "UW|DamageFeedback")
	void ShowDamageDealt(const FUWDamageContext& Context, float FinalDamage);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Spawn a floating damage number widget at a world location */
	void SpawnDamageNumber(float Damage, FVector WorldLocation, bool bCritical);

	/** Show a directional hit indicator pointing toward the damage source */
	void ShowHitDirectionIndicator(FVector DamageSourceLocation);

private:
	/** Handler for FUWCoreDelegates::OnDamageVisualRequested (cross-module from UWCharacter) */
	void HandleDamageVisualRequested(AActor* Target, float FinalDamage, const FUWDamageContext& Context);
};
