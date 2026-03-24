// Copyright NALWorlds Team. All Rights Reserved.

#include "PhysicsTool/UWPhysicsToolComponent.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"
#include "Objects/UWPhysicsConstraint.h"
#include "Objects/UWRope.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameModeBase.h"
#include "Camera/CameraComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "UWGameplay.h"

UUWPhysicsToolComponent::UUWPhysicsToolComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

// ============================================================================
// Lifecycle
// ============================================================================

void UUWPhysicsToolComponent::BeginPlay()
{
	Super::BeginPlay();

	// Create a physics handle component on the owning actor for smooth grab behavior
	if (AActor* Owner = GetOwner())
	{
		PhysicsHandle = NewObject<UPhysicsHandleComponent>(Owner, TEXT("PhysicsToolHandle"));
		if (PhysicsHandle)
		{
			PhysicsHandle->RegisterComponent();
			PhysicsHandle->LinearDamping = 200.0f;
			PhysicsHandle->LinearStiffness = Config.GrabForce;
			PhysicsHandle->AngularDamping = 200.0f;
			PhysicsHandle->AngularStiffness = Config.GrabForce;
			PhysicsHandle->InterpolationSpeed = 15.0f;
		}
	}
}

void UUWPhysicsToolComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Release any grabbed object
	if (bIsGrabbing)
	{
		ReleaseGrab();
	}

	// Destroy all created welds and ropes
	ClearAllCreations();

	// Destroy the physics handle
	if (PhysicsHandle)
	{
		PhysicsHandle->DestroyComponent();
		PhysicsHandle = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void UUWPhysicsToolComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Update grab position
	if (bIsGrabbing && GrabbedActor.IsValid())
	{
		UpdateGrab(DeltaTime);
	}
	else if (bIsGrabbing && !GrabbedActor.IsValid())
	{
		// Grabbed actor was destroyed externally
		bIsGrabbing = false;
	}

	// Apply thruster force
	if (CurrentMode == EUWPhysicsToolMode::Thruster && ThrusterTarget.IsValid())
	{
		if (AActor* Target = ThrusterTarget.Get())
		{
			UPrimitiveComponent* RootPrim = Cast<UPrimitiveComponent>(Target->GetRootComponent());
			if (RootPrim && RootPrim->IsSimulatingPhysics())
			{
				RootPrim->AddForce(ThrusterDirection * Config.ThrusterForce, NAME_None, false);
			}
			else
			{
				// Target no longer simulating, stop thruster
				ThrusterTarget.Reset();
				ThrusterDirection = FVector::ZeroVector;
			}
		}
	}
}

void UUWPhysicsToolComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWPhysicsToolComponent, CurrentMode);
	DOREPLIFETIME(UUWPhysicsToolComponent, bIsGrabbing);
}

// ============================================================================
// Mode Switching
// ============================================================================

void UUWPhysicsToolComponent::SetMode(EUWPhysicsToolMode NewMode)
{
	if (CurrentMode == NewMode)
	{
		return;
	}

	// Release any ongoing interactions when switching modes
	if (bIsGrabbing)
	{
		ReleaseGrab();
	}

	// Clear pending weld/rope selections
	PendingFirstTarget.Reset();
	PendingFirstHitLocation = FVector::ZeroVector;

	// Stop thruster
	ThrusterTarget.Reset();
	ThrusterDirection = FVector::ZeroVector;

	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		Server_SetMode(NewMode);
	}

	CurrentMode = NewMode;
	OnModeChanged.Broadcast(NewMode);

	UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool: Mode changed to %s"),
		*UEnum::GetValueAsString(NewMode));
}

void UUWPhysicsToolComponent::CycleMode()
{
	const int32 CurrentIndex = static_cast<int32>(CurrentMode);
	const int32 ModeCount = static_cast<int32>(EUWPhysicsToolMode::Freeze) + 1;
	const int32 NextIndex = (CurrentIndex + 1) % ModeCount;
	SetMode(static_cast<EUWPhysicsToolMode>(NextIndex));
}

