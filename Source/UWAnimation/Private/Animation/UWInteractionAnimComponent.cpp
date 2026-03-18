// Copyright NALWorlds Team. All Rights Reserved.

#include "Animation/UWInteractionAnimComponent.h"
#include "Animation/UWAnimationStyleComponent.h"
#include "Animation/UWAnimationTags.h"
#include "UWAnimationModule.h"
#include "GameplayTagAssetInterface.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

// ============================================================================
// Constructor
// ============================================================================

UUWInteractionAnimComponent::UUWInteractionAnimComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);
}

// ============================================================================
// Lifecycle
// ============================================================================

void UUWInteractionAnimComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UUWInteractionAnimComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bIsInteracting)
	{
		StopInteraction();
	}
	Super::EndPlay(EndPlayReason);
}

// ============================================================================
// Public API
// ============================================================================

bool UUWInteractionAnimComponent::TryPlayInteraction(AActor* TargetActor)
{
	if (!TargetActor)
	{
		UE_LOG(LogUWAnimation, Verbose, TEXT("TryPlayInteraction: null target"));
		return false;
	}

	if (!InteractionData)
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("TryPlayInteraction: no InteractionData assigned on %s"),
			*GetOwner()->GetName());
		return false;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}

	// Already interacting — stop current first? For now, reject overlapping interactions.
	if (bIsInteracting)
	{
		UE_LOG(LogUWAnimation, Verbose, TEXT("TryPlayInteraction: already interacting"));
		return false;
	}

	// Check distance
	const float DistSq = FVector::DistSquared(Owner->GetActorLocation(), TargetActor->GetActorLocation());
	const float RangeSq = InteractionRange * InteractionRange;
	if (DistSq > RangeSq)
	{
		UE_LOG(LogUWAnimation, Verbose, TEXT("TryPlayInteraction: target %s out of range (%.0f > %.0f)"),
			*TargetActor->GetName(),
			FMath::Sqrt(DistSq),
			InteractionRange);
		return false;
	}

	// Read affordance tags from target via IGameplayTagAssetInterface
	IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(TargetActor);
	if (!TagInterface)
	{
		UE_LOG(LogUWAnimation, Verbose, TEXT("TryPlayInteraction: target %s doesn't implement IGameplayTagAssetInterface"),
			*TargetActor->GetName());
		return false;
	}

	FGameplayTagContainer TargetTags;
	TagInterface->GetOwnedGameplayTags(TargetTags);

	// Filter to only Affordance tags
	FGameplayTagContainer AffordanceTags;
	static const FGameplayTag AffordanceParent = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Affordance")), false);
	if (!AffordanceParent.IsValid())
	{
		// If the parent tag doesn't exist yet, pass all tags (entries will filter by their own tag)
		AffordanceTags = TargetTags;
	}
	else
	{
		for (const FGameplayTag& Tag : TargetTags)
		{
			if (Tag.MatchesTag(AffordanceParent))
			{
				AffordanceTags.AddTag(Tag);
			}
		}
	}

	if (AffordanceTags.IsEmpty())
	{
		UE_LOG(LogUWAnimation, Verbose, TEXT("TryPlayInteraction: target %s has no affordance tags"),
			*TargetActor->GetName());
		return false;
	}

	// Find best matching entry
	const FUWInteractionAnimEntry* BestEntry = FindBestEntry(AffordanceTags);
	if (!BestEntry)
	{
		UE_LOG(LogUWAnimation, Verbose, TEXT("TryPlayInteraction: no matching entry for target %s"),
			*TargetActor->GetName());
		return false;
	}

	// Check facing requirement
	if (BestEntry->bRequiresFacing && !IsOwnerFacingTarget(TargetActor))
	{
		UE_LOG(LogUWAnimation, Verbose, TEXT("TryPlayInteraction: not facing target %s"),
			*TargetActor->GetName());
		return false;
	}

	// Select random montage from pool
	if (BestEntry->Montages.Num() == 0)
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("TryPlayInteraction: entry for %s has empty montage pool"),
			*BestEntry->AffordanceTag.ToString());
		return false;
	}

	const int32 MontageIndex = FMath::RandRange(0, BestEntry->Montages.Num() - 1);
	const TSoftObjectPtr<UAnimMontage>& MontageSoftPtr = BestEntry->Montages[MontageIndex];

	// Load montage synchronously (soft reference)
	UAnimMontage* Montage = MontageSoftPtr.LoadSynchronous();
	if (!Montage)
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("TryPlayInteraction: failed to load montage at index %d for %s"),
			MontageIndex, *BestEntry->AffordanceTag.ToString());
		return false;
	}

	// Get AnimInstance
	UAnimInstance* AnimInstance = GetOwnerAnimInstance();
	if (!AnimInstance)
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("TryPlayInteraction: no AnimInstance on %s"),
			*Owner->GetName());
		return false;
	}

	// Play the montage — do NOT mutate the shared asset's BlendIn/BlendOut
	const float PlayRate = 1.0f;
	const float StartPosition = 0.0f;
	const float MontagePlayResult = AnimInstance->Montage_Play(Montage, PlayRate, EMontagePlayReturnType::MontageLength, StartPosition, true);

	if (MontagePlayResult <= 0.0f)
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("TryPlayInteraction: Montage_Play failed for %s"),
			*Montage->GetName());
		return false;
	}

	// Set blend-in on the active montage instance (not the asset) via the AnimInstance
	if (FAnimMontageInstance* MontageInstance = AnimInstance->GetActiveInstanceForMontage(Montage))
	{
		MontageInstance->SetDesiredWeight(1.0f);
		MontageInstance->SetWeight(0.0f); // Start from zero for clean blend-in
	}

	// Register for montage end notification
	FOnMontageEnded EndDelegate;
	EndDelegate.BindUObject(this, &UUWInteractionAnimComponent::OnMontageEnded);
	AnimInstance->Montage_SetEndDelegate(EndDelegate, Montage);

	// Update state
	bIsInteracting = true;
	CurrentInteractionTag = BestEntry->AffordanceTag;
	CurrentTargetActor = TargetActor;
	CurrentMontage = Montage;

	UE_LOG(LogUWAnimation, Log, TEXT("%s: Started interaction [%s] with %s (montage: %s)"),
		*Owner->GetName(),
		*CurrentInteractionTag.ToString(),
		*TargetActor->GetName(),
		*Montage->GetName());

	OnInteractionStarted.Broadcast(TargetActor, CurrentInteractionTag);

	return true;
}

