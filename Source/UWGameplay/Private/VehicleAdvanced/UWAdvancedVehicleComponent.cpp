// Copyright NALWorlds Team. All Rights Reserved.

#include "VehicleAdvanced/UWAdvancedVehicleComponent.h"
#include "VehicleAdvanced/UWAdvancedVehicleWheel.h"
#include "VehicleAdvanced/UWVehicleSetupAsset.h"
#include "VehicleAdvanced/UWTireMath.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"
#include "DrawDebugHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWVehicleAdvanced, Log, All);

TAutoConsoleVariable<int32> CVarShowVehicleDebug(
	TEXT("uw.Vehicle.DebugDraw"),
	0,
	TEXT("Draw debug visualisation for UWAdvancedVehicleComponent (wheels, slip vectors)."),
	ECVF_Default);

UUWAdvancedVehicleComponent::UUWAdvancedVehicleComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UUWAdvancedVehicleComponent::BeginPlay()
{
	Super::BeginPlay();

	if (SetupAsset)
	{
		ApplySetupAsset();
	}
	GatherWheels();

	// Resolve body component: prefer Owner's root primitive component.
	if (AActor* Owner = GetOwner())
	{
		BodyComponent = Cast<UPrimitiveComponent>(Owner->GetRootComponent());
		if (!BodyComponent)
		{
			TArray<UPrimitiveComponent*> Prims;
			Owner->GetComponents<UPrimitiveComponent>(Prims);
			for (UPrimitiveComponent* P : Prims)
			{
				if (P && P->IsSimulatingPhysics())
				{
					BodyComponent = P;
					break;
				}
			}
		}
	}

	if (!BodyComponent)
	{
		UE_LOG(LogUWVehicleAdvanced, Warning,
			TEXT("UUWAdvancedVehicleComponent on %s could not find a primitive component."),
			*GetNameSafe(GetOwner()));
	}

	// Seed engine state.
	CurrentRPM = Engine.IdleRPM;
}

void UUWAdvancedVehicleComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWAdvancedVehicleComponent, ThrottleInput);
	DOREPLIFETIME(UUWAdvancedVehicleComponent, SteerInput);
	DOREPLIFETIME(UUWAdvancedVehicleComponent, BrakeInput);
	DOREPLIFETIME(UUWAdvancedVehicleComponent, bHandbrakeOn);
}

void UUWAdvancedVehicleComponent::SetInputs(float Throttle, float Steer, float Brake, bool bHandbrake)
{
	ThrottleInput = FMath::Clamp(Throttle, -1.0f, 1.0f);
	SteerInput = FMath::Clamp(Steer, -1.0f, 1.0f);
	BrakeInput = FMath::Clamp(Brake, 0.0f, 1.0f);
	bHandbrakeOn = bHandbrake;
}

void UUWAdvancedVehicleComponent::ApplySetupAsset()
{
	if (!SetupAsset)
	{
		return;
	}
	Engine = SetupAsset->Engine;
	Gearbox = SetupAsset->Gearbox;

	if (BodyComponent)
	{
		BodyComponent->SetMassOverrideInKg(NAME_None, SetupAsset->Mass, /*bOverrideMass=*/true);
		BodyComponent->SetCenterOfMass(SetupAsset->CenterOfMassOffset);
	}
}

void UUWAdvancedVehicleComponent::GatherWheels()
{
	Wheels.Reset();
	if (AActor* Owner = GetOwner())
	{
		TArray<UUWAdvancedVehicleWheel*> Found;
		Owner->GetComponents<UUWAdvancedVehicleWheel>(Found);
		for (UUWAdvancedVehicleWheel* W : Found)
		{
			if (W)
			{
				Wheels.Add(W);
			}
		}
	}

	// If we had no wheel components but we DO have a SetupAsset with wheel
	// definitions, spawn wheels dynamically so the SetupAsset alone is enough.
	if (Wheels.Num() == 0 && SetupAsset && SetupAsset->Wheels.Num() > 0)
	{
		AActor* Owner = GetOwner();
		if (Owner)
		{
			int32 Idx = 0;
			for (const FUWWheelSetup& WS : SetupAsset->Wheels)
			{
				const FName WheelName(*FString::Printf(TEXT("UWAutoWheel_%d"), Idx++));
				UUWAdvancedVehicleWheel* NewWheel = NewObject<UUWAdvancedVehicleWheel>(Owner, UUWAdvancedVehicleWheel::StaticClass(), WheelName);
				if (!NewWheel)
				{
					continue;
				}
				NewWheel->LocalOffsetFromBody = WS.LocalOffset;
				NewWheel->WheelRadius = WS.WheelRadius;
				NewWheel->TireModel = WS.TireModel;
				NewWheel->Suspension = WS.Suspension;
				NewWheel->bIsDrive = WS.bIsDrive;
				NewWheel->bIsSteering = WS.bIsSteering;
				NewWheel->bIsHandbrake = WS.bIsHandbrake;
				NewWheel->MassShare = FMath::Max(50.0f, SetupAsset->Mass / FMath::Max(1, SetupAsset->Wheels.Num()));
				NewWheel->RegisterComponent();
				Owner->AddInstanceComponent(NewWheel);
				Wheels.Add(NewWheel);
			}
		}
	}
}

void UUWAdvancedVehicleComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!BodyComponent || Wheels.Num() == 0 || DeltaTime <= 0.0f)
	{
		return;
	}

	// Smooth throttle for nicer feel.
	SmoothedThrottle = FMath::FInterpTo(SmoothedThrottle, ThrottleInput, DeltaTime, ThrottleInterpRate);

	// Forward speed in m/s.
	const FVector BodyVel = BodyComponent->GetPhysicsLinearVelocity();
	const FVector BodyForward = BodyComponent->GetForwardVector();
	ForwardSpeedMS = FVector::DotProduct(BodyVel, BodyForward) * 0.01f;

	// 1) Suspension trace per wheel.
	int32 GroundedCount = 0;
	for (UUWAdvancedVehicleWheel* W : Wheels)
	{
		if (!W)
		{
			continue;
		}
		if (W->UpdateContact(BodyComponent))
		{
			++GroundedCount;
		}
	}

	// 2) Engine torque distribution.  Idle-clamp + redline-clamp.
	UpdateEngine(DeltaTime);
	UpdateAutoShift();

	// Determine drive-wheel torque scalar.
	const float GearRatio = Gearbox.GearRatios.IsValidIndex(Gearbox.CurrentGear) ? Gearbox.GearRatios[Gearbox.CurrentGear] : 0.0f;
	const float NormalizedTorque = UUWTireMath::SampleTorqueCurve(Engine.TorqueCurve, CurrentRPM, Engine.MaxRPM);
	CurrentTorque = Engine.MaxTorque * NormalizedTorque * SmoothedThrottle;
	const float WheelTorqueSign = (GearRatio == 0.0f) ? 0.0f : FMath::Sign(GearRatio);

	// Effective throttle delivered to driven wheels (signed by gear).
	const float DrivenThrottle = (GearRatio == 0.0f)
		? 0.0f
		: SmoothedThrottle * WheelTorqueSign * NormalizedTorque;

	// 3) Steering angle (radians).
	const float SteerRad = FMath::DegreesToRadians(SteerInput * MaxSteerAngleDeg);

	// 4) Per-wheel tire forces.
	for (UUWAdvancedVehicleWheel* W : Wheels)
	{
		if (!W)
		{
			continue;
		}
		const float WheelSteer = W->bIsSteering ? SteerRad : 0.0f;
		const float WheelThrottle = W->bIsDrive ? DrivenThrottle : 0.0f;
		W->ApplyTireForce(WheelThrottle, WheelSteer, BrakeInput, bHandbrakeOn, DeltaTime, BodyComponent);
	}

	// 5) Linear air drag.
	if (SetupAsset)
	{
		const FVector DragForce = -BodyVel * SetupAsset->DragCoefficient;
		if (!DragForce.ContainsNaN())
		{
			BodyComponent->AddForce(DragForce);
		}
	}

	// 6) Drift detection.
	UpdateDrift(DeltaTime);

	// 7) Debug draw.
	if (CVarShowVehicleDebug.GetValueOnGameThread() > 0)
	{
		for (UUWAdvancedVehicleWheel* W : Wheels)
		{
			if (W)
			{
				W->DrawDebugWheel(BodyComponent);
			}
		}
	}
}