// ============================================================================
// Actions
// ============================================================================

void UUWPhysicsToolComponent::PrimaryAction()
{
	if (!CanUse())
	{
		return;
	}

	FHitResult Hit;
	const bool bHit = TraceForPhysicsActor(Hit);

	AActor* HitActor = bHit ? Hit.GetActor() : nullptr;
	const FVector HitLocation = bHit ? Hit.ImpactPoint : FVector::ZeroVector;
	const FVector HitNormal = bHit ? Hit.ImpactNormal : FVector::UpVector;

	// On clients, send the RPC; on listen server / standalone, execute directly
	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		Server_PrimaryAction(HitLocation, HitNormal, HitActor);
		// Also do local prediction for grab (physics handle is local)
		if (CurrentMode == EUWPhysicsToolMode::Grab && HitActor)
		{
			ExecuteGrab(HitActor, HitLocation);
		}
		return;
	}

	// Server / standalone execution
	if (!bHit && CurrentMode != EUWPhysicsToolMode::Grab)
	{
		// Most modes need a hit target
		return;
	}

	switch (CurrentMode)
	{
	case EUWPhysicsToolMode::Grab:
		ExecuteGrab(HitActor, HitLocation);
		break;
	case EUWPhysicsToolMode::Weld:
		ExecuteWeld(HitActor, HitLocation);
		break;
	case EUWPhysicsToolMode::Rope:
		ExecuteRope(HitActor, HitLocation);
		break;
	case EUWPhysicsToolMode::Thruster:
		ExecuteThruster(HitActor, HitLocation, HitNormal);
		break;
	case EUWPhysicsToolMode::Remove:
		ExecuteRemove(HitActor);
		break;
	case EUWPhysicsToolMode::Freeze:
		ExecuteFreeze(HitActor);
		break;
	}
}

void UUWPhysicsToolComponent::SecondaryAction()
{
	if (!CanUse())
	{
		return;
	}

	switch (CurrentMode)
	{
	case EUWPhysicsToolMode::Grab:
	{
		// Rotate the grabbed object
		if (bIsGrabbing && GrabbedActor.IsValid())
		{
			const FRotator RotDelta(0.0f, 15.0f, 0.0f);
			if (GetOwner() && !GetOwner()->HasAuthority())
			{
				Server_SecondaryAction(RotDelta);
			}
			RotateGrabbed(RotDelta);
		}
		break;
	}
	case EUWPhysicsToolMode::Weld:
	case EUWPhysicsToolMode::Rope:
	{
		// Cancel pending first selection
		if (PendingFirstTarget.IsValid())
		{
			PendingFirstTarget.Reset();
			PendingFirstHitLocation = FVector::ZeroVector;
			UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool: Pending selection cancelled"));
		}
		else
		{
			// Undo last creation
			UndoLast();
		}
		break;
	}
	default:
	{
		// All other modes: undo last
		UndoLast();
		break;
	}
	}
}

void UUWPhysicsToolComponent::ReleaseAction()
{
	if (CurrentMode == EUWPhysicsToolMode::Grab && bIsGrabbing)
	{
		if (GetOwner() && !GetOwner()->HasAuthority())
		{
			Server_ReleaseAction();
		}
		ReleaseGrab();
	}

	// Release thruster
	if (CurrentMode == EUWPhysicsToolMode::Thruster)
	{
		ThrusterTarget.Reset();
		ThrusterDirection = FVector::ZeroVector;
	}
}

// ============================================================================
// Grab Mechanics
// ============================================================================