void UUWInteractionAnimComponent::StopInteraction()
{
	if (!bIsInteracting)
	{
		return;
	}

	UAnimInstance* AnimInstance = GetOwnerAnimInstance();
	if (AnimInstance && CurrentMontage.IsValid())
	{
		AnimInstance->Montage_Stop(BlendOutTime, CurrentMontage.Get());
	}

	// OnMontageEnded will be called by the AnimInstance, which calls ClearInteractionState.
	// But if AnimInstance is null or montage is invalid, clean up directly.
	if (!AnimInstance || !CurrentMontage.IsValid())
	{
		ClearInteractionState();
	}
}

// ============================================================================
// Internal — Entry Matching
// ============================================================================

const FUWInteractionAnimEntry* UUWInteractionAnimComponent::FindBestEntry(const FGameplayTagContainer& AffordanceTags) const
{
	if (!InteractionData)
	{
		return nullptr;
	}

	const FGameplayTag CurrentStyle = GetCurrentStyleTag();
	const FUWInteractionAnimEntry* BestGeneric = nullptr; // Best match without style requirement
	const FUWInteractionAnimEntry* BestStyled = nullptr;  // Best match with style requirement met

	for (const FUWInteractionAnimEntry& Entry : InteractionData->Entries)
	{
		if (!Entry.AffordanceTag.IsValid())
		{
			continue;
		}

		// Check if any of the target's affordance tags match this entry
		bool bTagMatches = false;
		for (const FGameplayTag& Tag : AffordanceTags)
		{
			if (Tag.MatchesTag(Entry.AffordanceTag))
			{
				bTagMatches = true;
				break;
			}
		}

		if (!bTagMatches)
		{
			continue;
		}

		// Skip entries with empty montage pools
		if (Entry.Montages.Num() == 0)
		{
			continue;
		}

		// Check style requirement
		if (Entry.RequiredStyleTag.IsValid())
		{
			if (CurrentStyle.IsValid() && CurrentStyle.MatchesTag(Entry.RequiredStyleTag))
			{
				// Styled match — highest priority
				BestStyled = &Entry;
			}
			// else: style doesn't match, skip this entry
		}
		else
		{
			// Generic entry (no style requirement)
			if (!BestGeneric)
			{
				BestGeneric = &Entry;
			}
		}
	}

	// Prefer styled match over generic
	return BestStyled ? BestStyled : BestGeneric;
}

