#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Types/CGFCommonEnums.h"
#include "CGFInteractionTypes.generated.h"

// ---------------------------------------------------------------------------
// FInteractionOption — describes one way to interact with something
// ---------------------------------------------------------------------------

USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FInteractionOption
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTag InteractionType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bRequiresHold = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "bRequiresHold"))
	float HoldDuration = 0.0f;

	/**
	 * A hold that starts again each time it completes, for as long as the key stays down and the player keeps the point
	 * it was pressed on as the target (pouring fuel a second at a time). The handler runs once per completed hold; any
	 * answer but Success ends it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "bRequiresHold"))
	bool bRepeatWhileHeld = false;

	/**
	 * The option is on the alternate interact key, not the first. A point offers a player at most one option per key:
	 * the first in its list on that key.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bAlternateKey = false;
};

// ---------------------------------------------------------------------------
// FInteractionContext — passed to interaction handlers
// ---------------------------------------------------------------------------

USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FInteractionContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	TWeakObjectPtr<AActor> Interactor;

	UPROPERTY(BlueprintReadOnly)
	TWeakObjectPtr<AActor> InteractableActor;

	UPROPERTY(BlueprintReadOnly)
	FGameplayTag InteractionType;

	UPROPERTY(BlueprintReadOnly)
	FVector InteractionLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly)
	float Distance = 0.0f;
};

// ---------------------------------------------------------------------------
// Delegates — Interaction
// ---------------------------------------------------------------------------

// The target of an interactor is an interaction point: one interactable component of an actor that may carry several
// (InteractionPlugin's UInteractableComponent, which this module cannot name; a receiver that needs it casts). The lost
// event carries null when the point was destroyed while it was the target.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInteractableFound, UActorComponent*, InteractionPoint);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInteractableLost, UActorComponent*, InteractionPoint);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInteractionStarted, const FInteractionContext&, Context);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInteractionCompleted, const FInteractionContext&, Context, EInteractionResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInteractionFailed, const FInteractionContext&, Context, EInteractionResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnChanneledInteractionProgress, float, Progress);
