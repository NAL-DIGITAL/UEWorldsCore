// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWPurchasePad.h"
// Building/UWOwnershipComponent.h removed — unused (referenced only in a comment) and
// would pull in UWGameplay, reintroducing the UWObjects ↔ UWGameplay DLL cycle.
#include "Character/UWCharacter.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Economy/UWEconomySubsystem.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

AUWPurchasePad::AUWPurchasePad()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::LowFrequency;

	PadRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PadRoot"));
	RootComponent = PadRoot;

	PadDisplayMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PadDisplayMesh"));
	PadDisplayMesh->SetupAttachment(PadRoot);
	PadDisplayMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	PriceTextRender = CreateDefaultSubobject<UTextRenderComponent>(TEXT("PriceText"));
	PriceTextRender->SetupAttachment(PadRoot);
	PriceTextRender->SetRelativeLocation(FVector(0.f, 0.f, 80.f));
	PriceTextRender->SetHorizontalAlignment(EHTA_Center);

	OverlapSphere = CreateDefaultSubobject<USphereComponent>(TEXT("OverlapSphere"));
	OverlapSphere->SetupAttachment(PadRoot);
	OverlapSphere->SetSphereRadius(120.f);
	OverlapSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	OverlapSphere->OnComponentBeginOverlap.AddDynamic(this, &AUWPurchasePad::OnOverlapBegin);
}

void AUWPurchasePad::BeginPlay()
{
	Super::BeginPlay();

	RefreshPriceText();
	ApplyPurchasedVisuals();
}

void AUWPurchasePad::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (OverlapSphere)
	{
		OverlapSphere->OnComponentBeginOverlap.RemoveDynamic(this, &AUWPurchasePad::OnOverlapBegin);
	}
	Super::EndPlay(EndPlayReason);
}

void AUWPurchasePad::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AUWPurchasePad, bPurchased);
}

void AUWPurchasePad::OnOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bPurchased || !OtherActor)
	{
		return;
	}

	AUWCharacter* AsCharacter = Cast<AUWCharacter>(OtherActor);
	if (!AsCharacter)
	{
		return;
	}

	if (!IsAvailableFor(AsCharacter))
	{
		return;
	}

	if (HasAuthority())
	{
		TryPurchase(AsCharacter);
	}
	else
	{
		// Client -> server forwarder. Server validates funds + ownership.
		ServerTryPurchase(AsCharacter);
	}
}

bool AUWPurchasePad::IsAvailableFor(AActor* Player) const
{
	if (PrerequisitePadID.IsNone())
	{
		return true;
	}

	// Find a sibling pad with matching ID owned by the same owner actor (UWOwnershipComponent
	// on this pad's outer / chain). Same-owner means same GetOwner() actor at the top.
	AActor* MyTopOwner = GetOwner();
	while (MyTopOwner && MyTopOwner->GetOwner())
	{
		MyTopOwner = MyTopOwner->GetOwner();
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	for (TActorIterator<AUWPurchasePad> It(World); It; ++It)
	{
		AUWPurchasePad* Other = *It;
		if (!Other || Other == this) { continue; }
		if (Other->PadID != PrerequisitePadID) { continue; }
		if (!Other->bPurchased) { continue; }

		AActor* OtherTopOwner = Other->GetOwner();
		while (OtherTopOwner && OtherTopOwner->GetOwner())
		{
			OtherTopOwner = OtherTopOwner->GetOwner();
		}

		// If neither has an outer-owner chain we accept any purchased prerequisite (single-tycoon levels).
		if (!MyTopOwner || !OtherTopOwner || MyTopOwner == OtherTopOwner)
		{
			return true;
		}
	}

	return false;
}

void AUWPurchasePad::ServerTryPurchase_Implementation(AActor* Buyer)
{
	if (HasAuthority())
	{
		TryPurchase(Buyer);
	}
}

bool AUWPurchasePad::TryPurchase(AActor* Buyer)
{
	if (!HasAuthority() || bPurchased || !Buyer)
	{
		return false;
	}

	if (!IsAvailableFor(Buyer))
	{
		return false;
	}

	UGameInstance* GameInst = nullptr;
	if (APawn* Pawn = Cast<APawn>(Buyer))
	{
		if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			GameInst = PC->GetGameInstance();
		}
	}
	if (!GameInst)
	{
		GameInst = GetGameInstance();
	}
	if (!GameInst)
	{
		return false;
	}

	UUWEconomySubsystem* Economy = GameInst->GetSubsystem<UUWEconomySubsystem>();
	if (!Economy)
	{
		return false;
	}

	if (Economy->GetCurrencyBalance(CurrencyID) < Cost)
	{
		return false;
	}

	if (!Economy->RemoveCurrency(CurrencyID, Cost, EUWTransactionType::Purchase))
	{
		return false;
	}

	bPurchased = true;
	OnRep_Purchased();

	// Fire delegate + signal.
	OnPurchased.Broadcast(this, Buyer);

	FUWSignalPayload Payload;
	Payload.bBoolValue = true;
	Payload.Value = static_cast<float>(Cost);
	Payload.RelatedActor = Buyer;
	Payload.Location = GetActorLocation();
	SendSignal(TEXT("OnPurchased"), Payload);

	return true;
}

void AUWPurchasePad::OnRep_Purchased()
{
	ApplyPurchasedVisuals();
}

void AUWPurchasePad::ApplyPurchasedVisuals()
{
	if (PadDisplayMesh) { PadDisplayMesh->SetVisibility(!bPurchased); }
	if (PriceTextRender) { PriceTextRender->SetVisibility(!bPurchased); }
	if (OverlapSphere) { OverlapSphere->SetGenerateOverlapEvents(!bPurchased); }

	for (const TSoftObjectPtr<AActor>& SoftActor : SpawnOnPurchase)
	{
		AActor* Target = SoftActor.Get();
		if (!Target) { continue; }
		Target->SetActorHiddenInGame(!bPurchased);
		Target->SetActorEnableCollision(bPurchased);
		// Re-enable tick if previously disabled.
		Target->SetActorTickEnabled(bPurchased);
	}
}

void AUWPurchasePad::RefreshPriceText()
{
	if (!PriceTextRender) { return; }
	const FString Text = FString::Printf(TEXT("$%lld\n%s"), Cost, *CurrencyID.ToString());
	PriceTextRender->SetText(FText::FromString(Text));
}
