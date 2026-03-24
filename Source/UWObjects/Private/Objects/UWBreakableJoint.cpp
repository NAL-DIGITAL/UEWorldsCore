// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWBreakableJoint.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UWObjects.h"

AUWBreakableJoint::AUWBreakableJoint()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	JointConstraint = CreateDefaultSubobject<UPhysicsConstraintComponent>(TEXT("JointConstraint"));
	JointConstraint->SetupAttachment(Root);
}

void AUWBreakableJoint::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		ConfigureJoint();
		AttachActors();
	}
}

void AUWBreakableJoint::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWBreakableJoint, bIsBroken);
	DOREPLIFETIME(AUWBreakableJoint, BreakCount);
}

void AUWBreakableJoint::OnRep_IsBroken()
{
	if (bIsBroken)
	{
		OnJointBroken.Broadcast(this);
	}
	else
	{
		OnJointRepaired.Broadcast(this);
	}
}

void AUWBreakableJoint::ConfigureJoint()
{
	if (!JointConstraint)
	{
		return;
	}

	FConstraintInstance& CI = JointConstraint->ConstraintInstance;

	// Fixed constraint — lock everything
	CI.SetLinearXMotion(ELinearConstraintMotion::LCM_Locked);
	CI.SetLinearYMotion(ELinearConstraintMotion::LCM_Locked);
	CI.SetLinearZMotion(ELinearConstraintMotion::LCM_Locked);
	CI.SetAngularSwing1Motion(EAngularConstraintMotion::ACM_Locked);
	CI.SetAngularSwing2Motion(EAngularConstraintMotion::ACM_Locked);
	CI.SetAngularTwistMotion(EAngularConstraintMotion::ACM_Locked);

	// Configure break thresholds
	if (BreakForce > 0.0f)
	{
		CI.SetLinearBreakable(true, BreakForce);
	}
	else
	{
		CI.SetLinearBreakable(false, 0.0f);
	}

	if (BreakTorque > 0.0f)
	{
		CI.SetAngularBreakable(true, BreakTorque);
	}
	else
	{
		CI.SetAngularBreakable(false, 0.0f);
	}

	// Register for break callback
	JointConstraint->OnConstraintBroken.AddDynamic(this, &AUWBreakableJoint::OnConstraintBrokenCallback);

	UE_LOG(LogUWObjects, Verbose, TEXT("BreakableJoint %s: Configured (BreakForce=%.0f, BreakTorque=%.0f, AutoReset=%s)"),
		*GetName(), BreakForce, BreakTorque, bAutoReset ? TEXT("true") : TEXT("false"));
}

void AUWBreakableJoint::AttachActors()
{
	if (!JointConstraint)
	{
		return;
	}

	AActor* ResolvedActor1 = Actor1.Get();
	AActor* ResolvedActor2 = Actor2.Get();

	if (!ResolvedActor1 && !ResolvedActor2)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("BreakableJoint %s: No actors to connect"), *GetName());
		return;
	}

	// Find primitive components on each actor
	UPrimitiveComponent* Comp1 = nullptr;
	UPrimitiveComponent* Comp2 = nullptr;

	if (ResolvedActor1)
	{
		Comp1 = Cast<UPrimitiveComponent>(ResolvedActor1->GetRootComponent());
		if (!Comp1)
		{
			Comp1 = ResolvedActor1->FindComponentByClass<UPrimitiveComponent>();
		}
	}

	if (ResolvedActor2)
	{
		Comp2 = Cast<UPrimitiveComponent>(ResolvedActor2->GetRootComponent());
		if (!Comp2)
		{
			Comp2 = ResolvedActor2->FindComponentByClass<UPrimitiveComponent>();
		}
	}

	if (Comp1)
	{
		JointConstraint->SetConstrainedComponents(Comp1, NAME_None, Comp2, NAME_None);
	}
	else if (Comp2)
	{
		JointConstraint->SetConstrainedComponents(Comp2, NAME_None, nullptr, NAME_None);
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("BreakableJoint %s: Attached Actor1=%s, Actor2=%s"),
		*GetName(),
		ResolvedActor1 ? *ResolvedActor1->GetName() : TEXT("World"),
		ResolvedActor2 ? *ResolvedActor2->GetName() : TEXT("World"));
}

