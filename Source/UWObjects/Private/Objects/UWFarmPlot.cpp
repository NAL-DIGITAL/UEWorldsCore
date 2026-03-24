// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWFarmPlot.h"
#include "Objects/UWCropDatabase.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Net/UnrealNetwork.h"
#include "Engine/StreamableManager.h"
#include "Engine/AssetManager.h"
#include "UWObjects.h"

AUWFarmPlot::AUWFarmPlot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f; // Tick twice per second — farming doesn't need per-frame precision
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	PlotMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlotMesh"));
	PlotMesh->SetupAttachment(Root);
	PlotMesh->SetCollisionProfileName(TEXT("BlockAll"));

	CropMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CropMesh"));
	CropMesh->SetupAttachment(Root);
	CropMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 5.0f)); // Slightly above soil
	CropMesh->SetCollisionProfileName(TEXT("NoCollision"));
	CropMesh->SetVisibility(false);

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(Root);
	InteractionBox->SetBoxExtent(FVector(100.0f, 100.0f, 50.0f));
	InteractionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionBox->SetGenerateOverlapEvents(true);
}

void AUWFarmPlot::BeginPlay()
{
	Super::BeginPlay();

	// Apply configured plot size to interaction box
	InteractionBox->SetBoxExtent(FVector(PlotSize.X * 0.5f, PlotSize.Y * 0.5f, 50.0f));

	if (bStartTilled)
	{
		bIsTilled = true;
	}

	// Auto-plant default crop if specified and we have authority
	if (HasAuthority() && !DefaultCropID.IsNone() && bIsTilled)
	{
		Plant(DefaultCropID, nullptr);
	}

	UpdateCropVisuals();
}

void AUWFarmPlot::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Only server advances growth
	if (!HasAuthority())
	{
		return;
	}

	// Nothing to update if no crop is actively growing
	if (CurrentCropState != EUWCropState::Planted && CurrentCropState != EUWCropState::Growing)
	{
		return;
	}

	// --- Moisture drain ---
	if (PlantedCrop.bRequiresWatering && MoistureLevel > 0.0f)
	{
		MoistureLevel = FMath::Max(0.0f, MoistureLevel - PlantedCrop.WaterDrainRate * DeltaTime);
	}

	// --- Wither check ---
	if (PlantedCrop.bCanWither && PlantedCrop.bRequiresWatering && MoistureLevel <= 0.0f)
	{
		ZeroMoistureTime += DeltaTime;
		if (ZeroMoistureTime >= PlantedCrop.WitherTime)
		{
			SetCropState(EUWCropState::Withered);
			return;
		}
	}
	else
	{
		ZeroMoistureTime = 0.0f;
	}

	// --- Growth ---
	bool bCanGrow = true;
	if (PlantedCrop.bRequiresWatering && MoistureLevel < PlantedCrop.WaterThreshold)
	{
		bCanGrow = false; // Not enough water — growth paused
	}

	if (bCanGrow && PlantedCrop.GrowthTime > 0.0f)
	{
		const float Rate = GetEffectiveGrowthRate();
		const float ProgressDelta = (DeltaTime / PlantedCrop.GrowthTime) * Rate;
		GrowthProgress = FMath::Clamp(GrowthProgress + ProgressDelta, 0.0f, 1.0f);

		// Transition from Planted to Growing on first tick of actual growth
		if (CurrentCropState == EUWCropState::Planted && GrowthProgress > 0.0f)
		{
			SetCropState(EUWCropState::Growing);
		}

		// Check growth stage advancement
		const int32 NewStage = CalculateGrowthStage();
		if (NewStage != CurrentGrowthStage)
		{
			CurrentGrowthStage = NewStage;
			UpdateCropVisuals();

			// Broadcast growth stage changed
			OnGrowthStageChanged.Broadcast(this, CurrentGrowthStage);
			K2_OnGrowthStageChanged(CurrentGrowthStage);

			FUWSignalPayload StagePayload;
			StagePayload.SignalName = FName(TEXT("OnGrowthStageChanged"));
			StagePayload.Value = static_cast<float>(CurrentGrowthStage);
			StagePayload.RelatedActor = this;
			SendSignal(FName(TEXT("OnGrowthStageChanged")), StagePayload);
		}

		// Check maturity
		if (GrowthProgress >= 1.0f)
		{
			SetCropState(EUWCropState::Harvestable);
		}
	}
}

