// Copyright Daniel Raquel. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
#include "CGFSeatInterface.generated.h"

class UAnimSequenceBase;
class USceneComponent;

UINTERFACE(MinimalAPI, BlueprintType)
class UCGFSeatInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implemented by a seat: a place on an actor (a vehicle) that one occupant sits in.
 *
 * The seat's side of sitting: where the occupant's body goes, what the seat makes of it (a driver or a passenger),
 * what it looks at, how fast it travels, and whether and where it may get out. The occupant's side is
 * ICGFSeatOccupantInterface. A character plugin knows seats only through this interface, and a vehicle plugin knows
 * occupants only through the other.
 */
class COMMONGAMEFRAMEWORK_API ICGFSeatInterface
{
	GENERATED_BODY()

public:
	/** @return The seat's name on its actor (unique there) */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	FName GetSeatName() const;

	/** @return The seat's role: State.Seated.Driver or State.Seated.Passenger */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	FGameplayTag GetSeatRole() const;

	/** @return The component the occupant's root is attached to (the seat's actor's root) */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	USceneComponent* GetSeatAttachParent() const;

	/** @return The place of the occupant's body root relative to GetSeatAttachParent() */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	FTransform GetSeatRelativeTransform() const;

	/** @return The pose the occupant holds in this seat, or null */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	UAnimSequenceBase* GetSeatPose() const;

	/** @return The actor the occupant's player looks through while seated (the vehicle and its camera), or null for the occupant's own view */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	AActor* GetSeatViewTarget() const;

	/** @return The seat's velocity in the world (cm/s): what the occupant travels at */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	FVector GetSeatVelocity() const;

	/**
	 * The occupant's look input while seated, on the occupant's own machine.
	 * @param Occupant The occupant looking
	 * @param Look     The look input (x to the right, y up), as the player's look action gives it
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	void AddSeatLook(AActor* Occupant, FVector2D Look);

	/**
	 * Whether the occupant may get out now. The same on every machine: a client asks before it sends its request,
	 * the server before it acts.
	 * @param Occupant  The occupant asking
	 * @param OutWhyNot The line shown to the player when the answer is no
	 * @return True when getting out is allowed
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	bool CanOccupantLeave(const AActor* Occupant, FText& OutWhyNot) const;

	/**
	 * Authority: take the occupant out of the seat. The seat frees itself, finds where the occupant stands and calls
	 * the occupant's ICGFSeatOccupantInterface::LeaveSeat with it.
	 * @param Occupant The occupant leaving
	 * @param bForced  True for a leave that no rule refuses (death, a lost controller, the seat's actor ending)
	 * @return False when the occupant is not in this seat, or the leave is refused
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	bool RequestOccupantLeave(AActor* Occupant, bool bForced);

	/**
	 * Where the occupant would stand if it got out now; nobody moves. The place a seated player is saved at.
	 * @param Occupant     The occupant
	 * @param OutTransform The standing place of the occupant's root, upright in the world's up there
	 * @return False when the occupant is not in this seat
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	bool GetOccupantStandTransform(const AActor* Occupant, FTransform& OutTransform) const;
};
