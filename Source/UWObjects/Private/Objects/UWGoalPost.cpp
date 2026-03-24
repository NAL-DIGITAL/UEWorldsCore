// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWGoalPost.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameplayTagAssetInterface.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWGoalPost::AUWGoalPost()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	GoalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GoalMesh"));
	GoalMesh->SetupAttachment(Root);
	GoalMesh->SetCollisionProfileName(TEXT("BlockAll"));

	GoalTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("GoalTrigger"));
	GoalTrigger->SetupAttachment(Root);
	GoalTrigger->SetBoxExtent(FVector(50.0f, 200.0f, 150.0f));
	GoalTrigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	GoalTrigger->SetGenerateOverlapEvents(true);
}

void AUWGoalPost::BeginPlay()
{
	Super::BeginPlay();

	// Update trigger size from settings
	GoalTrigger->SetBoxExtent(GoalSize);

	if (GoalTrigger)
	{
		GoalTrigger->OnComponentBeginOverlap.AddDynamic(this, &AUWGoalPost::OnGoalOverlapBegin);
	}
}

void AUWGoalPost::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWGoalPost, TotalGoals);
}

void AUWGoalPost::OnGoalOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this)
	{
		return;
	}

	if (!HasAuthority())
	{
		return;
	}

	if (IsDisabled() || !IsActive())
	{
		return;
	}

	// Cooldown check
	if (GetWorld())
	{
		const float CurrentTime = GetWorld()->GetTimeSeconds();
		if ((CurrentTime - LastGoalTime) < GoalCooldown)
		{
			return;
		}
	}

	if (bRequiresBall && !IsBallActor(OtherActor))
	{
		return;
	}

	ProcessGoal(OtherActor);
}

bool AUWGoalPost::IsBallActor(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	// Check for UW.Object.Ball tag
	if (const IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Actor))
	{
		FGameplayTagContainer ActorTags;
		TagInterface->GetOwnedGameplayTags(ActorTags);

		static const FGameplayTag BallTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Object.Ball")), false);
		if (BallTag.IsValid())
		{
			return ActorTags.HasTag(BallTag);
		}
	}

	// Fallback: check class name
	return Actor->GetClass()->GetName().Contains(TEXT("Ball"));
}

void AUWGoalPost::ProcessGoal(AActor* ScoringActor)
{
	if (GetWorld())
	{
		LastGoalTime = GetWorld()->GetTimeSeconds();
	}

	TotalGoals++;

	OnGoalScored.Broadcast(this, TeamID, ScoringActor);
	K2_OnGoalScored(TeamID, ScoringActor);
	K2_PlayGoalEffect();

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("GoalScored"));
	Payload.bBoolValue = true;
	Payload.Value = static_cast<float>(ScoreValue);
	Payload.RelatedActor = ScoringActor;
	Payload.CustomFloats.Add(FName(TEXT("TeamID")), static_cast<float>(TeamID));
	Payload.CustomFloats.Add(FName(TEXT("TotalGoals")), static_cast<float>(TotalGoals));
	SendSignal(FName(TEXT("GoalScored")), Payload);

	UE_LOG(LogUWObjects, Log, TEXT("GoalPost %s: Goal scored by %s for Team %d! (Total: %d)"),
		*GetName(), *ScoringActor->GetName(), TeamID, TotalGoals);
}

void AUWGoalPost::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("SetTeam")))
	{
		TeamID = static_cast<int32>(Payload.Value);
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
}

void AUWGoalPost::Reset()
{
	Super::Reset();

	TotalGoals = 0;
	LastGoalTime = -100.0f;
}