FGameplayTag UUWInteractionAnimComponent::GetCurrentStyleTag() const
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FGameplayTag();
	}

	if (const UUWAnimationStyleComponent* StyleComp = Owner->FindComponentByClass<UUWAnimationStyleComponent>())
	{
		return StyleComp->GetCurrentStyleTag();
	}

	return FGameplayTag();
}

// ============================================================================
// Internal — AnimInstance Access
// ============================================================================

UAnimInstance* UUWInteractionAnimComponent::GetOwnerAnimInstance() const
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}

	ACharacter* Character = Cast<ACharacter>(Owner);
	if (!Character)
	{
		return nullptr;
	}

	USkeletalMeshComponent* Mesh = Character->GetMesh();
	if (!Mesh)
	{
		return nullptr;
	}

	return Mesh->GetAnimInstance();
}

// ============================================================================
// Internal — Facing Check
// ============================================================================

bool UUWInteractionAnimComponent::IsOwnerFacingTarget(AActor* TargetActor, float ThresholdDegrees) const
{
	AActor* Owner = GetOwner();
	if (!Owner || !TargetActor)
	{
		return false;
	}

	const FVector OwnerLocation = Owner->GetActorLocation();
	const FVector TargetLocation = TargetActor->GetActorLocation();
	const FVector DirectionToTarget = (TargetLocation - OwnerLocation).GetSafeNormal2D();

	if (DirectionToTarget.IsNearlyZero())
	{
		// On top of target — consider it "facing"
		return true;
	}

	const FVector OwnerForward = Owner->GetActorForwardVector().GetSafeNormal2D();
	const float DotProduct = FVector::DotProduct(OwnerForward, DirectionToTarget);
	const float AngleDegrees = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(DotProduct, -1.0f, 1.0f)));

	return AngleDegrees <= ThresholdDegrees;
}

// ============================================================================
// Internal — Montage End Callback
// ============================================================================

void UUWInteractionAnimComponent::OnMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if (!bIsInteracting)
	{
		return;
	}

	// Verify this is our montage
	if (CurrentMontage.IsValid() && CurrentMontage.Get() != Montage)
	{
		return;
	}

	UE_LOG(LogUWAnimation, Log, TEXT("%s: Interaction [%s] ended (interrupted: %s)"),
		*GetOwner()->GetName(),
		*CurrentInteractionTag.ToString(),
		bInterrupted ? TEXT("true") : TEXT("false"));

	ClearInteractionState();
}

void UUWInteractionAnimComponent::ClearInteractionState()
{
	const FGameplayTag EndedTag = CurrentInteractionTag;
	AActor* EndedTarget = CurrentTargetActor.Get();

	bIsInteracting = false;
	CurrentInteractionTag = FGameplayTag();
	CurrentTargetActor.Reset();
	CurrentMontage.Reset();

	OnInteractionEnded.Broadcast(EndedTarget, EndedTag);
}
