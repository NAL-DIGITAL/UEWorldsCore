// Copyright NALWorlds Team. All Rights Reserved.

#include "Combat/UWComboComponent.h"
#include "Combat/UWComboData.h"
#include "Combat/UWComboTags.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY(LogUWCombo);

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

UUWComboComponent::UUWComboComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void UUWComboComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!ActiveComboData)
	{
		UE_LOG(LogUWCombo, Verbose, TEXT("%s: No ActiveComboData assigned on BeginPlay."), *GetOwner()->GetName());
	}
}

void UUWComboComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bInCombo)
	{
		// Nothing to tick when no combo is active -- disable tick to save perf
		SetComponentTickEnabled(false);
		return;
	}

	UpdateComboTiming(DeltaTime);
}

// ---------------------------------------------------------------------------
// Configuration
// ---------------------------------------------------------------------------

void UUWComboComponent::SetComboData(UUWComboData* NewComboData)
{
	if (bInCombo)
	{
		UE_LOG(LogUWCombo, Warning, TEXT("%s: SetComboData called while combo is active -- resetting first."), *GetOwner()->GetName());
		ResetCombo();
	}

	ActiveComboData = NewComboData;

	if (ActiveComboData)
	{
		UE_LOG(LogUWCombo, Log, TEXT("%s: ComboData set to '%s'."), *GetOwner()->GetName(), *ActiveComboData->ComboName.ToString());
	}
}

// ---------------------------------------------------------------------------
// Input / Advance
// ---------------------------------------------------------------------------

bool UUWComboComponent::TryAdvanceCombo(FGameplayTag InputTag)
{
	if (!ActiveComboData)
	{
		UE_LOG(LogUWCombo, Warning, TEXT("%s: TryAdvanceCombo -- no ActiveComboData assigned."), *GetOwner()->GetName());
		return false;
	}

	if (!InputTag.IsValid())
	{
		UE_LOG(LogUWCombo, Warning, TEXT("%s: TryAdvanceCombo -- invalid InputTag."), *GetOwner()->GetName());
		return false;
	}

	const TArray<FUWComboStep>& LightChain = ActiveComboData->LightChain;
	const TArray<FUWComboStep>& HeavyBranch = ActiveComboData->HeavyBranch;

	// ----- No combo active: try to start one -----
	if (!bInCombo)
	{
		if (LightChain.Num() == 0)
		{
			UE_LOG(LogUWCombo, Warning, TEXT("%s: TryAdvanceCombo -- LightChain is empty."), *GetOwner()->GetName());
			return false;
		}

		if (LightChain[0].RequiredInputTag.MatchesTagExact(InputTag))
		{
			// Start the combo at step 0
			bInCombo = true;
			bInHeavyBranch = false;
			CurrentStepIndex = 0;
			ComboHitCount = 0;
			AccumulatedComboDamage = 0.0f;
			bHasBufferedInput = false;
			BufferedInputTag = FGameplayTag();

			const float WorldTime = GetWorld()->GetTimeSeconds();
			CurrentStepStartTime = WorldTime;
			TimeSinceLastStep = 0.0f;
			bInputWindowOpen = false;

			SetComponentTickEnabled(true);

			UE_LOG(LogUWCombo, Log, TEXT("%s: Combo started with step 0."), *GetOwner()->GetName());

			ExecuteComboStep(LightChain[0]);
			return true;
		}

		return false;
	}

	// ----- Combo active -----
	const TArray<FUWComboStep>& ActiveChain = GetActiveChain();

	if (!ensure(CurrentStepIndex >= 0 && CurrentStepIndex < ActiveChain.Num()))
	{
		UE_LOG(LogUWCombo, Error, TEXT("%s: Invalid CurrentStepIndex %d (chain size %d). Resetting."),
			*GetOwner()->GetName(), CurrentStepIndex, ActiveChain.Num());
		ResetCombo();
		return false;
	}

	const FUWComboStep& CurrentStep = ActiveChain[CurrentStepIndex];

	// Check if we're in the input window
	if (!bInputWindowOpen)
	{
		// Buffer the input -- it will be consumed when the window opens, if the window hasn't passed
		UE_LOG(LogUWCombo, Verbose, TEXT("%s: Input buffered (window not open yet). Tag: %s"),
			*GetOwner()->GetName(), *InputTag.ToString());
		bHasBufferedInput = true;
		BufferedInputTag = InputTag;
		return false;
	}

	// ----- Branch to heavy? -----
	if (CurrentStep.bCanBranchToHeavy && HeavyBranch.Num() > 0)
	{
		// Check if the input matches the first step of the heavy branch
		if (HeavyBranch[0].RequiredInputTag.MatchesTagExact(InputTag))
		{
			UE_LOG(LogUWCombo, Log, TEXT("%s: Branching to heavy chain at step %d."), *GetOwner()->GetName(), CurrentStepIndex);

			bInHeavyBranch = true;
			CurrentStepIndex = 0;
			bInputWindowOpen = false;
			bHasBufferedInput = false;
			BufferedInputTag = FGameplayTag();

			const float WorldTime = GetWorld()->GetTimeSeconds();
			CurrentStepStartTime = WorldTime;
			TimeSinceLastStep = 0.0f;

			OnComboBranched.Broadcast(true);
			ExecuteComboStep(HeavyBranch[0]);
			return true;
		}
	}

	// ----- Advance to the next step in current chain -----
	const int32 NextIndex = CurrentStepIndex + 1;

	if (NextIndex >= ActiveChain.Num())
	{
		// Chain completed -- this was the last step
		UE_LOG(LogUWCombo, Log, TEXT("%s: Reached end of chain. Completing combo."), *GetOwner()->GetName());
		CompleteCombo();
		return false;
	}

	const FUWComboStep& NextStep = ActiveChain[NextIndex];

	if (NextStep.RequiredInputTag.MatchesTagExact(InputTag))
	{
		CurrentStepIndex = NextIndex;
		bInputWindowOpen = false;
		bHasBufferedInput = false;
		BufferedInputTag = FGameplayTag();

		const float WorldTime = GetWorld()->GetTimeSeconds();
		CurrentStepStartTime = WorldTime;
		TimeSinceLastStep = 0.0f;

		UE_LOG(LogUWCombo, Log, TEXT("%s: Advanced to step %d in %s chain."),
			*GetOwner()->GetName(), NextIndex, bInHeavyBranch ? TEXT("heavy") : TEXT("light"));

		ExecuteComboStep(NextStep);
		return true;
	}

	UE_LOG(LogUWCombo, Verbose, TEXT("%s: Input tag '%s' does not match next step's required tag '%s'."),
		*GetOwner()->GetName(), *InputTag.ToString(), *NextStep.RequiredInputTag.ToString());
	return false;
}