bool UUWPhysicsToolComponent::TryGrab(AActor* Target)
{
	if (!Target || !PhysicsHandle)
	{
		return false;
	}

	if (bIsGrabbing)
	{
		return false;
	}

	if (!IsPhysicsActor(Target))
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool: Cannot grab %s (no physics)"), *Target->GetName());
		return false;
	}

	UPrimitiveComponent* RootPrim = Cast<UPrimitiveComponent>(Target->GetRootComponent());
	if (!RootPrim)
	{
		return false;
	}

	// Grab with the physics handle
	PhysicsHandle->LinearStiffness = Config.GrabForce;
	PhysicsHandle->AngularStiffness = Config.GrabForce;
	PhysicsHandle->GrabComponentAtLocationWithRotation(
		RootPrim,
		NAME_None,
		Target->GetActorLocation(),
		Target->GetActorRotation()
	);

	GrabbedActor = Target;
	bIsGrabbing = true;

	OnObjectGrabbed.Broadcast(Target);

	UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool: Grabbed %s"), *Target->GetName());

	return true;
}

void UUWPhysicsToolComponent::UpdateGrab(float DeltaTime)
{
	if (!PhysicsHandle || !GrabbedActor.IsValid())
	{
		return;
	}

	const FVector TargetLoc = GetGrabTargetLocation();
	PhysicsHandle->SetTargetLocation(TargetLoc);
}

void UUWPhysicsToolComponent::ReleaseGrab()
{
	if (!bIsGrabbing)
	{
		return;
	}

	AActor* ReleasedActor = GrabbedActor.Get();

	if (PhysicsHandle)
	{
		PhysicsHandle->ReleaseComponent();
	}

	GrabbedActor.Reset();
	bIsGrabbing = false;

	if (ReleasedActor)
	{
		OnObjectReleased.Broadcast(ReleasedActor);
		UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool: Released %s"), *ReleasedActor->GetName());
	}
}

void UUWPhysicsToolComponent::RotateGrabbed(FRotator Delta)
{
	if (!bIsGrabbing || !PhysicsHandle || !GrabbedActor.IsValid())
	{
		return;
	}

	// UE 5.7: GetTargetRotation() removed; read from the grabbed component directly
	FRotator CurrentRotation = FRotator::ZeroRotator;
	if (UPrimitiveComponent* GrabbedComp = PhysicsHandle->GetGrabbedComponent())
	{
		CurrentRotation = GrabbedComp->GetComponentRotation();
	}
	PhysicsHandle->SetTargetRotation(CurrentRotation + Delta);
}

AActor* UUWPhysicsToolComponent::GetGrabbedActor() const
{
	return GrabbedActor.Get();
}

// ============================================================================
// Tracing
// ============================================================================

bool UUWPhysicsToolComponent::TraceForPhysicsActor(FHitResult& OutHit) const
{
	FVector CamLoc;
	FVector CamDir;
	if (!GetCameraView(CamLoc, CamDir))
	{
		return false;
	}

	const FVector TraceEnd = CamLoc + CamDir * Config.GrabRange;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(GetOwner());
	QueryParams.bTraceComplex = false;
	QueryParams.bReturnPhysicalMaterial = false;

	return GetWorld()->LineTraceSingleByChannel(
		OutHit,
		CamLoc,
		TraceEnd,
		ECC_PhysicsBody,
		QueryParams
	);
}

bool UUWPhysicsToolComponent::CanUse() const
{
	if (!Config.bRequireCreatorMode)
	{
		return true;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// In standalone or listen server, check game mode directly
	AGameModeBase* GM = World->GetAuthGameMode();
	if (GM)
	{
		return GM->GetClass()->GetName().Contains(TEXT("Creator"));
	}

	// On clients, the game mode is not accessible directly.
	// Allow usage — the server RPCs will enforce authority-side checks.
	return true;
}

// ============================================================================
// Cleanup & Undo
// ============================================================================

void UUWPhysicsToolComponent::ClearAllCreations()
{
	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		Server_ClearAll();
		return;
	}

	// Destroy all welds
	for (TWeakObjectPtr<AActor>& WeldPtr : CreatedWelds)
	{
		if (AActor* Weld = WeldPtr.Get())
		{
			Weld->Destroy();
		}
	}
	CreatedWelds.Empty();

	// Destroy all ropes
	for (TWeakObjectPtr<AActor>& RopePtr : CreatedRopes)
	{
		if (AActor* Rope = RopePtr.Get())
		{
			Rope->Destroy();
		}
	}
	CreatedRopes.Empty();

	CreationHistory.Empty();

	UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool: Cleared all creations"));
}

