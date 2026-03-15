// Copyright NALWorlds Team. All Rights Reserved.

#include "UWTaxonomy.h"

DEFINE_LOG_CATEGORY(LogUWTaxonomy);

#define LOCTEXT_NAMESPACE "FUWTaxonomyModule"

void FUWTaxonomyModule::StartupModule()
{
	UE_LOG(LogUWTaxonomy, Log, TEXT("UWTaxonomy module started"));
}

void FUWTaxonomyModule::ShutdownModule()
{
	UE_LOG(LogUWTaxonomy, Log, TEXT("UWTaxonomy module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWTaxonomyModule, UWTaxonomy)
