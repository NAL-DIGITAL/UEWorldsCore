// Copyright NALWorlds Team. All Rights Reserved.

#include "BTPP/UWBTNodeFactory.h"
#include "BTPP/UWBTNode.h"
#include "BTPP/UWBTComposites.h"
#include "BTPP/UWBTDecorators.h"
#include "BTPP/UWBTActions.h"
#include "UWAI.h"

UUWBTNodeFactory* UUWBTNodeFactory::Singleton = nullptr;

UUWBTNodeFactory* UUWBTNodeFactory::Get()
{
	if (!Singleton)
	{
		Singleton = NewObject<UUWBTNodeFactory>(GetTransientPackage(), UUWBTNodeFactory::StaticClass());
		Singleton->AddToRoot();
	}
	Singleton->EnsureBuiltInsRegistered();
	return Singleton;
}

void UUWBTNodeFactory::EnsureBuiltInsRegistered()
{
	if (bBuiltInsRegistered) return;
	bBuiltInsRegistered = true;

	// Composites
	Registry.Add(TEXT("Sequence"),         UUWBTSequence::StaticClass());
	Registry.Add(TEXT("Fallback"),         UUWBTFallback::StaticClass());
	Registry.Add(TEXT("Selector"),         UUWBTFallback::StaticClass());        // alias
	Registry.Add(TEXT("Parallel"),         UUWBTParallel::StaticClass());
	Registry.Add(TEXT("ReactiveSequence"), UUWBTReactiveSequence::StaticClass());

	// Decorators
	Registry.Add(TEXT("Inverter"),    UUWBTInverter::StaticClass());
	Registry.Add(TEXT("Not"),         UUWBTInverter::StaticClass());             // alias
	Registry.Add(TEXT("Repeater"),    UUWBTRepeater::StaticClass());
	Registry.Add(TEXT("Timeout"),     UUWBTTimeoutDecorator::StaticClass());
	Registry.Add(TEXT("Cooldown"),    UUWBTCooldownDecorator::StaticClass());
	Registry.Add(TEXT("BBCondition"), UUWBTBlackboardConditionDecorator::StaticClass());

	// Actions
	Registry.Add(TEXT("MoveTo"),   UUWBTMoveToAction::StaticClass());
	Registry.Add(TEXT("PlayAnim"), UUWBTPlayAnimAction::StaticClass());
	Registry.Add(TEXT("SetBB"),    UUWBTSetBlackboardValueAction::StaticClass());
	Registry.Add(TEXT("Wait"),     UUWBTWaitAction::StaticClass());
	Registry.Add(TEXT("Log"),      UUWBTLogAction::StaticClass());
}

void UUWBTNodeFactory::RegisterNodeClass(FName ClassKey, TSubclassOf<UUWBTNode> NodeClass)
{
	if (ClassKey.IsNone() || !NodeClass)
	{
		UE_LOG(LogUWAI, Warning, TEXT("BTPP Factory: skipping invalid registration."));
		return;
	}
	Registry.Add(ClassKey, NodeClass);
}

TSubclassOf<UUWBTNode> UUWBTNodeFactory::FindClass(FName ClassKey) const
{
	if (const TSubclassOf<UUWBTNode>* Found = Registry.Find(ClassKey))
	{
		return *Found;
	}
	return nullptr;
}

UUWBTNode* UUWBTNodeFactory::CreateNode(const FUWBTNodeConfig& Config, UObject* Outer)
{
	EnsureBuiltInsRegistered();

	const TSubclassOf<UUWBTNode> Class = FindClass(Config.NodeClass);
	if (!Class)
	{
		UE_LOG(LogUWAI, Error,
			TEXT("BTPP Factory: unknown node class '%s' — node will not be created."),
			*Config.NodeClass.ToString());
		return nullptr;
	}

	UUWBTNode* Node = NewObject<UUWBTNode>(Outer ? Outer : GetTransientPackage(), Class);
	if (!Node)
	{
		return nullptr;
	}
	Node->SetConfig(Config);

	// Recursively build children — factory owns this so callers do not need to know
	// the registry layout.
	Node->Children.Reset(Config.Children.Num());
	for (const FUWBTNodeConfig& ChildConfig : Config.Children)
	{
		if (UUWBTNode* Child = CreateNode(ChildConfig, Outer))
		{
			Node->Children.Add(Child);
		}
	}

	return Node;
}

TArray<FName> UUWBTNodeFactory::GetRegisteredKeys() const
{
	TArray<FName> Out;
	Registry.GetKeys(Out);
	return Out;
}