void UUWPhysicsToolComponent::UndoLast()
{
	CleanupDestroyedCreations();

	if (CreationHistory.Num() == 0)
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool: Nothing to undo"));
		return;
	}

	// Pop the most recent creation
	TWeakObjectPtr<AActor> Last = CreationHistory.Pop();
	if (AActor* LastActor = Last.Get())
	{
		// Remove from the type-specific arrays too
		CreatedWelds.Remove(Last);
		CreatedRopes.Remove(Last);

		UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool: Undid creation of %s"), *LastActor->GetName());
		LastActor->Destroy();
	}
}

int32 UUWPhysicsToolComponent::GetActiveWeldCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AActor>& WeldPtr : CreatedWelds)
	{
		if (WeldPtr.IsValid())
		{
			++Count;
		}
	}
	return Count;
}

int32 UUWPhysicsToolComponent::GetActiveRopeCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AActor>& RopePtr : CreatedRopes)
	{
		if (RopePtr.IsValid())
		{
			++Count;
		}
	}
	return Count;
}

// ============================================================================
// Server RPCs
// ============================================================================

void UUWPhysicsToolComponent::Server_SetMode_Implementation(EUWPhysicsToolMode NewMode)
{
	SetMode(NewMode);
}

void UUWPhysicsToolComponent::Server_PrimaryAction_Implementation(FVector HitLocation, FVector HitNormal, AActor* HitActor)
{
	if (!CanUse())
	{
		return;
	}

	switch (CurrentMode)
	{
	case EUWPhysicsToolMode::Grab:
		ExecuteGrab(HitActor, HitLocation);
		break;
	case EUWPhysicsToolMode::Weld:
		ExecuteWeld(HitActor, HitLocation);
		break;
	case EUWPhysicsToolMode::Rope:
		ExecuteRope(HitActor, HitLocation);
		break;
	case EUWPhysicsToolMode::Thruster:
		ExecuteThruster(HitActor, HitLocation, HitNormal);
		break;
	case EUWPhysicsToolMode::Remove:
		ExecuteRemove(HitActor);
		break;
	case EUWPhysicsToolMode::Freeze:
		ExecuteFreeze(HitActor);
		break;
	}
}

void UUWPhysicsToolComponent::Server_SecondaryAction_Implementation(FRotator RotationDelta)
{
	if (CurrentMode == EUWPhysicsToolMode::Grab && bIsGrabbing)
	{
		RotateGrabbed(RotationDelta);
	}
}

void UUWPhysicsToolComponent::Server_ReleaseAction_Implementation()
{
	if (bIsGrabbing)
	{
		ReleaseGrab();
	}

	// Stop thruster
	if (CurrentMode == EUWPhysicsToolMode::Thruster)
	{
		ThrusterTarget.Reset();
		ThrusterDirection = FVector::ZeroVector;
	}
}

void UUWPhysicsToolComponent::Server_ClearAll_Implementation()
{
	ClearAllCreations();
}

// ============================================================================
// Rep Notifies
// ============================================================================

void UUWPhysicsToolComponent::OnRep_CurrentMode()
{
	OnModeChanged.Broadcast(CurrentMode);
}

// ============================================================================
// Internal — Camera
// ============================================================================

bool UUWPhysicsToolComponent::GetCameraView(FVector& OutLocation, FVector& OutDirection) const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}

	// Try to get the player controller's camera view
	const APawn* Pawn = Cast<APawn>(Owner);
	if (Pawn)
	{
		APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
		if (PC)
		{
			FRotator CamRot;
			PC->GetPlayerViewPoint(OutLocation, CamRot);
			OutDirection = CamRot.Vector();
			return true;
		}
	}

	// Fallback: use actor forward
	OutLocation = Owner->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
	OutDirection = Owner->GetActorForwardVector();
	return true;
}

