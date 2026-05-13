// Copyright NALWorlds Team. All Rights Reserved.

#include "VehicleAdvanced/UWVehicleSetupAsset.h"

namespace
{
	/** Helper: build a standard 4-wheel layout for an open-wheel-ish car.
	 *  Positions in cm relative to body origin. */
	void Build4WheelLayout(TArray<FUWWheelSetup>& OutWheels,
		float HalfWheelbase, float HalfTrack, float DropZ,
		float WheelRadius, const FUWTireModel& FrontTire,
		const FUWTireModel& RearTire, const FUWSuspensionConfig& Susp,
		bool bFrontWheelDrive, bool bRearWheelDrive)
	{
		OutWheels.Reset(4);

		// FL — Front Left
		FUWWheelSetup FL;
		FL.LocalOffset = FVector(+HalfWheelbase, -HalfTrack, DropZ);
		FL.WheelRadius = WheelRadius;
		FL.TireModel = FrontTire;
		FL.Suspension = Susp;
		FL.bIsDrive = bFrontWheelDrive;
		FL.bIsSteering = true;
		FL.bIsHandbrake = false;
		OutWheels.Add(FL);

		// FR — Front Right
		FUWWheelSetup FR = FL;
		FR.LocalOffset.Y = +HalfTrack;
		OutWheels.Add(FR);

		// RL — Rear Left
		FUWWheelSetup RL;
		RL.LocalOffset = FVector(-HalfWheelbase, -HalfTrack, DropZ);
		RL.WheelRadius = WheelRadius;
		RL.TireModel = RearTire;
		RL.Suspension = Susp;
		RL.bIsDrive = bRearWheelDrive;
		RL.bIsSteering = false;
		RL.bIsHandbrake = true;
		OutWheels.Add(RL);

		// RR
		FUWWheelSetup RR = RL;
		RR.LocalOffset.Y = +HalfTrack;
		OutWheels.Add(RR);
	}
}

UUWVehicleSetupAsset::UUWVehicleSetupAsset()
{
	ApplyPreset();
}

