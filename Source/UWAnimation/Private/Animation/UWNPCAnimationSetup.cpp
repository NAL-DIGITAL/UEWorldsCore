// Copyright NALWorlds Team. All Rights Reserved.

#include "Animation/UWNPCAnimationSetup.h"
#include "Animation/UWAnimationStyleComponent.h"
#include "Animation/UWAnimationStyleData.h"
#include "Animation/UWAnimMLController.h"
#include "Animation/UWMotionStyleDatabase.h"
#include "Animation/UWFacialAnimComponent.h"
#include "Animation/UWInteractionAnimComponent.h"
#include "ML/UWNNEInferenceComponent.h"
#include "UWAnimationModule.h"

UUWNPCAnimationSetup::UUWNPCAnimationSetup()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);

	// Always-on components
	StyleComp = CreateDefaultSubobject<UUWAnimationStyleComponent>(TEXT("AnimationStyle"));
	MotionStyleComp = CreateDefaultSubobject<UUWMotionStyleComponent>(TEXT("MotionStyle"));

	// ML components (can be enabled/disabled via config)
	BodyInferenceComp = CreateDefaultSubobject<UUWNNEInferenceComponent>(TEXT("BodyInference"));
	MLController = CreateDefaultSubobject<UUWAnimMLController>(TEXT("MLController"));
	MLController->bAutoInitialize = false; // We'll initialize after applying config

	// Optional components
	FacialComp = CreateDefaultSubobject<UUWFacialAnimComponent>(TEXT("FacialAnim"));
	InteractionComp = CreateDefaultSubobject<UUWInteractionAnimComponent>(TEXT("InteractionAnim"));
}

void UUWNPCAnimationSetup::BeginPlay()
{
	Super::BeginPlay();
	ApplyConfiguration();
}

void UUWNPCAnimationSetup::ApplyConfiguration()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// --- Style Component ---
	if (StyleComp && StyleData)
	{
		StyleComp->StyleData = StyleData;
	}

	// --- Motion Style ---
	if (MotionStyleComp && MotionStyleDB)
	{
		MotionStyleComp->StyleDatabase = MotionStyleDB;
	}

	// --- ML Body Animation ---
	if (bEnableMLBody)
	{
		if (BodyInferenceComp)
		{
			BodyInferenceComp->ModelConfig = BodyModelConfig;
		}
		if (MLController)
		{
			MLController->bAutoInitialize = false;
			// Initialize manually after config is applied
			if (!MLController->Initialize())
			{
				UE_LOG(LogUWAnimation, Warning, TEXT("%s: ML body animation init failed — running without ML"),
					*Owner->GetName());
			}
		}
	}
	else
	{
		// Disable ML components if not needed
		if (BodyInferenceComp)
		{
			BodyInferenceComp->SetComponentTickEnabled(false);
		}
		if (MLController)
		{
			MLController->SetComponentTickEnabled(false);
		}
	}

	// --- Facial Animation ---
	if (bEnableFacial && FacialComp)
	{
		FacialComp->FacialModelConfig = FacialModelConfig;
	}
	else if (FacialComp)
	{
		FacialComp->SetComponentTickEnabled(false);
	}

	// --- Interactions ---
	if (bEnableInteractions && InteractionComp && InteractionData)
	{
		InteractionComp->InteractionData = InteractionData;
	}
	else if (InteractionComp && !bEnableInteractions)
	{
		InteractionComp->SetComponentTickEnabled(false);
	}

	UE_LOG(LogUWAnimation, Log, TEXT("%s: NPC Animation Setup complete — ML:%s Facial:%s Interactions:%s"),
		*Owner->GetName(),
		bEnableMLBody ? TEXT("ON") : TEXT("OFF"),
		bEnableFacial ? TEXT("ON") : TEXT("OFF"),
		bEnableInteractions ? TEXT("ON") : TEXT("OFF"));
}
