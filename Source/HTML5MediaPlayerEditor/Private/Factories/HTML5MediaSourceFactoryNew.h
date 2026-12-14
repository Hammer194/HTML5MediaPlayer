// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "HTML5MediaSource.h"
#include "Factories/Factory.h"
#include "HTML5MediaSourceFactoryNew.generated.h"

/**
 * Factory for UHTML5MediaSource assets
 */
UCLASS(hidecategories = Object)
class UHTML5MediaSourceFactoryNew : public UFactory
{
	GENERATED_UCLASS_BODY()

public:
	//~ UFactory Interface
	virtual UObject* FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn) override;
	virtual uint32 GetMenuCategories() const override;
	virtual bool ShouldShowInNewMenu() const override;
	virtual FText GetDisplayName() const override;
	virtual FText GetToolTip() const override;
};