void UUWAdvancedVehicleComponent::UpdateEngine(float DeltaTime)
{
	const float GearRatio = Gearbox.GearRatios.IsValidIndex(Gearbox.CurrentGear) ? Gearbox.GearRatios[Gearbox.CurrentGear] : 0.0f;

	// Average driven-wheel angular velocity.
	float AvgOmega = 0.0f;
	int32 DriveCount = 0;
	for (UUWAdvancedVehicleWheel* W : Wheels)
	{
		if (W && W->bIsDrive)
		{
			AvgOmega += W->State.AngularVel;
			++DriveCount;
		}
	}
	if (DriveCount > 0)
	{
		AvgOmega /= static_cast<float>(DriveCount);
	}

	// In neutral, throttle revs the engine freely.
	float TargetRPM = Engine.IdleRPM;
	if (!FMath::IsNearlyZero(GearRatio))
	{
		// Engine omega = wheel omega * gear * final-drive.
		const float EngineOmega = FMath::Abs(AvgOmega * GearRatio * Gearbox.FinalDriveRatio);
		// rad/s → RPM: 60 / 2π.
		TargetRPM = EngineOmega * 60.0f / (2.0f * PI);
	}
	else
	{
		TargetRPM = FMath::Lerp(Engine.IdleRPM, Engine.MaxRPM, FMath::Clamp(FMath::Abs(SmoothedThrottle), 0.0f, 1.0f));
	}

	TargetRPM = FMath::Clamp(TargetRPM, Engine.IdleRPM, Engine.MaxRPM);
	CurrentRPM = FMath::FInterpTo(CurrentRPM, TargetRPM, DeltaTime, 6.0f);
}

void UUWAdvancedVehicleComponent::UpdateAutoShift()
{
	if (Gearbox.GearRatios.Num() == 0)
	{
		return;
	}

	const int32 OldGear = Gearbox.CurrentGear;
	const int32 ReverseIdx = 0;
	const int32 NeutralIdx = 1;
	const int32 FirstForward = 2;
	const int32 LastForward = Gearbox.GearRatios.Num() - 1;

	const float UpShiftRPM = Engine.MaxRPM * 0.92f;
	const float DownShiftRPM = Engine.MaxRPM * 0.35f;

	// Reverse engagement: low forward speed + negative throttle.
	if (ForwardSpeedMS < 0.5f && SmoothedThrottle < -0.1f)
	{
		Gearbox.CurrentGear = ReverseIdx;
	}
	// Forward engagement.
	else if (Gearbox.CurrentGear == ReverseIdx && ForwardSpeedMS > -0.2f && SmoothedThrottle > 0.1f)
	{
		Gearbox.CurrentGear = FirstForward;
	}
	// Neutral fallback if everything is near zero.
	else if (FMath::Abs(ForwardSpeedMS) < 0.2f && FMath::Abs(SmoothedThrottle) < 0.05f)
	{
		Gearbox.CurrentGear = NeutralIdx;
	}
	// Up-shift.
	else if (Gearbox.CurrentGear >= FirstForward && Gearbox.CurrentGear < LastForward && CurrentRPM > UpShiftRPM)
	{
		Gearbox.CurrentGear++;
	}
	// Down-shift.
	else if (Gearbox.CurrentGear > FirstForward && CurrentRPM < DownShiftRPM)
	{
		Gearbox.CurrentGear--;
	}

	if (Gearbox.CurrentGear != OldGear)
	{
		OnGearChanged.Broadcast(Gearbox.CurrentGear);
	}
}

void UUWAdvancedVehicleComponent::UpdateDrift(float DeltaTime)
{
	if (!BodyComponent)
	{
		bIsDrifting = false;
		return;
	}

	const FVector BodyVel = BodyComponent->GetPhysicsLinearVelocity() * 0.01f; // cm/s -> m/s
	const FVector BodyForward = BodyComponent->GetForwardVector();
	const float SpeedMS = BodyVel.Size();

	if (SpeedMS < DriftMinSpeed)
	{
		CurrentDriftAngleDeg = 0.0f;
		if (bIsDrifting)
		{
			bIsDrifting = false;
			OnDriftEnded.Broadcast(CurrentDriftScore);
			CurrentDriftScore = 0.0f;
		}
		return;
	}

	const FVector VelNorm = BodyVel.GetSafeNormal();
	const float Cos = FVector::DotProduct(VelNorm, BodyForward);
	const float Rad = FMath::Acos(FMath::Clamp(Cos, -1.0f, 1.0f));
	CurrentDriftAngleDeg = FMath::RadiansToDegrees(Rad);

	const bool bShouldDrift = CurrentDriftAngleDeg >= DriftAngleThresholdDeg;
	if (bShouldDrift && !bIsDrifting)
	{
		bIsDrifting = true;
		CurrentDriftScore = 0.0f;
		OnDriftStarted.Broadcast(CurrentDriftAngleDeg);
	}
	else if (!bShouldDrift && bIsDrifting)
	{
		bIsDrifting = false;
		OnDriftEnded.Broadcast(CurrentDriftScore);
		CurrentDriftScore = 0.0f;
	}

	if (bIsDrifting)
	{
		// Score accumulates angle * speed * dt.
		CurrentDriftScore += CurrentDriftAngleDeg * SpeedMS * DeltaTime;
	}
}
