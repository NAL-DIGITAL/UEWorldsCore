// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentControlSubsystem.h"
#include "Agent/UWAgentTypes.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UObjectIterator.h"

// Forward-declare — no hard module dependency
class UUWQuestComponent;
class UUWQuest;

// ============================================================================
// Helpers
// ============================================================================

namespace AgentQuestHelpers
{

static APawn* GetPlayerPawn(UWorld* World)
{
	APlayerController* PC = World->GetFirstPlayerController();
	return PC ? PC->GetPawn() : nullptr;
}

static UActorComponent* FindQuestComponent(APawn* Pawn)
{
	if (!Pawn) return nullptr;

	static UClass* QuestClass = nullptr;
	if (!QuestClass)
	{
		QuestClass = FindObject<UClass>(nullptr, TEXT("/Script/UWProgression.UWQuestComponent"));
	}
	if (!QuestClass) return nullptr;

	return Pawn->FindComponentByClass(QuestClass);
}

static UObject* FindQuestByID(const FString& QuestID)
{
	static UClass* QuestClass = nullptr;
	if (!QuestClass)
	{
		QuestClass = FindObject<UClass>(nullptr, TEXT("/Script/UWProgression.UWQuest"));
	}
	if (!QuestClass) return nullptr;

	for (TObjectIterator<UObject> It; It; ++It)
	{
		if (It->IsA(QuestClass))
		{
			FName FoundID;
			if (FProperty* Prop = QuestClass->FindPropertyByName(TEXT("QuestID")))
			{
				Prop->GetValue_InContainer(*It, &FoundID);
				if (FoundID.ToString() == QuestID)
				{
					return *It;
				}
			}
		}
	}
	return nullptr;
}

static FString JsonToString(const TSharedRef<FJsonObject>& Json)
{
	FString Output;
	auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Output);
	FJsonSerializer::Serialize(Json, Writer);
	return Output;
}

static const TCHAR* QuestStateToString(uint8 State)
{
	static const TCHAR* Names[] = {
		TEXT("NotStarted"), TEXT("Active"), TEXT("Completed"), TEXT("Failed"), TEXT("Abandoned")
	};
	return (State < UE_ARRAY_COUNT(Names)) ? Names[State] : TEXT("Unknown");
}

static const TCHAR* ObjectiveTypeToString(uint8 Type)
{
	static const TCHAR* Names[] = {
		TEXT("Collect"), TEXT("Kill"), TEXT("Talk"), TEXT("Location"),
		TEXT("Interact"), TEXT("Escort"), TEXT("Survive"), TEXT("Custom")
	};
	return (Type < UE_ARRAY_COUNT(Names)) ? Names[Type] : TEXT("Unknown");
}

} // namespace AgentQuestHelpers

// ============================================================================
// UUWAgentControlSubsystem::RegisterQuestCommands
// ============================================================================