void AUWFarmPlot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWFarmPlot, bIsTilled);
	DOREPLIFETIME(AUWFarmPlot, CurrentCropState);
	DOREPLIFETIME(AUWFarmPlot, GrowthProgress);
	DOREPLIFETIME(AUWFarmPlot, MoistureLevel);
	DOREPLIFETIME(AUWFarmPlot, CurrentGrowthStage);
	DOREPLIFETIME(AUWFarmPlot, PlantedCrop);
}

// ========== Actions ==========

bool AUWFarmPlot::Till(AActor* Farmer)
{
	if (IsDisabled())
	{
		return false;
	}

	if (bIsTilled)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("FarmPlot %s: Already tilled"), *GetName());
		return false;
	}

	// Can only till when empty
	if (CurrentCropState != EUWCropState::Empty)
	{
		return false;
	}

	bIsTilled = true;

	OnTilled.Broadcast(this);
	K2_OnTilled(Farmer);

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("OnTilled"));
	Payload.RelatedActor = Farmer;
	SendSignal(FName(TEXT("OnTilled")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("FarmPlot %s: Tilled by %s"),
		*GetName(), Farmer ? *Farmer->GetName() : TEXT("NULL"));

	return true;
}

bool AUWFarmPlot::Plant(FName CropID, AActor* Farmer)
{
	if (IsDisabled())
	{
		return false;
	}

	if (!bIsTilled)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("FarmPlot %s: Cannot plant — not tilled"), *GetName());
		return false;
	}

	if (CurrentCropState != EUWCropState::Empty)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("FarmPlot %s: Cannot plant — plot not empty (state: %d)"),
			*GetName(), static_cast<int32>(CurrentCropState));
		return false;
	}

	if (!CropDatabase)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("FarmPlot %s: No CropDatabase assigned"), *GetName());
		return false;
	}

	const FUWCropDefinition* CropDef = CropDatabase->FindCropByID(CropID);
	if (!CropDef)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("FarmPlot %s: CropID '%s' not found in database"),
			*GetName(), *CropID.ToString());
		return false;
	}

	PlantedCrop = *CropDef;
	GrowthProgress = 0.0f;
	CurrentGrowthStage = 0;
	ZeroMoistureTime = 0.0f;
	SetCropState(EUWCropState::Planted);

	UpdateCropVisuals();

	OnPlanted.Broadcast(this, CropID);
	K2_OnPlanted(CropID);

	SendCropSignal(FName(TEXT("OnPlanted")));

	UE_LOG(LogUWObjects, Verbose, TEXT("FarmPlot %s: Planted '%s' by %s"),
		*GetName(), *CropID.ToString(), Farmer ? *Farmer->GetName() : TEXT("NULL"));

	return true;
}

void AUWFarmPlot::Water(float Amount)
{
	if (IsDisabled())
	{
		return;
	}

	if (CurrentCropState == EUWCropState::Empty || CurrentCropState == EUWCropState::Withered)
	{
		return; // No point watering empty or dead plots
	}

	const float OldMoisture = MoistureLevel;
	MoistureLevel = FMath::Clamp(MoistureLevel + Amount, 0.0f, 100.0f);

	if (MoistureLevel > OldMoisture)
	{
		// Reset wither timer when watered
		ZeroMoistureTime = 0.0f;
		K2_OnWatered(MoistureLevel);

		UE_LOG(LogUWObjects, Verbose, TEXT("FarmPlot %s: Watered +%.1f (now %.1f)"),
			*GetName(), Amount, MoistureLevel);
	}
}