FVector UUWPhysicsToolComponent::GetGrabTargetLocation() const
{
	FVector CamLoc;
	FVector CamDir;
	if (!GetCameraView(CamLoc, CamDir))
	{
		// Fallback
		const AActor* Owner = GetOwner();
		if (Owner)
		{
			return Owner->GetActorLocation() + Owner->GetActorForwardVector() * Config.GrabHoldDistance;
		}
		return FVector::ZeroVector;
	}

	return CamLoc + CamDir * Config.GrabHoldDistance;
}

// ============================================================================
// Internal — Mode Executors
// ============================================================================

void UUWPhysicsToolComponent::ExecuteGrab(AActor* HitActor, const FVector& HitLocation)
{
	if (bIsGrabbing)
	{
		// Already grabbing — ignore (user should release first)
		return;
	}

	if (!HitActor)
	{
		return;
	}

	TryGrab(HitActor);
}

void UUWPhysicsToolComponent::ExecuteWeld(AActor* HitActor, const FVector& HitLocation)
{
	if (!HitActor || !IsPhysicsActor(HitActor))
	{
		return;
	}

	if (!PendingFirstTarget.IsValid())
	{
		// First click: select actor 1
		PendingFirstTarget = HitActor;
		PendingFirstHitLocation = HitLocation;

		UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool Weld: Selected first target %s"), *HitActor->GetName());
		return;
	}

	// Second click: validate and create weld
	AActor* FirstActor = PendingFirstTarget.Get();
	if (!FirstActor)
	{
		// First target was destroyed — restart
		PendingFirstTarget.Reset();
		return;
	}

	if (HitActor == FirstActor)
	{
		// Same actor — ignore
		UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool Weld: Cannot weld actor to itself"));
		return;
	}

	// Check weld limit
	CleanupDestroyedCreations();
	if (GetActiveWeldCount() >= Config.MaxWelds)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("PhysicsTool Weld: Max weld limit reached (%d)"), Config.MaxWelds);
		PendingFirstTarget.Reset();
		return;
	}

	// Spawn the weld constraint
	AActor* Weld = SpawnWeldConstraint(FirstActor, HitActor);
	if (Weld)
	{
		CreatedWelds.Add(Weld);
		CreationHistory.Add(Weld);
		OnWeldCreated.Broadcast(FirstActor, HitActor);

		UE_LOG(LogUWGameplay, Log, TEXT("PhysicsTool Weld: Welded %s to %s"),
			*FirstActor->GetName(), *HitActor->GetName());
	}

	PendingFirstTarget.Reset();
	PendingFirstHitLocation = FVector::ZeroVector;
}

void UUWPhysicsToolComponent::ExecuteRope(AActor* HitActor, const FVector& HitLocation)
{
	// Ropes can attach to non-physics actors or world points too
	if (!PendingFirstTarget.IsValid() && !HitActor)
	{
		// No target and no pending — nothing to do
		return;
	}

	if (!PendingFirstTarget.IsValid())
	{
		// First click: select anchor 1
		PendingFirstTarget = HitActor;
		PendingFirstHitLocation = HitLocation;

		UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool Rope: Selected first anchor %s at %s"),
			HitActor ? *HitActor->GetName() : TEXT("World"), *HitLocation.ToString());
		return;
	}

	// Second click: create rope
	AActor* FirstActor = PendingFirstTarget.Get();
	const FVector FirstPoint = PendingFirstHitLocation;

	// Check rope limit
	CleanupDestroyedCreations();
	if (GetActiveRopeCount() >= Config.MaxRopes)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("PhysicsTool Rope: Max rope limit reached (%d)"), Config.MaxRopes);
		PendingFirstTarget.Reset();
		PendingFirstHitLocation = FVector::ZeroVector;
		return;
	}

	AActor* Rope = SpawnRope(FirstActor, FirstPoint, HitActor, HitLocation);
	if (Rope)
	{
		CreatedRopes.Add(Rope);
		CreationHistory.Add(Rope);
		OnRopeCreated.Broadcast(FirstActor, HitActor);

		UE_LOG(LogUWGameplay, Log, TEXT("PhysicsTool Rope: Created rope from %s to %s"),
			FirstActor ? *FirstActor->GetName() : TEXT("World"),
			HitActor ? *HitActor->GetName() : TEXT("World"));
	}

	PendingFirstTarget.Reset();
	PendingFirstHitLocation = FVector::ZeroVector;
}

