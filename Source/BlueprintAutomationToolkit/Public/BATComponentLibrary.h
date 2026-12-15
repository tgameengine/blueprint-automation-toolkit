// Copyright 2026 AkaSoft. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BATComponentLibrary.generated.h"

class UBlueprint;

/** Resolved Blueprint attachment. An empty socket means attachment at the parent's origin. */
USTRUCT(BlueprintType)
struct BLUEPRINTAUTOMATIONTOOLKIT_API FBATComponentAttachmentResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "BAT")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "BAT")
	bool bChanged = false;

	UPROPERTY(BlueprintReadOnly, Category = "BAT")
	FString ParentName;

	UPROPERTY(BlueprintReadOnly, Category = "BAT")
	FString SocketName;

	UPROPERTY(BlueprintReadOnly, Category = "BAT")
	FString Error;
};

/** Local editor scripting for component templates in a Blueprint's Simple Construction Script. */
UCLASS()
class BLUEPRINTAUTOMATIONTOOLKIT_API UBATComponentLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Read a scene component's attachment without instantiating the actor. */
	UFUNCTION(BlueprintPure, Category = "BAT|Blueprint Components")
	static FBATComponentAttachmentResult GetAttachment(UBlueprint* Blueprint, FName ChildName);

	/** Attach a locally declared component to a scene component, socket or bone. Compile and save separately. */
	UFUNCTION(BlueprintCallable, Category = "BAT|Blueprint Components")
	static FBATComponentAttachmentResult SetAttachment(UBlueprint* Blueprint, FName ChildName, FName ParentName, FName SocketName = NAME_None);
};