TArray<FName> AUWFarmPlot::Harvest(AActor* Farmer)
{
	TArray<FName> Result;

	if (IsDisabled())
	{
		return Result;
	}

	if (CurrentCropState != EUWCropState::Harvestable)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("FarmPlot %s: Cannot harvest — not harvestable (state: %d)"),
			*GetName(), static_cast<int32>(CurrentCropState));
		return Result;
	}

	// Calculate yield within the defined range
	const int32 MinYield = PlantedCrop.HarvestAmountMin;
	const int32 MaxYield = FMath::Max(PlantedCrop.HarvestAmountMin, PlantedCrop.HarvestAmountMax);
	const int32 Yield = FMath::RandRange(MinYield, MaxYield);

	for (int32 i = 0; i < Yield; ++i)
	{
		Result.Add(PlantedCrop.HarvestItemID);
	}

	const FName HarvestedCropID = PlantedCrop.CropID;

	// Broadcast harvest events before clearing state
	OnHarvested.Broadcast(this, HarvestedCropID, Result);
	K2_OnHarvested(Farmer, Result);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("OnHarvested"));
	Payload.Value = static_cast<float>(Yield);
	Payload.RelatedActor = Farmer;
	Payload.CustomStrings.Add(FName(TEXT("CropID")), HarvestedCropID.ToString());
	SendSignal(FName(TEXT("OnHarvested")), Payload);

	// Reset plot — goes back to tilled empty state
	PlantedCrop = FUWCropDefinition();
	GrowthProgress = 0.0f;
	CurrentGrowthStage = 0;
	MoistureLevel = 0.0f;
	ZeroMoistureTime = 0.0f;
	SetCropState(EUWCropState::Empty);

	UpdateCropVisuals();

	UE_LOG(LogUWObjects, Verbose, TEXT("FarmPlot %s: Harvested '%s' (yield: %d) by %s"),
		*GetName(), *HarvestedCropID.ToString(), Yield,
		Farmer ? *Farmer->GetName() : TEXT("NULL"));

	return Result;
}

bool AUWFarmPlot::ClearPlot(AActor* Farmer)
{
	if (IsDisabled())
	{
		return false;
	}

	// Can only clear withered crops or return empty plot to initial state
	if (CurrentCropState != EUWCropState::Withered && CurrentCropState != EUWCropState::Empty)
	{
		return false;
	}

	PlantedCrop = FUWCropDefinition();
	GrowthProgress = 0.0f;
	CurrentGrowthStage = 0;
	MoistureLevel = 0.0f;
	ZeroMoistureTime = 0.0f;
	SetCropState(EUWCropState::Empty);
	// Plot stays tilled after clearing

	UpdateCropVisuals();

	UE_LOG(LogUWObjects, Verbose, TEXT("FarmPlot %s: Cleared by %s"),
		*GetName(), Farmer ? *Farmer->GetName() : TEXT("NULL"));

	return true;
}

bool AUWFarmPlot::HasCrop() const
{
	return CurrentCropState == EUWCropState::Planted
		|| CurrentCropState == EUWCropState::Growing
		|| CurrentCropState == EUWCropState::Mature
		|| CurrentCropState == EUWCropState::Harvestable;
}

// ========== IUWInteractable ==========

bool AUWFarmPlot::CanInteract_Implementation(AActor* InInstigator) const
{
	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	// Always interactable in some way unless disabled
	return true;
}