void AUWBreakableJoint::OnConstraintBrokenCallback(int32 ConstraintIndex)
{
	if (bIsBroken)
	{
		return; // Already broken
	}

	bIsBroken = true;
	BreakCount++;

	OnJointBroken.Broadcast(this);
	K2_OnJointBroken();

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("OnJointBroken"));
	Payload.bBoolValue = true;
	Payload.Value = static_cast<float>(BreakCount);
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("OnJointBroken")), Payload);

	UE_LOG(LogUWObjects, Log, TEXT("BreakableJoint %s: Broken (count: %d)"), *GetName(), BreakCount);

	// Schedule auto-reset if enabled
	if (bAutoReset && GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(
			AutoResetTimerHandle,
			FTimerDelegate::CreateUObject(this, &AUWBreakableJoint::OnAutoResetTimerFired),
			ResetDelay,
			false);

		UE_LOG(LogUWObjects, Verbose, TEXT("BreakableJoint %s: Auto-reset scheduled in %.1fs"), *GetName(), ResetDelay);
	}
}

void AUWBreakableJoint::OnAutoResetTimerFired()
{
	RepairJoint();

	UE_LOG(LogUWObjects, Verbose, TEXT("BreakableJoint %s: Auto-reset triggered"), *GetName());
}

void AUWBreakableJoint::BreakJoint()
{
	if (bIsBroken)
	{
		return;
	}

	bIsBroken = true;
	BreakCount++;

	if (JointConstraint)
	{
		JointConstraint->BreakConstraint();
	}

	OnJointBroken.Broadcast(this);
	K2_OnJointBroken();

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("OnJointBroken"));
	Payload.bBoolValue = true;
	Payload.Value = static_cast<float>(BreakCount);
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("OnJointBroken")), Payload);

	UE_LOG(LogUWObjects, Log, TEXT("BreakableJoint %s: Force-broken (count: %d)"), *GetName(), BreakCount);

	// Schedule auto-reset if enabled
	if (bAutoReset && GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(
			AutoResetTimerHandle,
			FTimerDelegate::CreateUObject(this, &AUWBreakableJoint::OnAutoResetTimerFired),
			ResetDelay,
			false);
	}
}

void AUWBreakableJoint::RepairJoint()
{
	if (!bIsBroken)
	{
		return;
	}

	bIsBroken = false;

	// Clear any pending auto-reset
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(AutoResetTimerHandle);
	}

	// Unbind old callback to avoid duplicate bindings
	if (JointConstraint)
	{
		JointConstraint->OnConstraintBroken.RemoveDynamic(this, &AUWBreakableJoint::OnConstraintBrokenCallback);
	}

	// Re-configure and re-attach
	ConfigureJoint();
	AttachActors();

	OnJointRepaired.Broadcast(this);
	K2_OnJointRepaired();

	// Send repair signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("OnJointRepaired"));
	Payload.bBoolValue = false;
	Payload.Value = static_cast<float>(BreakCount);
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("OnJointRepaired")), Payload);

	UE_LOG(LogUWObjects, Log, TEXT("BreakableJoint %s: Repaired"), *GetName());
}

void AUWBreakableJoint::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Break")))
	{
		BreakJoint();
	}
	else if (SignalName == FName(TEXT("Repair")))
	{
		RepairJoint();
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
}

void AUWBreakableJoint::Reset()
{
	Super::Reset();

	// Clear any pending auto-reset timer
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(AutoResetTimerHandle);
	}

	bIsBroken = false;
	BreakCount = 0;

	// Unbind old callback to avoid duplicate bindings
	if (JointConstraint)
	{
		JointConstraint->OnConstraintBroken.RemoveDynamic(this, &AUWBreakableJoint::OnConstraintBrokenCallback);
	}

	// Re-configure and re-attach
	ConfigureJoint();
	AttachActors();

	UE_LOG(LogUWObjects, Verbose, TEXT("BreakableJoint %s: Reset"), *GetName());
}