void UUWVehicleSetupAsset::ApplyPreset()
{
	// Default suspension (will be tweaked per preset).
	FUWSuspensionConfig Susp;
	FUWTireModel FrontTire;
	FUWTireModel RearTire;

	switch (Preset)
	{
	default:
	case EUWVehiclePreset::None:
		// Don't touch user data — used when loading from file.
		return;

	case EUWVehiclePreset::Sport:
	{
		Engine.MaxTorque = 400.0f;
		Engine.MaxRPM = 7500.0f;
		Engine.IdleRPM = 850.0f;
		Engine.TorqueCurve = { 0.50f, 0.75f, 0.95f, 1.00f, 0.98f, 0.90f, 0.70f, 0.40f };

		Gearbox.GearRatios = { -3.5f, 0.0f, 3.0f, 2.0f, 1.4f, 1.0f, 0.8f, 0.6f };
		Gearbox.FinalDriveRatio = 3.7f;
		Gearbox.CurrentGear = 1;

		Susp.SpringStrength = 65000.0f;
		Susp.DampingForce = 5000.0f;
		Susp.RestLength = 30.0f;
		Susp.MaxLength = 50.0f;
		Susp.MinLength = 10.0f;

		FrontTire.LongCoefs = FUWPacejkaCoefficients{ 10.0f, 1.9f, 1.0f, 0.97f };
		FrontTire.LatCoefs  = FUWPacejkaCoefficients{ 10.0f, 1.65f, 1.0f, 0.97f };
		FrontTire.Friction = 1.0f;
		RearTire = FrontTire;

		Mass = 1400.0f;
		DragCoefficient = 5.0f;
		Build4WheelLayout(Wheels, 130.0f, 80.0f, -25.0f, 35.0f, FrontTire, RearTire, Susp, false, true);
		break;
	}

	case EUWVehiclePreset::Drift:
	{
		Engine.MaxTorque = 500.0f;
		Engine.MaxRPM = 8000.0f;
		Engine.IdleRPM = 900.0f;
		Engine.TorqueCurve = { 0.30f, 0.55f, 0.85f, 1.00f, 1.00f, 0.95f, 0.80f, 0.60f };

		Gearbox.GearRatios = { -3.5f, 0.0f, 3.3f, 2.1f, 1.5f, 1.1f, 0.85f, 0.7f };
		Gearbox.FinalDriveRatio = 4.0f;
		Gearbox.CurrentGear = 1;

		Susp = FUWSuspensionConfig{ 55000.0f, 3500.0f, 30.0f, 55.0f, 10.0f };

		FrontTire.LongCoefs = FUWPacejkaCoefficients{ 10.0f, 1.9f, 1.05f, 0.97f };
		FrontTire.LatCoefs  = FUWPacejkaCoefficients{ 10.0f, 1.65f, 1.05f, 0.97f };
		FrontTire.Friction = 1.05f;
		// Rear: deliberately low lateral grip so the car oversteers easily.
		RearTire.LongCoefs = FUWPacejkaCoefficients{ 9.0f, 1.85f, 0.90f, 0.97f };
		RearTire.LatCoefs  = FUWPacejkaCoefficients{ 8.0f, 1.55f, 0.65f, 0.97f };
		RearTire.Friction = 0.80f;

		Mass = 1350.0f;
		DragCoefficient = 4.5f;
		Build4WheelLayout(Wheels, 135.0f, 82.0f, -25.0f, 35.0f, FrontTire, RearTire, Susp, false, true);
		break;
	}

	case EUWVehiclePreset::Offroad:
	{
		Engine.MaxTorque = 500.0f;
		Engine.MaxRPM = 6500.0f;
		Engine.IdleRPM = 800.0f;
		Engine.TorqueCurve = { 0.70f, 0.90f, 1.00f, 1.00f, 0.95f, 0.85f, 0.65f, 0.45f };

		Gearbox.GearRatios = { -4.0f, 0.0f, 4.0f, 2.5f, 1.7f, 1.2f, 0.9f, 0.7f };
		Gearbox.FinalDriveRatio = 4.2f;
		Gearbox.CurrentGear = 1;

		Susp = FUWSuspensionConfig{ 40000.0f, 3000.0f, 50.0f, 90.0f, 15.0f };

		FrontTire.LongCoefs = FUWPacejkaCoefficients{ 8.0f, 1.8f, 0.95f, 0.97f };
		FrontTire.LatCoefs  = FUWPacejkaCoefficients{ 7.0f, 1.55f, 0.90f, 0.97f };
		FrontTire.Friction = 0.95f;
		RearTire = FrontTire;

		Mass = 1800.0f;
		DragCoefficient = 7.0f;
		Build4WheelLayout(Wheels, 140.0f, 90.0f, -45.0f, 45.0f, FrontTire, RearTire, Susp, true, true);
		break;
	}

	case EUWVehiclePreset::Truck:
	{
		Engine.MaxTorque = 1200.0f;
		Engine.MaxRPM = 4500.0f;
		Engine.IdleRPM = 700.0f;
		Engine.TorqueCurve = { 0.90f, 1.00f, 1.00f, 0.95f, 0.85f, 0.70f, 0.55f, 0.40f };

		Gearbox.GearRatios = { -4.5f, 0.0f, 5.0f, 3.2f, 2.2f, 1.5f, 1.0f, 0.75f, 0.6f };
		Gearbox.FinalDriveRatio = 4.5f;
		Gearbox.CurrentGear = 1;

		Susp = FUWSuspensionConfig{ 90000.0f, 7000.0f, 40.0f, 60.0f, 12.0f };

		FrontTire.LongCoefs = FUWPacejkaCoefficients{ 9.0f, 1.85f, 1.0f, 0.97f };
		FrontTire.LatCoefs  = FUWPacejkaCoefficients{ 9.0f, 1.60f, 1.0f, 0.97f };
		FrontTire.Friction = 1.0f;
		RearTire = FrontTire;

		Mass = 4500.0f;
		DragCoefficient = 10.0f;
		Build4WheelLayout(Wheels, 180.0f, 110.0f, -30.0f, 50.0f, FrontTire, RearTire, Susp, false, true);
		break;
	}

	case EUWVehiclePreset::Hypercar:
	{
		Engine.MaxTorque = 800.0f;
		Engine.MaxRPM = 9000.0f;
		Engine.IdleRPM = 1100.0f;
		Engine.TorqueCurve = { 0.30f, 0.55f, 0.80f, 0.95f, 1.00f, 1.00f, 0.95f, 0.80f, 0.50f };

		Gearbox.GearRatios = { -3.0f, 0.0f, 2.8f, 1.9f, 1.4f, 1.05f, 0.85f, 0.70f, 0.58f };
		Gearbox.FinalDriveRatio = 3.4f;
		Gearbox.CurrentGear = 1;

		Susp = FUWSuspensionConfig{ 90000.0f, 6500.0f, 22.0f, 40.0f, 8.0f };

		FrontTire.LongCoefs = FUWPacejkaCoefficients{ 12.0f, 1.95f, 1.10f, 0.97f };
		FrontTire.LatCoefs  = FUWPacejkaCoefficients{ 11.0f, 1.70f, 1.10f, 0.97f };
		FrontTire.Friction = 1.15f;
		RearTire = FrontTire;

		Mass = 1500.0f;
		DragCoefficient = 6.0f;
		Build4WheelLayout(Wheels, 145.0f, 90.0f, -20.0f, 35.0f, FrontTire, RearTire, Susp, false, true);
		break;
	}
	}
}

#if WITH_EDITOR
void UUWVehicleSetupAsset::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (PropertyChangedEvent.GetPropertyName() == GET_MEMBER_NAME_CHECKED(UUWVehicleSetupAsset, Preset))
	{
		ApplyPreset();
	}
}
#endif