// ---------------------------------------------------------------------------
// Execute Step
// ---------------------------------------------------------------------------

void UUWComboComponent::ExecuteComboStep(const FUWComboStep& Step)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	ComboHitCount++;

	// Play attack montage on the owning character's mesh
	if (Step.AttackMontage)
	{
		UAnimInstance* AnimInstance = GetOwnerAnimInstance();
		if (AnimInstance)
		{
			const float PlayRate = (Step.AnimationDuration > 0.0f && Step.AttackMontage->GetPlayLength() > 0.0f)
				? Step.AttackMontage->GetPlayLength() / Step.AnimationDuration
				: 1.0f;

			AnimInstance->Montage_Play(Step.AttackMontage, PlayRate);

			UE_LOG(LogUWCombo, Verbose, TEXT("%s: Playing montage '%s' at rate %.2f."),
				*Owner->GetName(), *Step.AttackMontage->GetName(), PlayRate);
		}
		else
		{
			UE_LOG(LogUWCombo, Warning, TEXT("%s: No AnimInstance found -- cannot play montage."), *Owner->GetName());
		}
	}
	else
	{
		UE_LOG(LogUWCombo, Verbose, TEXT("%s: Step %d has no montage assigned."), *Owner->GetName(), CurrentStepIndex);
	}

	// Calculate damage
	const float FinalDamage = CalculateCurrentDamage(Step);
	AccumulatedComboDamage += FinalDamage;

	UE_LOG(LogUWCombo, Log, TEXT("%s: Step %d executed -- Damage=%.1f, HitCount=%d, Finisher=%s"),
		*Owner->GetName(), CurrentStepIndex, FinalDamage, ComboHitCount,
		Step.bIsFinisher ? TEXT("YES") : TEXT("NO"));

	// Apply knockback
	ApplyKnockback(Step);

	// Roll for status effect
	TryApplyStatusEffect(Step);

	// Broadcast step executed
	OnComboStepExecuted.Broadcast(CurrentStepIndex, Step);

	// If this is a finisher step, complete the combo after execution
	const TArray<FUWComboStep>& ActiveChain = GetActiveChain();
	if (Step.bIsFinisher || CurrentStepIndex == ActiveChain.Num() - 1)
	{
		// Delay completion slightly so the step delegate fires first
		CompleteCombo();
	}
}

// ---------------------------------------------------------------------------
// Damage Calculation
// ---------------------------------------------------------------------------