void UUWPhysicsToolComponent::ExecuteThruster(AActor* HitActor, const FVector& HitLocation, const FVector& HitNormal)
{
	if (!HitActor || !IsPhysicsActor(HitActor))
	{
		return;
	}

	// Set thruster target — force is applied each tick while mouse/button is held
	ThrusterTarget = HitActor;
	ThrusterDirection = HitNormal;

	UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool Thruster: Pushing %s in direction %s"),
		*HitActor->GetName(), *HitNormal.ToString());
}

void UUWPhysicsToolComponent::ExecuteRemove(AActor* HitActor)
{
	if (!HitActor)
	{
		return;
	}

	// Check if the hit actor IS a constraint or rope
	AUWPhysicsConstraint* AsConstraint = Cast<AUWPhysicsConstraint>(HitActor);
	AUWRope* AsRope = Cast<AUWRope>(HitActor);

	if (AsConstraint)
	{
		CreatedWelds.Remove(TWeakObjectPtr<AActor>(HitActor));
		CreationHistory.Remove(TWeakObjectPtr<AActor>(HitActor));
		HitActor->Destroy();

		UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool Remove: Destroyed constraint %s"), *HitActor->GetName());
		return;
	}

	if (AsRope)
	{
		CreatedRopes.Remove(TWeakObjectPtr<AActor>(HitActor));
		CreationHistory.Remove(TWeakObjectPtr<AActor>(HitActor));
		HitActor->Destroy();

		UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool Remove: Destroyed rope %s"), *HitActor->GetName());
		return;
	}

	// Hit actor is a normal actor — try to find a constraint/rope attached to it
	AActor* FoundCreation = FindConstraintOrRopeOnActor(HitActor);
	if (FoundCreation)
	{
		CreatedWelds.Remove(TWeakObjectPtr<AActor>(FoundCreation));
		CreatedRopes.Remove(TWeakObjectPtr<AActor>(FoundCreation));
		CreationHistory.Remove(TWeakObjectPtr<AActor>(FoundCreation));
		FoundCreation->Destroy();

		UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool Remove: Destroyed creation on %s"), *HitActor->GetName());
	}
	else
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool Remove: No constraint/rope found on %s"), *HitActor->GetName());
	}
}

void UUWPhysicsToolComponent::ExecuteFreeze(AActor* HitActor)
{
	if (!HitActor)
	{
		return;
	}

	UPrimitiveComponent* RootPrim = Cast<UPrimitiveComponent>(HitActor->GetRootComponent());
	if (!RootPrim)
	{
		return;
	}

	// Toggle physics simulation
	const bool bCurrentlySimulating = RootPrim->IsSimulatingPhysics();
	RootPrim->SetSimulatePhysics(!bCurrentlySimulating);

	if (bCurrentlySimulating)
	{
		// Freeze: zero out velocities
		RootPrim->SetPhysicsLinearVelocity(FVector::ZeroVector);
		RootPrim->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);

		UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool Freeze: Froze %s"), *HitActor->GetName());
	}
	else
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("PhysicsTool Freeze: Unfroze %s"), *HitActor->GetName());
	}
}

// ============================================================================
// Internal — Spawning
// ============================================================================

