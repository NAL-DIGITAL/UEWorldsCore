// Copyright NALWorlds Team. All Rights Reserved.

#include "UWRemoteControlComponent.h"
#include "AIController.h"
#include "Blueprint/AIBlueprintHelperLibrary.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Interfaces/UWInteractable.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"

// All player-action hooks below resolve target subsystems by reflection or by
// well-known UInterface metadata so this Game Feature plugin keeps a narrow
// dependency surface (only UEWorldsCore + UWGameplay).  Inventory / GAS calls
// route through UFunction::ProcessEvent so the implementation does not require
// compile-time visibility of UAbilitySystemComponent or UUWInventoryComponent.

UUWRemoteControlComponent::UUWRemoteControlComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

namespace UWRemoteControlInternal
{
	/** Locate an actor by GetName().  Returns nullptr when not found. */
	static AActor* FindActorById(UWorld* World, const FString& ActorId)
	{
		if (!World || ActorId.IsEmpty()) return nullptr;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetName() == ActorId)
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** Find the nearest pawn / actor (excluding Self) within MaxRange.  Used
	 *  when an action is called without an explicit target id. */
	static AActor* FindNearestActor(UWorld* World, AActor* Self, float MaxRange = 1000.f)
	{
		if (!World || !Self) return nullptr;
		AActor* Best = nullptr;
		float BestSq = MaxRange * MaxRange;
		const FVector SelfLoc = Self->GetActorLocation();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* Other = *It;
			if (!Other || Other == Self) continue;
			if (Other->ActorHasTag(FName("Hidden"))) continue;
			const float DSq = FVector::DistSquared(SelfLoc, Other->GetActorLocation());
			if (DSq < BestSq)
			{
				BestSq = DSq;
				Best = Other;
			}
		}
		return Best;
	}

	/** Try to find a component on TargetActor whose class name matches the
	 *  given short type name.  Returns the first match or nullptr. */
	static UActorComponent* FindComponentByClassName(AActor* Target, const TCHAR* ClassShortName)
	{
		if (!Target) return nullptr;
		for (UActorComponent* Comp : Target->GetComponents())
		{
			if (!Comp) continue;
			if (Comp->GetClass()->GetName() == ClassShortName)
			{
				return Comp;
			}
		}
		return nullptr;
	}
}

FString UUWRemoteControlComponent::MoveTo(const FVector& Location)
{
	// Generate unique request ID
	CurrentRequestId = FString::Printf(TEXT("req_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Short));
	MoveStatus = EUWMoveRequestStatus::InProgress;

	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn)
	{
		UE_LOG(LogTemp, Error, TEXT("UWRemoteControl: MoveTo failed - owner is not a pawn"));
		MoveStatus = EUWMoveRequestStatus::Failed;
		return CurrentRequestId;
	}

	AController* Controller = OwnerPawn->GetController();
	if (!Controller)
	{
		UE_LOG(LogTemp, Error, TEXT("UWRemoteControl: MoveTo failed - pawn has no controller"));
		MoveStatus = EUWMoveRequestStatus::Failed;
		return CurrentRequestId;
	}

	// Bind completion callback via PathFollowingComponent (remove previous binding first)
	UPathFollowingComponent* PathComp = Controller->FindComponentByClass<UPathFollowingComponent>();
	if (PathComp)
	{
		PathComp->OnRequestFinished.RemoveAll(this);
		PathComp->OnRequestFinished.AddUObject(this, &UUWRemoteControlComponent::OnMoveCompleted);
	}

	// SimpleMoveToLocation works with any controller — it internally
	// gets or creates a PathFollowingComponent and uses the NavSystem
	UAIBlueprintHelperLibrary::SimpleMoveToLocation(Controller, Location);

	// If PathComp was null before, try to bind after SimpleMoveToLocation
	// (it may have created one)
	if (!PathComp)
	{
		PathComp = Controller->FindComponentByClass<UPathFollowingComponent>();
		if (PathComp)
		{
			PathComp->OnRequestFinished.RemoveAll(this);
			PathComp->OnRequestFinished.AddUObject(this, &UUWRemoteControlComponent::OnMoveCompleted);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: MoveTo [%s] -> (%.1f, %.1f, %.1f)"),
		*CurrentRequestId, Location.X, Location.Y, Location.Z);

	return CurrentRequestId;
}

void UUWRemoteControlComponent::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	if (Result.IsSuccess())
	{
		MoveStatus = EUWMoveRequestStatus::Completed;
		UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Move [%s] completed"), *CurrentRequestId);
	}
	else if (Result.IsInterrupted())
	{
		MoveStatus = EUWMoveRequestStatus::Failed;
		UE_LOG(LogTemp, Warning, TEXT("UWRemoteControl: Move [%s] interrupted"), *CurrentRequestId);
	}
	else
	{
		MoveStatus = EUWMoveRequestStatus::Failed;
		UE_LOG(LogTemp, Warning, TEXT("UWRemoteControl: Move [%s] failed (code=%d)"),
			*CurrentRequestId, static_cast<int32>(Result.Code));
	}
}

void UUWRemoteControlComponent::LookAt(const FVector& Target)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	FVector Direction = Target - Owner->GetActorLocation();
	if (!Direction.IsNearlyZero())
	{
		FRotator NewRotation = Direction.Rotation();
		Owner->SetActorRotation(NewRotation);

		// Also set controller rotation if pawn
		APawn* OwnerPawn = Cast<APawn>(Owner);
		if (OwnerPawn && OwnerPawn->GetController())
		{
			OwnerPawn->GetController()->SetControlRotation(NewRotation);
		}
	}
}