float UUWComboComponent::CalculateCurrentDamage(const FUWComboStep& Step) const
{
	float Damage = BaseDamage * Step.DamageMultiplier;

	// Apply full chain bonus if enough steps have been completed
	if (ActiveComboData && ComboHitCount >= ActiveComboData->MinimumStepsForBonus)
	{
		Damage *= ActiveComboData->FullChainBonusDamageMultiplier;
	}

	// Finisher steps get an extra 25% bonus on top of everything
	if (Step.bIsFinisher)
	{
		Damage *= 1.25f;
	}

	return Damage;
}

// ---------------------------------------------------------------------------
// Knockback
// ---------------------------------------------------------------------------

void UUWComboComponent::ApplyKnockback(const FUWComboStep& Step) const
{
	if (Step.KnockbackForce <= 0.0f)
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Transform the knockback direction from local to world space
	const FVector WorldKnockback = Owner->GetActorTransform().TransformVectorNoScale(Step.KnockbackDirection.GetSafeNormal()) * Step.KnockbackForce;

	UE_LOG(LogUWCombo, Verbose, TEXT("%s: Knockback force=%.1f direction=%s"),
		*Owner->GetName(), Step.KnockbackForce, *WorldKnockback.ToString());

	// The combo component broadcasts the knockback via the delegate.
	// Actual application to targets is handled by the gameplay system that
	// listens to OnComboStepExecuted and performs hit detection (e.g. UUWMeleeAttack).
	// However, we also apply an impulse to the owning character for movement feel:
	ACharacter* OwnerCharacter = Cast<ACharacter>(Owner);
	if (OwnerCharacter && OwnerCharacter->GetCharacterMovement())
	{
		// Slight forward push on the attacker for "weight" feel (10% of knockback)
		const FVector AttackerPush = Owner->GetActorForwardVector() * Step.KnockbackForce * 0.1f;
		OwnerCharacter->GetCharacterMovement()->AddImpulse(AttackerPush, true);
	}
}

// ---------------------------------------------------------------------------
// Status Effects
// ---------------------------------------------------------------------------

void UUWComboComponent::TryApplyStatusEffect(const FUWComboStep& Step) const
{
	if (!Step.StatusEffectToApply.IsValid() || Step.StatusEffectChance <= 0.0f)
	{
		return;
	}

	const float Roll = FMath::FRand();
	if (Roll > Step.StatusEffectChance)
	{
		UE_LOG(LogUWCombo, Verbose, TEXT("%s: Status effect '%s' roll failed (%.2f > %.2f)."),
			*GetOwner()->GetName(), *Step.StatusEffectToApply.ToString(), Roll, Step.StatusEffectChance);
		return;
	}

	UE_LOG(LogUWCombo, Log, TEXT("%s: Status effect '%s' applied (roll %.2f <= chance %.2f)."),
		*GetOwner()->GetName(), *Step.StatusEffectToApply.ToString(), Roll, Step.StatusEffectChance);

	// Status effect application is signaled through the combo step delegate.
	// The listener (e.g. GAS ability system) picks up StatusEffectToApply from the step
	// and applies the appropriate gameplay effect. This keeps the combo component
	// decoupled from GAS internals.
}

// ---------------------------------------------------------------------------
// Timing
// ---------------------------------------------------------------------------

void UUWComboComponent::UpdateComboTiming(float DeltaTime)
{
	if (!bInCombo || !ActiveComboData)
	{
		return;
	}

	TimeSinceLastStep += DeltaTime;

	const TArray<FUWComboStep>& ActiveChain = GetActiveChain();

	if (CurrentStepIndex < 0 || CurrentStepIndex >= ActiveChain.Num())
	{
		ResetCombo();
		return;
	}

	const FUWComboStep& CurrentStep = ActiveChain[CurrentStepIndex];

	// ---- Open/close the input window based on elapsed time ----
	const bool bShouldBeOpen = (TimeSinceLastStep >= CurrentStep.WindowStartTime)
		&& (TimeSinceLastStep < CurrentStep.WindowEndTime);

	if (bShouldBeOpen && !bInputWindowOpen)
	{
		// Window just opened
		bInputWindowOpen = true;

		UE_LOG(LogUWCombo, Verbose, TEXT("%s: Input window OPENED at step %d (elapsed %.2fs)."),
			*GetOwner()->GetName(), CurrentStepIndex, TimeSinceLastStep);

		// If we have a buffered input, try to consume it now
		if (bHasBufferedInput && BufferedInputTag.IsValid())
		{
			UE_LOG(LogUWCombo, Verbose, TEXT("%s: Consuming buffered input '%s'."),
				*GetOwner()->GetName(), *BufferedInputTag.ToString());

			const FGameplayTag ConsumedTag = BufferedInputTag;
			bHasBufferedInput = false;
			BufferedInputTag = FGameplayTag();

			TryAdvanceCombo(ConsumedTag);
			return; // State may have changed entirely, bail out of this tick
		}
	}
	else if (!bShouldBeOpen && bInputWindowOpen)
	{
		// Window just closed
		bInputWindowOpen = false;
		bHasBufferedInput = false;
		BufferedInputTag = FGameplayTag();

		UE_LOG(LogUWCombo, Verbose, TEXT("%s: Input window CLOSED at step %d (elapsed %.2fs)."),
			*GetOwner()->GetName(), CurrentStepIndex, TimeSinceLastStep);
	}

	// ---- Check for combo timeout ----
	if (TimeSinceLastStep >= ActiveComboData->ComboResetTime)
	{
		UE_LOG(LogUWCombo, Log, TEXT("%s: Combo timed out after %.2fs (reset time %.2fs)."),
			*GetOwner()->GetName(), TimeSinceLastStep, ActiveComboData->ComboResetTime);
		ResetCombo();
	}
}