bool AUWFarmPlot::Interact_Implementation(AActor* InInstigator)
{
	if (!HasAuthority())
	{
		return false;
	}

	switch (CurrentCropState)
	{
	case EUWCropState::Empty:
		if (!bIsTilled)
		{
			return Till(InInstigator);
		}
		// If tilled but no crop, interaction does nothing — planting requires specifying a CropID
		// (done via UI or signal). Return false so the UI knows to prompt crop selection.
		return false;

	case EUWCropState::Planted:
	case EUWCropState::Growing:
		// Interaction while growing = water (convenience for hand-watering)
		Water(15.0f);
		return true;

	case EUWCropState::Mature:
	case EUWCropState::Harvestable:
		{
			TArray<FName> Items = Harvest(InInstigator);
			return Items.Num() > 0;
		}

	case EUWCropState::Withered:
		return ClearPlot(InInstigator);

	default:
		return false;
	}
}

FText AUWFarmPlot::GetInteractionText_Implementation() const
{
	switch (CurrentCropState)
	{
	case EUWCropState::Empty:
		if (!bIsTilled)
		{
			return FText::FromString(TEXT("Till Soil"));
		}
		return FText::FromString(TEXT("Plant Seed"));

	case EUWCropState::Planted:
	case EUWCropState::Growing:
		return FText::FromString(TEXT("Water Crop"));

	case EUWCropState::Mature:
	case EUWCropState::Harvestable:
		return FText::FromString(TEXT("Harvest"));

	case EUWCropState::Withered:
		return FText::FromString(TEXT("Clear Withered Crop"));

	default:
		return FText::GetEmpty();
	}
}

// ========== Signals ==========

void AUWFarmPlot::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Water")))
	{
		const float Amount = (Payload.Value > 0.0f) ? Payload.Value : 10.0f;
		Water(Amount);
	}
	else if (SignalName == FName(TEXT("Harvest")))
	{
		Harvest(Payload.RelatedActor);
	}
	else if (SignalName == FName(TEXT("Plant")))
	{
		const FString* CropIDStr = Payload.CustomStrings.Find(FName(TEXT("CropID")));
		if (CropIDStr && !CropIDStr->IsEmpty())
		{
			Plant(FName(**CropIDStr), Payload.RelatedActor);
		}
		else
		{
			UE_LOG(LogUWObjects, Warning, TEXT("FarmPlot %s: Received 'Plant' signal without CropID in CustomStrings"),
				*GetName());
		}
	}
	else if (SignalName == FName(TEXT("Till")))
	{
		Till(Payload.RelatedActor);
	}
	else if (SignalName == FName(TEXT("Clear")))
	{
		ClearPlot(Payload.RelatedActor);
	}
	else if (SignalName == FName(TEXT("SetSeason")))
	{
		// Value maps to EUWSeasonPreference: 0=Any, 1=Spring, 2=Summer, 3=Autumn, 4=Winter
		const int32 SeasonInt = FMath::Clamp(static_cast<int32>(Payload.Value), 0, 4);
		CurrentSeason = static_cast<EUWSeasonPreference>(SeasonInt);
		UE_LOG(LogUWObjects, Verbose, TEXT("FarmPlot %s: Season set to %d"), *GetName(), SeasonInt);
	}
}

void AUWFarmPlot::Reset()
{
	Super::Reset();

	PlantedCrop = FUWCropDefinition();
	CurrentCropState = EUWCropState::Empty;
	GrowthProgress = 0.0f;
	MoistureLevel = 0.0f;
	CurrentGrowthStage = 0;
	ZeroMoistureTime = 0.0f;
	bIsTilled = bStartTilled;

	UpdateCropVisuals();
}

// ========== Replication Callbacks ==========

void AUWFarmPlot::OnRep_CropState()
{
	UpdateCropVisuals();
}

void AUWFarmPlot::OnRep_IsTilled()
{
	// Could update soil visuals (tilled vs untilled texture) via Blueprint event
}

// ========== Internal ==========