AActor* UUWPhysicsToolComponent::SpawnWeldConstraint(AActor* ActorA, AActor* ActorB)
{
	UWorld* World = GetWorld();
	if (!World || !ActorA || !ActorB)
	{
		return nullptr;
	}

	// Spawn position midway between the two actors
	const FVector MidPoint = (ActorA->GetActorLocation() + ActorB->GetActorLocation()) * 0.5f;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = GetOwner();
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AUWPhysicsConstraint* Constraint = World->SpawnActor<AUWPhysicsConstraint>(
		AUWPhysicsConstraint::StaticClass(),
		MidPoint,
		FRotator::ZeroRotator,
		SpawnParams
	);

	if (!Constraint)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("PhysicsTool: Failed to spawn weld constraint"));
		return nullptr;
	}

	// Configure as Fixed weld
	Constraint->ConstraintType = EUWConstraintType::Fixed;
	Constraint->BreakForce = Config.WeldBreakForce;
	Constraint->ConstrainedActor1 = ActorA;
	Constraint->ConstrainedActor2 = ActorB;

	// Tag it so we can identify tool-created constraints
	Constraint->PrimitiveTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Tool.PhysicsTool.Weld")), false));

	return Constraint;
}

AActor* UUWPhysicsToolComponent::SpawnRope(AActor* StartActor, const FVector& StartPoint, AActor* EndActor, const FVector& EndPoint)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// Compute spawn location as midpoint
	const FVector SpawnLoc = (StartPoint + EndPoint) * 0.5f;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = GetOwner();
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AUWRope* Rope = World->SpawnActor<AUWRope>(
		AUWRope::StaticClass(),
		SpawnLoc,
		FRotator::ZeroRotator,
		SpawnParams
	);

	if (!Rope)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("PhysicsTool: Failed to spawn rope"));
		return nullptr;
	}

	// Configure rope properties
	Rope->RopeLength = Config.RopeLength;
	Rope->NumSegments = Config.RopeSegments;

	if (StartActor)
	{
		Rope->StartActor = StartActor;
	}
	else
	{
		Rope->StartPoint = StartPoint;
	}

	if (EndActor)
	{
		Rope->EndActor = EndActor;
	}
	else
	{
		Rope->EndPoint = EndPoint;
	}

	// Tag it
	Rope->PrimitiveTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Tool.PhysicsTool.Rope")), false));

	return Rope;
}

// ============================================================================
// Internal — Utilities
// ============================================================================

void UUWPhysicsToolComponent::CleanupDestroyedCreations()
{
	CreatedWelds.RemoveAll([](const TWeakObjectPtr<AActor>& Ptr) { return !Ptr.IsValid(); });
	CreatedRopes.RemoveAll([](const TWeakObjectPtr<AActor>& Ptr) { return !Ptr.IsValid(); });
	CreationHistory.RemoveAll([](const TWeakObjectPtr<AActor>& Ptr) { return !Ptr.IsValid(); });
}

bool UUWPhysicsToolComponent::IsPhysicsActor(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	UPrimitiveComponent* RootPrim = Cast<UPrimitiveComponent>(Actor->GetRootComponent());
	if (!RootPrim)
	{
		return false;
	}

	// Accept actors that are currently simulating OR have collision enabled
	// (frozen actors have physics disabled but can still be interacted with)
	return RootPrim->IsSimulatingPhysics() || RootPrim->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
}

AActor* UUWPhysicsToolComponent::FindConstraintOrRopeOnActor(AActor* Target) const
{
	if (!Target)
	{
		return nullptr;
	}

	// Search welds first
	for (const TWeakObjectPtr<AActor>& WeldPtr : CreatedWelds)
	{
		if (!WeldPtr.IsValid())
		{
			continue;
		}

		AUWPhysicsConstraint* Constraint = Cast<AUWPhysicsConstraint>(WeldPtr.Get());
		if (Constraint)
		{
			AActor* A1 = Constraint->ConstrainedActor1.Get();
			AActor* A2 = Constraint->ConstrainedActor2.Get();
			if (A1 == Target || A2 == Target)
			{
				return Constraint;
			}
		}
	}

	// Search ropes
	for (const TWeakObjectPtr<AActor>& RopePtr : CreatedRopes)
	{
		if (!RopePtr.IsValid())
		{
			continue;
		}

		AUWRope* Rope = Cast<AUWRope>(RopePtr.Get());
		if (Rope)
		{
			AActor* A1 = Rope->StartActor.Get();
			AActor* A2 = Rope->EndActor.Get();
			if (A1 == Target || A2 == Target)
			{
				return Rope;
			}
		}
	}

	return nullptr;
}
