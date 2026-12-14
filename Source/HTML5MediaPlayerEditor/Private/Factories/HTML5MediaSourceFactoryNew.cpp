// Copyright Epic Games, Inc. All Rights Reserved.

#include "HTML5MediaSourceFactoryNew.h"
#include "AssetTypeCategories.h"

UHTML5MediaSourceFactoryNew::UHTML5MediaSourceFactoryNew(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SupportedClass = UHTML5MediaSource::StaticClass();
	bCreateNew = true;
	bEditAfterNew = true;
}

UObject* UHTML5MediaSourceFactoryNew::FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	return NewObject<UHTML5MediaSource>(InParent, InClass, InName, Flags);
}

uint32 UHTML5MediaSourceFactoryNew::GetMenuCategories() const
{
	return EAssetTypeCategories::Media;
}

bool UHTML5MediaSourceFactoryNew::ShouldShowInNewMenu() const
{
	return true;
}
FText UHTML5MediaSourceFactoryNew::GetDisplayName() const
{
	return NSLOCTEXT("HTML5MediaSourceFactory", "FactoryDisplayName", "HTML5 Media Source");
}

FText UHTML5MediaSourceFactoryNew::GetToolTip() const
{
	return NSLOCTEXT("HTML5MediaSourceFactory", "FactoryToolTip", "Creates an HTML5 Media Source asset for playing media files in HTML5 builds.");
}