void AUWFarmPlot::UpdateCropVisuals()
{
	if (CurrentCropState == EUWCropState::Empty)
	{
		CropMesh->SetVisibility(false);
		CropMesh->SetStaticMesh(nullptr);
		return;
	}

	if (CurrentCropState == EUWCropState::Withered)
	{
		CropMesh->SetVisibility(true);
		if (PlantedCrop.WitheredMesh.IsValid())
		{
			UStaticMesh* Mesh = PlantedCrop.WitheredMesh.Get();
			if (Mesh)
			{
				CropMesh->SetStaticMesh(Mesh);
			}
		}
		return;
	}

	if (CurrentCropState == EUWCropState::Harvestable || CurrentCropState == EUWCropState::Mature)
	{
		CropMesh->SetVisibility(true);
		if (PlantedCrop.MatureMesh.IsValid())
		{
			UStaticMesh* Mesh = PlantedCrop.MatureMesh.Get();
			if (Mesh)
			{
				CropMesh->SetStaticMesh(Mesh);
			}
		}
		return;
	}

	// Growing stages
	CropMesh->SetVisibility(true);
	if (PlantedCrop.GrowthMeshes.IsValidIndex(CurrentGrowthStage))
	{
		TSoftObjectPtr<UStaticMesh>& SoftMesh = PlantedCrop.GrowthMeshes[CurrentGrowthStage];
		if (SoftMesh.IsValid())
		{
			UStaticMesh* Mesh = SoftMesh.Get();
			if (Mesh)
			{
				CropMesh->SetStaticMesh(Mesh);
			}
		}
	}

	// If no mesh assigned, scale the crop mesh based on growth progress as a fallback
	const float ScaleFactor = FMath::Lerp(0.1f, 1.0f, GrowthProgress);
	CropMesh->SetRelativeScale3D(FVector(ScaleFactor));
}

int32 AUWFarmPlot::CalculateGrowthStage() const
{
	if (PlantedCrop.GrowthStages <= 1)
	{
		return 0;
	}

	// Map 0.0-1.0 progress to 0...(GrowthStages-1)
	const int32 Stage = FMath::FloorToInt32(GrowthProgress * PlantedCrop.GrowthStages);
	return FMath::Clamp(Stage, 0, PlantedCrop.GrowthStages - 1);
}

float AUWFarmPlot::GetEffectiveGrowthRate() const
{
	// Base rate scaled by soil quality (0-1 → 0.5-1.5 range so even poor soil grows, slowly)
	float Rate = 0.5f + SoilQuality;

	// Season bonus
	if (IsPreferredSeason())
	{
		Rate *= PlantedCrop.SeasonGrowthMultiplier;
	}

	return Rate;
}

void AUWFarmPlot::SetCropState(EUWCropState NewState)
{
	if (CurrentCropState == NewState)
	{
		return;
	}

	const EUWCropState OldState = CurrentCropState;
	CurrentCropState = NewState;

	switch (NewState)
	{
	case EUWCropState::Harvestable:
		OnHarvestable.Broadcast(this, PlantedCrop.CropID);
		K2_OnHarvestable();
		SendCropSignal(FName(TEXT("OnHarvestable")));
		break;

	case EUWCropState::Withered:
		OnWithered.Broadcast(this, PlantedCrop.CropID);
		K2_OnWithered();
		SendCropSignal(FName(TEXT("OnWithered")));
		break;

	default:
		break;
	}

	UpdateCropVisuals();
}

void AUWFarmPlot::SendCropSignal(FName SignalName)
{
	FUWSignalPayload Payload;
	Payload.SignalName = SignalName;
	Payload.RelatedActor = this;
	if (!PlantedCrop.CropID.IsNone())
	{
		Payload.CustomStrings.Add(FName(TEXT("CropID")), PlantedCrop.CropID.ToString());
	}
	SendSignal(SignalName, Payload);
}

bool AUWFarmPlot::IsPreferredSeason() const
{
	if (PlantedCrop.PreferredSeason == EUWSeasonPreference::Any)
	{
		return false; // "Any" means no bonus, grows at base rate
	}

	if (CurrentSeason == EUWSeasonPreference::Any)
	{
		return false; // Season system not active
	}

	return CurrentSeason == PlantedCrop.PreferredSeason;
}