// ---------------------------------------------------------------------------
// Reset / Complete
// ---------------------------------------------------------------------------

void UUWComboComponent::ResetCombo()
{
	if (!bInCombo && CurrentStepIndex == -1)
	{
		return; // Already reset, avoid redundant delegate fires
	}

	UE_LOG(LogUWCombo, Log, TEXT("%s: Combo reset. Hits=%d, TotalDamage=%.1f"),
		*GetOwner()->GetName(), ComboHitCount, AccumulatedComboDamage);

	bInCombo = false;
	bInHeavyBranch = false;
	bInputWindowOpen = false;
	CurrentStepIndex = -1;
	ComboHitCount = 0;
	AccumulatedComboDamage = 0.0f;
	TimeSinceLastStep = 0.0f;
	CurrentStepStartTime = 0.0f;
	bHasBufferedInput = false;
	BufferedInputTag = FGameplayTag();

	SetComponentTickEnabled(false);

	OnComboReset.Broadcast();
}

void UUWComboComponent::CompleteCombo()
{
	UE_LOG(LogUWCombo, Log, TEXT("%s: Combo COMPLETED! TotalHits=%d, TotalDamage=%.1f"),
		*GetOwner()->GetName(), ComboHitCount, AccumulatedComboDamage);

	const int32 FinalHits = ComboHitCount;
	const float FinalDamage = AccumulatedComboDamage;

	// Reset state before broadcasting so listeners see a clean state
	bInCombo = false;
	bInHeavyBranch = false;
	bInputWindowOpen = false;
	CurrentStepIndex = -1;
	ComboHitCount = 0;
	AccumulatedComboDamage = 0.0f;
	TimeSinceLastStep = 0.0f;
	CurrentStepStartTime = 0.0f;
	bHasBufferedInput = false;
	BufferedInputTag = FGameplayTag();

	SetComponentTickEnabled(false);

	OnComboCompleted.Broadcast(FinalHits, FinalDamage);
}

// ---------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------

int32 UUWComboComponent::GetCurrentComboStep() const
{
	return CurrentStepIndex;
}

bool UUWComboComponent::IsInCombo() const
{
	return bInCombo;
}

bool UUWComboComponent::IsInputWindowOpen() const
{
	return bInputWindowOpen;
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

const TArray<FUWComboStep>& UUWComboComponent::GetActiveChain() const
{
	if (bInHeavyBranch && ActiveComboData && ActiveComboData->HeavyBranch.Num() > 0)
	{
		return ActiveComboData->HeavyBranch;
	}

	// Fallback: always return light chain (even if empty -- callers must guard)
	static const TArray<FUWComboStep> EmptyChain;
	if (ActiveComboData)
	{
		return ActiveComboData->LightChain;
	}
	return EmptyChain;
}

UAnimInstance* UUWComboComponent::GetOwnerAnimInstance() const
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}

	// Prefer the character's mesh component
	ACharacter* OwnerCharacter = Cast<ACharacter>(Owner);
	if (OwnerCharacter)
	{
		USkeletalMeshComponent* MeshComp = OwnerCharacter->GetMesh();
		if (MeshComp)
		{
			return MeshComp->GetAnimInstance();
		}
	}

	// Fallback: find any skeletal mesh component on the actor
	USkeletalMeshComponent* SkelMesh = Owner->FindComponentByClass<USkeletalMeshComponent>();
	if (SkelMesh)
	{
		return SkelMesh->GetAnimInstance();
	}

	return nullptr;
}
