// Copyright NALWorlds Team. All Rights Reserved.

#include "UWFlowNodes.h"

DEFINE_LOG_CATEGORY(LogUWFlowNodes);

#define LOCTEXT_NAMESPACE "FUWFlowNodesModule"

void FUWFlowNodesModule::StartupModule()
{
	UE_LOG(LogUWFlowNodes, Log, TEXT("UWFlowNodes module started"));
}

void FUWFlowNodesModule::ShutdownModule()
{
	UE_LOG(LogUWFlowNodes, Log, TEXT("UWFlowNodes module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWFlowNodesModule, UWFlowNodes)
