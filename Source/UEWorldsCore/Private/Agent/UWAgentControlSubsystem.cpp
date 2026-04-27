// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentControlSubsystem.h"
#include "Engine/World.h"

void UUWAgentControlSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	RegisterPlayerCommands();
	RegisterCombatCommands();
	RegisterMatchCommands();
	RegisterInventoryCommands();
	RegisterQuestCommands();
	RegisterEnvironmentCommands();
	RegisterContextCommands();
	RegisterCompositeCommands();
	RegisterNPCCommands();
	RegisterTestingCommands();

	UE_LOG(LogTemp, Log, TEXT("[UWAgentControl] Initialized with %d commands"), Commands.Num());
}

void UUWAgentControlSubsystem::RegisterCommand(const FUWAgentCommandSchema& Schema, FCommandHandler Handler)
{
	if (Schema.Name.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("[UWAgentControl] Attempted to register command with empty name"));
		return;
	}

	if (Commands.Contains(Schema.Name))
	{
		UE_LOG(LogTemp, Warning, TEXT("[UWAgentControl] Overwriting existing command: %s"), *Schema.Name);
	}

	FRegisteredCommand Reg;
	Reg.Schema = Schema;
	Reg.Handler = MoveTemp(Handler);
	Commands.Add(Schema.Name, MoveTemp(Reg));
}

FUWAgentResult UUWAgentControlSubsystem::ExecuteCommand(const FString& CommandName, const FUWAgentParams& Params)
{
	const FRegisteredCommand* Cmd = Commands.Find(CommandName);
	if (!Cmd)
	{
		return FUWAgentResult::Fail(FString::Printf(TEXT("Unknown command: %s"), *CommandName));
	}

	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		return FUWAgentResult::Fail(TEXT("No world"));
	}

	return Cmd->Handler(World, Params);
}

TArray<FUWAgentCommandSchema> UUWAgentControlSubsystem::GetAvailableCommands() const
{
	TArray<FUWAgentCommandSchema> Result;
	Result.Reserve(Commands.Num());
	for (const auto& Pair : Commands)
	{
		Result.Add(Pair.Value.Schema);
	}
	return Result;
}

TArray<FUWAgentCommandSchema> UUWAgentControlSubsystem::GetCommandsByCategory(const FString& Category) const
{
	TArray<FUWAgentCommandSchema> Result;
	for (const auto& Pair : Commands)
	{
		if (Pair.Value.Schema.Category == Category)
		{
			Result.Add(Pair.Value.Schema);
		}
	}
	return Result;
}