void UUWAgentControlSubsystem::RegisterQuestCommands()
{
	using namespace AgentQuestHelpers;

	// ---- quest.start ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("quest.start");
		Schema.Category = TEXT("quest");
		Schema.Description = TEXT("Accept and start a quest by quest ID");
		Schema.Params.Add({TEXT("quest_id"), TEXT("string"), TEXT("Quest asset ID"), true, TEXT("")});

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APawn* Pawn = GetPlayerPawn(World);
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn found"));
			}

			UActorComponent* QuestComp = FindQuestComponent(Pawn);
			if (!QuestComp)
			{
				return FUWAgentResult::Fail(TEXT("Player has no quest component"));
			}

			FString QuestID = Params.Get(TEXT("quest_id"));
			if (QuestID.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("quest_id is required"));
			}

			UObject* QuestObj = FindQuestByID(QuestID);
			if (!QuestObj)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Quest '%s' not found"), *QuestID));
			}

			// Call AcceptQuest(UUWQuest*) -> bool
			UFunction* AcceptFunc = QuestComp->GetClass()->FindFunctionByName(TEXT("AcceptQuest"));
			if (!AcceptFunc)
			{
				return FUWAgentResult::Fail(TEXT("AcceptQuest function not found"));
			}

			struct FAcceptParams
			{
				UObject* Quest;
				bool ReturnValue;
			};
			FAcceptParams CallParams;
			CallParams.Quest = QuestObj;
			CallParams.ReturnValue = false;

			QuestComp->ProcessEvent(AcceptFunc, &CallParams);

			if (CallParams.ReturnValue)
			{
				return FUWAgentResult::Ok(FString::Printf(TEXT("Quest '%s' started"), *QuestID));
			}
			return FUWAgentResult::Fail(FString::Printf(TEXT("Failed to start quest '%s' (requirements not met, already active, or at max)"), *QuestID));
		});
	}

	// ---- quest.complete ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("quest.complete");
		Schema.Category = TEXT("quest");
		Schema.Description = TEXT("Force-complete a quest (grants rewards)");
		Schema.Params.Add({TEXT("quest_id"), TEXT("string"), TEXT("Quest asset ID"), true, TEXT("")});

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APawn* Pawn = GetPlayerPawn(World);
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn found"));
			}

			UActorComponent* QuestComp = FindQuestComponent(Pawn);
			if (!QuestComp)
			{
				return FUWAgentResult::Fail(TEXT("Player has no quest component"));
			}

			FString QuestID = Params.Get(TEXT("quest_id"));
			if (QuestID.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("quest_id is required"));
			}

			UObject* QuestObj = FindQuestByID(QuestID);
			if (!QuestObj)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Quest '%s' not found"), *QuestID));
			}

			// Call CompleteQuest(UUWQuest*) -> bool
			UFunction* CompleteFunc = QuestComp->GetClass()->FindFunctionByName(TEXT("CompleteQuest"));
			if (!CompleteFunc)
			{
				return FUWAgentResult::Fail(TEXT("CompleteQuest function not found"));
			}

			struct FCompleteParams
			{
				UObject* Quest;
				bool ReturnValue;
			};
			FCompleteParams CallParams;
			CallParams.Quest = QuestObj;
			CallParams.ReturnValue = false;

			QuestComp->ProcessEvent(CompleteFunc, &CallParams);

			if (CallParams.ReturnValue)
			{
				return FUWAgentResult::Ok(FString::Printf(TEXT("Quest '%s' completed"), *QuestID));
			}
			return FUWAgentResult::Fail(FString::Printf(TEXT("Failed to complete quest '%s' (not active)"), *QuestID));
		});
	}

	// ---- quest.fail ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("quest.fail");
		Schema.Category = TEXT("quest");
		Schema.Description = TEXT("Force-fail an active quest");
		Schema.Params.Add({TEXT("quest_id"), TEXT("string"), TEXT("Quest asset ID"), true, TEXT("")});

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APawn* Pawn = GetPlayerPawn(World);
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn found"));
			}

			UActorComponent* QuestComp = FindQuestComponent(Pawn);
			if (!QuestComp)
			{
				return FUWAgentResult::Fail(TEXT("Player has no quest component"));
			}

			FString QuestID = Params.Get(TEXT("quest_id"));
			if (QuestID.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("quest_id is required"));
			}

			UObject* QuestObj = FindQuestByID(QuestID);
			if (!QuestObj)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Quest '%s' not found"), *QuestID));
			}

			// Call FailQuest(UUWQuest*) -> bool
			UFunction* FailFunc = QuestComp->GetClass()->FindFunctionByName(TEXT("FailQuest"));
			if (!FailFunc)
			{
				return FUWAgentResult::Fail(TEXT("FailQuest function not found"));
			}

			struct FFailParams
			{
				UObject* Quest;
				bool ReturnValue;
			};
			FFailParams CallParams;
			CallParams.Quest = QuestObj;
			CallParams.ReturnValue = false;

			QuestComp->ProcessEvent(FailFunc, &CallParams);

			if (CallParams.ReturnValue)
			{
				return FUWAgentResult::Ok(FString::Printf(TEXT("Quest '%s' failed"), *QuestID));
			}
			return FUWAgentResult::Fail(FString::Printf(TEXT("Failed to fail quest '%s' (not active)"), *QuestID));
		});
	}

	// ---- quest.set_progress ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("quest.set_progress");
		Schema.Category = TEXT("quest");
		Schema.Description = TEXT("Set objective progress directly on an active quest");
		Schema.Params.Add({TEXT("quest_id"), TEXT("string"), TEXT("Quest asset ID"), true, TEXT("")});
		Schema.Params.Add({TEXT("objective_id"), TEXT("string"), TEXT("Objective ID within quest"), true, TEXT("")});
		Schema.Params.Add({TEXT("progress"), TEXT("int"), TEXT("New progress count"), true, TEXT("")});

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APawn* Pawn = GetPlayerPawn(World);
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn found"));
			}

			UActorComponent* QuestComp = FindQuestComponent(Pawn);
			if (!QuestComp)
			{
				return FUWAgentResult::Fail(TEXT("Player has no quest component"));
			}

			FString QuestID = Params.Get(TEXT("quest_id"));
			FString ObjectiveID = Params.Get(TEXT("objective_id"));
			if (QuestID.IsEmpty() || ObjectiveID.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("quest_id and objective_id are required"));
			}

			if (!Params.Has(TEXT("progress")))
			{
				return FUWAgentResult::Fail(TEXT("progress is required"));
			}
			int32 Progress = Params.GetInt(TEXT("progress"));

			UObject* QuestObj = FindQuestByID(QuestID);
			if (!QuestObj)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Quest '%s' not found"), *QuestID));
			}

			// Call SetObjectiveProgress(UUWQuest*, FName, int32)
			UFunction* SetProgFunc = QuestComp->GetClass()->FindFunctionByName(TEXT("SetObjectiveProgress"));
			if (!SetProgFunc)
			{
				return FUWAgentResult::Fail(TEXT("SetObjectiveProgress function not found"));
			}

			struct FSetProgParams
			{
				UObject* Quest;
				FName ObjectiveID;
				int32 NewCount;
			};
			FSetProgParams CallParams;
			CallParams.Quest = QuestObj;
			CallParams.ObjectiveID = FName(*ObjectiveID);
			CallParams.NewCount = Progress;

			QuestComp->ProcessEvent(SetProgFunc, &CallParams);

			return FUWAgentResult::Ok(FString::Printf(
				TEXT("Set objective '%s' on quest '%s' to progress %d"), *ObjectiveID, *QuestID, Progress));
		});
	}

	// ---- quest.get_active ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("quest.get_active");
		Schema.Category = TEXT("quest");
		Schema.Description = TEXT("List all active quests with objective progress as JSON");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APawn* Pawn = GetPlayerPawn(World);
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn found"));
			}

			UActorComponent* QuestComp = FindQuestComponent(Pawn);
			if (!QuestComp)
			{
				return FUWAgentResult::Fail(TEXT("Player has no quest component"));
			}

			// Access ActiveQuests array via reflection
			FArrayProperty* ActiveProp = CastField<FArrayProperty>(QuestComp->GetClass()->FindPropertyByName(TEXT("ActiveQuests")));
			if (!ActiveProp)
			{
				return FUWAgentResult::Fail(TEXT("ActiveQuests property not found on quest component"));
			}

			FScriptArrayHelper ArrayHelper(ActiveProp, ActiveProp->ContainerPtrToValuePtr<void>(QuestComp));
			FStructProperty* InnerStruct = CastField<FStructProperty>(ActiveProp->Inner);
			if (!InnerStruct)
			{
				return FUWAgentResult::Fail(TEXT("Could not resolve quest instance struct"));
			}

			UScriptStruct* InstanceStruct = InnerStruct->Struct;
			TArray<TSharedPtr<FJsonValue>> QuestsArray;

			for (int32 i = 0; i < ArrayHelper.Num(); i++)
			{
				const uint8* InstanceData = ArrayHelper.GetRawPtr(i);
				auto QJson = MakeShared<FJsonObject>();

				// Read Quest pointer
				FObjectProperty* QuestProp = CastField<FObjectProperty>(InstanceStruct->FindPropertyByName(TEXT("Quest")));
				UObject* QuestObj = QuestProp ? QuestProp->GetObjectPropertyValue(QuestProp->ContainerPtrToValuePtr<void>(InstanceData)) : nullptr;

				if (QuestObj)
				{
					// Read QuestID
					if (FProperty* IDProp = QuestObj->GetClass()->FindPropertyByName(TEXT("QuestID")))
					{
						FName QuestID;
						IDProp->GetValue_InContainer(QuestObj, &QuestID);
						QJson->SetStringField(TEXT("questId"), QuestID.ToString());
					}

					// Read DisplayName
					if (FProperty* NameProp = QuestObj->GetClass()->FindPropertyByName(TEXT("DisplayName")))
					{
						FText DisplayName;
						NameProp->GetValue_InContainer(QuestObj, &DisplayName);
						QJson->SetStringField(TEXT("displayName"), DisplayName.ToString());
					}

					// Read Description
					if (FProperty* DescProp = QuestObj->GetClass()->FindPropertyByName(TEXT("Description")))
					{
						FText Desc;
						DescProp->GetValue_InContainer(QuestObj, &Desc);
						QJson->SetStringField(TEXT("description"), Desc.ToString());
					}

					// Read Category
					if (FProperty* CatProp = QuestObj->GetClass()->FindPropertyByName(TEXT("Category")))
					{
						uint8 CatVal = 0;
						CatProp->GetValue_InContainer(QuestObj, &CatVal);
						static const TCHAR* CatNames[] = {
							TEXT("Main"), TEXT("Side"), TEXT("Daily"), TEXT("Weekly"), TEXT("Event"), TEXT("Hidden")
						};
						QJson->SetStringField(TEXT("category"),
							(CatVal < UE_ARRAY_COUNT(CatNames)) ? CatNames[CatVal] : TEXT("Unknown"));
					}

					// Read Difficulty
					if (FProperty* DiffProp = QuestObj->GetClass()->FindPropertyByName(TEXT("Difficulty")))
					{
						int32 Diff = 1;
						DiffProp->GetValue_InContainer(QuestObj, &Diff);
						QJson->SetNumberField(TEXT("difficulty"), Diff);
					}
				}
				else
				{
					QJson->SetStringField(TEXT("questId"), TEXT("Unknown"));
				}

				// Read State
				if (FProperty* StateProp = InstanceStruct->FindPropertyByName(TEXT("State")))
				{
					uint8 StateVal = 0;
					StateProp->GetValue_InContainer(InstanceData, &StateVal);
					QJson->SetStringField(TEXT("state"), QuestStateToString(StateVal));
				}

				// Read TimeRemaining
				if (FFloatProperty* TimeProp = CastField<FFloatProperty>(InstanceStruct->FindPropertyByName(TEXT("TimeRemaining"))))
				{
					float TimeRemaining = TimeProp->GetPropertyValue(TimeProp->ContainerPtrToValuePtr<void>(InstanceData));
					if (TimeRemaining > 0.0f)
					{
						QJson->SetNumberField(TEXT("timeRemaining"), TimeRemaining);
					}
				}

				// Read CurrentStage
				if (FIntProperty* StageProp = CastField<FIntProperty>(InstanceStruct->FindPropertyByName(TEXT("CurrentStage"))))
				{
					int32 Stage = StageProp->GetPropertyValue(StageProp->ContainerPtrToValuePtr<void>(InstanceData));
					QJson->SetNumberField(TEXT("currentStage"), Stage);
				}

				// Read Objectives array
				FArrayProperty* ObjArrayProp = CastField<FArrayProperty>(InstanceStruct->FindPropertyByName(TEXT("Objectives")));
				if (ObjArrayProp)
				{
					FScriptArrayHelper ObjHelper(ObjArrayProp, ObjArrayProp->ContainerPtrToValuePtr<void>(InstanceData));
					FStructProperty* ObjInner = CastField<FStructProperty>(ObjArrayProp->Inner);
					TArray<TSharedPtr<FJsonValue>> ObjArray;

					if (ObjInner)
					{
						UScriptStruct* ObjStruct = ObjInner->Struct;
						for (int32 j = 0; j < ObjHelper.Num(); j++)
						{
							const uint8* ObjData = ObjHelper.GetRawPtr(j);
							auto ObjJson = MakeShared<FJsonObject>();

							// ObjectiveID
							if (FProperty* ObjIDProp = ObjStruct->FindPropertyByName(TEXT("ObjectiveID")))
							{
								FName ObjID;
								ObjIDProp->GetValue_InContainer(ObjData, &ObjID);
								ObjJson->SetStringField(TEXT("objectiveId"), ObjID.ToString());
							}

							// CurrentCount
							if (FIntProperty* CountProp = CastField<FIntProperty>(ObjStruct->FindPropertyByName(TEXT("CurrentCount"))))
							{
								ObjJson->SetNumberField(TEXT("currentCount"),
									CountProp->GetPropertyValue(CountProp->ContainerPtrToValuePtr<void>(ObjData)));
							}

							// bCompleted
							if (FBoolProperty* CompProp = CastField<FBoolProperty>(ObjStruct->FindPropertyByName(TEXT("bCompleted"))))
							{
								ObjJson->SetBoolField(TEXT("completed"),
									CompProp->GetPropertyValue(CompProp->ContainerPtrToValuePtr<void>(ObjData)));
							}

							// bFailed
							if (FBoolProperty* FailProp = CastField<FBoolProperty>(ObjStruct->FindPropertyByName(TEXT("bFailed"))))
							{
								ObjJson->SetBoolField(TEXT("failed"),
									FailProp->GetPropertyValue(FailProp->ContainerPtrToValuePtr<void>(ObjData)));
							}

							// bDiscovered
							if (FBoolProperty* DiscProp = CastField<FBoolProperty>(ObjStruct->FindPropertyByName(TEXT("bDiscovered"))))
							{
								ObjJson->SetBoolField(TEXT("discovered"),
									DiscProp->GetPropertyValue(DiscProp->ContainerPtrToValuePtr<void>(ObjData)));
							}

							// TimeRemaining
							if (FFloatProperty* ObjTimeProp = CastField<FFloatProperty>(ObjStruct->FindPropertyByName(TEXT("TimeRemaining"))))
							{
								float ObjTime = ObjTimeProp->GetPropertyValue(ObjTimeProp->ContainerPtrToValuePtr<void>(ObjData));
								if (ObjTime > 0.0f)
								{
									ObjJson->SetNumberField(TEXT("timeRemaining"), ObjTime);
								}
							}

							ObjArray.Add(MakeShared<FJsonValueObject>(ObjJson));
						}
					}

					QJson->SetArrayField(TEXT("objectives"), ObjArray);
				}

				QuestsArray.Add(MakeShared<FJsonValueObject>(QJson));
			}

			// Also include completed/failed counts
			auto RootJson = MakeShared<FJsonObject>();
			RootJson->SetArrayField(TEXT("activeQuests"), QuestsArray);
			RootJson->SetNumberField(TEXT("activeCount"), QuestsArray.Num());

			// Read completed quest IDs
			FArrayProperty* CompletedProp = CastField<FArrayProperty>(QuestComp->GetClass()->FindPropertyByName(TEXT("CompletedQuestIDs")));
			if (CompletedProp)
			{
				FScriptArrayHelper CompHelper(CompletedProp, CompletedProp->ContainerPtrToValuePtr<void>(QuestComp));
				RootJson->SetNumberField(TEXT("completedCount"), CompHelper.Num());
			}

			// Read failed quest IDs
			FArrayProperty* FailedProp = CastField<FArrayProperty>(QuestComp->GetClass()->FindPropertyByName(TEXT("FailedQuestIDs")));
			if (FailedProp)
			{
				FScriptArrayHelper FailHelper(FailedProp, FailedProp->ContainerPtrToValuePtr<void>(QuestComp));
				RootJson->SetNumberField(TEXT("failedCount"), FailHelper.Num());
			}

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("%d active quests"), QuestsArray.Num()),
				JsonToString(RootJson));
		});
	}
}