FVector UUWRemoteControlComponent::GetCurrentLocation() const
{
	AActor* Owner = GetOwner();
	return Owner ? Owner->GetActorLocation() : FVector::ZeroVector;
}

FRotator UUWRemoteControlComponent::GetCurrentRotation() const
{
	AActor* Owner = GetOwner();
	return Owner ? Owner->GetActorRotation() : FRotator::ZeroRotator;
}

bool UUWRemoteControlComponent::RequirePlayerMode(const TCHAR* ActionName) const
{
	if (Mode != EUWRemoteControlMode::Player)
	{
		UE_LOG(LogTemp, Error, TEXT("UWRemoteControl: %s requires Player mode (current: Spectator)"), ActionName);
		return false;
	}
	return true;
}

void UUWRemoteControlComponent::Interact(const FString& ActorId)
{
	if (!RequirePlayerMode(TEXT("Interact"))) return;

	AActor* Owner = GetOwner();
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!World)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWRemoteControl: Interact failed — no world"));
		return;
	}

	AActor* Target = ActorId.IsEmpty()
		? UWRemoteControlInternal::FindNearestActor(World, Owner)
		: UWRemoteControlInternal::FindActorById(World, ActorId);

	if (!Target)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWRemoteControl: Interact failed — no target"));
		return;
	}

	// Route through the IUWInteractable interface (BlueprintNativeEvent).  The
	// Execute_* shim safely handles both C++ and BP implementers.
	if (Target->GetClass()->ImplementsInterface(UUWInteractable::StaticClass()))
	{
		if (IUWInteractable::Execute_CanInteract(Target, Owner))
		{
			const bool bOK = IUWInteractable::Execute_Interact(Target, Owner);
			UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Interact with '%s' -> %s"),
				*Target->GetName(), bOK ? TEXT("ok") : TEXT("rejected"));
		}
		else
		{
			UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: '%s' cannot be interacted with"), *Target->GetName());
		}
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: '%s' does not implement IUWInteractable"), *Target->GetName());
	}
}

void UUWRemoteControlComponent::UseAbility(FGameplayTag AbilityTag)
{
	if (!RequirePlayerMode(TEXT("UseAbility"))) return;

	UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: UseAbility '%s'"), *AbilityTag.ToString());

	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !AbilityTag.IsValid())
	{
		return;
	}

	// Resolve UAbilitySystemComponent via reflection — keeps GFRemoteControl
	// free of a hard link against GameplayAbilities.  AUWCharacter exposes a
	// UFUNCTION-decorated GetAbilitySystemComponent override that mirrors the
	// IAbilitySystemInterface contract.
	UFunction* GetASCFn = Pawn->FindFunction(FName("GetAbilitySystemComponent"));
	UObject* ASC = nullptr;
	if (GetASCFn)
	{
		struct { UObject* ReturnValue; } Out;
		Out.ReturnValue = nullptr;
		Pawn->ProcessEvent(GetASCFn, &Out);
		ASC = Out.ReturnValue;
	}
	if (!ASC)
	{
		// Fallback: search components for any class whose name ends in
		// "AbilitySystemComponent" — covers subclasses + the engine type.
		for (UActorComponent* Comp : Pawn->GetComponents())
		{
			if (Comp && Comp->GetClass()->GetName().EndsWith(TEXT("AbilitySystemComponent")))
			{
				ASC = Comp;
				break;
			}
		}
	}
	if (!ASC)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWRemoteControl: UseAbility — no AbilitySystemComponent on owner"));
		return;
	}

	if (UFunction* ActivateFn = ASC->FindFunction(FName("TryActivateAbilitiesByTag")))
	{
		FGameplayTagContainer TagContainer;
		TagContainer.AddTag(AbilityTag);
		struct { FGameplayTagContainer GameplayTagContainer; bool bAllowRemoteActivation; bool ReturnValue; } Params;
		Params.GameplayTagContainer = TagContainer;
		// Remote-control hook = local pawn — predicted activation only.  Never
		// allow remote activation here (security: an external client could
		// otherwise fire server-side abilities that bypass input gating).
		Params.bAllowRemoteActivation = false;
		Params.ReturnValue = false;
		ASC->ProcessEvent(ActivateFn, &Params);
		UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: UseAbility '%s' -> %s"),
			*AbilityTag.ToString(), Params.ReturnValue ? TEXT("activated") : TEXT("rejected"));
	}
}

void UUWRemoteControlComponent::UseItem(const FString& ItemId)
{
	if (!RequirePlayerMode(TEXT("UseItem"))) return;

	UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: UseItem '%s'"), *ItemId);

	AActor* Owner = GetOwner();
	if (!Owner || ItemId.IsEmpty())
	{
		return;
	}

	// Locate the inventory component by short class name to avoid a hard
	// link-time dependency on UWInventory.  The expected entry point is
	// UseItemByID(FName) on the real subsystem; falls back to UseItem(FString)
	// when present.
	UActorComponent* Inv = UWRemoteControlInternal::FindComponentByClassName(Owner, TEXT("UWInventoryComponent"));
	if (!Inv)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWRemoteControl: UseItem — no UWInventoryComponent on owner"));
		return;
	}

	// First try: integer-slot signature, which matches the real
	// UUWInventoryComponent::UseItem(int32 SlotIndex) UFUNCTION.  We attempt
	// to interpret ItemId as a base-10 slot index.
	int32 SlotIndex = INDEX_NONE;
	if (ItemId.IsNumeric())
	{
		SlotIndex = FCString::Atoi(*ItemId);
	}
	if (SlotIndex >= 0)
	{
		if (UFunction* SlotFn = Inv->FindFunction(FName("UseItem")))
		{
			struct { int32 SlotIndex; bool bReturnValue; } Params;
			Params.SlotIndex = SlotIndex;
			Params.bReturnValue = false;
			Inv->ProcessEvent(SlotFn, &Params);
			UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: UseItem slot=%d -> %s"),
				SlotIndex, Params.bReturnValue ? TEXT("ok") : TEXT("rejected"));
			return;
		}
	}

	// Second try: name-based lookup signature (future API). If/when
	// UUWInventoryComponent exposes UseItemByID(FName), this will activate.
	if (UFunction* NameFn = Inv->FindFunction(FName("UseItemByID")))
	{
		struct { FName ItemID; bool bReturnValue; } Params;
		Params.ItemID = FName(*ItemId);
		Params.bReturnValue = false;
		Inv->ProcessEvent(NameFn, &Params);
		UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: UseItem '%s' via UseItemByID -> %s"),
			*ItemId, Params.bReturnValue ? TEXT("ok") : TEXT("rejected"));
		return;
	}

	// STUB:agent — caller supplied a non-numeric ItemId but
	// UUWInventoryComponent does not yet expose a UseItemByID(FName)
	// UFUNCTION.  Required signature for full coverage:
	//   UFUNCTION(BlueprintCallable) bool UseItemByID(FName ItemID);
	UE_LOG(LogTemp, Warning, TEXT("UWRemoteControl: UseItem '%s' — non-numeric id and no UseItemByID UFUNCTION (STUB:agent)"), *ItemId);
}

void UUWRemoteControlComponent::Attack(const FString& TargetId)
{
	if (!RequirePlayerMode(TEXT("Attack"))) return;

	AActor* Owner = GetOwner();
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	AActor* Target = TargetId.IsEmpty()
		? UWRemoteControlInternal::FindNearestActor(World, Owner)
		: UWRemoteControlInternal::FindActorById(World, TargetId);

	if (!Target)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWRemoteControl: Attack — no target found"));
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Attack target '%s'"), *Target->GetName());

	// Engine-standard damage path.  UWCombat's TakeDamage override consumes
	// FDamageEvent and feeds it into the GAS pipeline; characters without
	// GAS still take direct health damage via ACharacter::TakeDamage.
	AController* InstigatorCtrl = nullptr;
	if (APawn* OwnerPawn = Cast<APawn>(Owner))
	{
		InstigatorCtrl = OwnerPawn->GetController();
	}
	constexpr float DefaultDamage = 10.f;
	UGameplayStatics::ApplyDamage(Target, DefaultDamage, InstigatorCtrl, Owner, /*DamageTypeClass=*/nullptr);
}
