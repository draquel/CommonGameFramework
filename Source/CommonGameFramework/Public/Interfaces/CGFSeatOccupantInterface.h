// Copyright Daniel Raquel. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CGFSeatOccupantInterface.generated.h"

UINTERFACE(MinimalAPI, BlueprintType)
class UCGFSeatOccupantInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implemented by an actor that can sit in a seat (a character). The seat's side is ICGFSeatInterface.
 *
 * The seat decides who sits and when they leave; the occupant does the sitting: it attaches itself at the seat's
 * place, stops moving on its own, and undoes both when told to leave.
 */
class COMMONGAMEFRAMEWORK_API ICGFSeatOccupantInterface
{
	GENERATED_BODY()

public:
	/**
	 * Authority: sit in a seat. Called by the seat, which has checked that it is free.
	 * @param Seat The seat (an object that implements ICGFSeatInterface)
	 * @return False when this actor cannot sit now (dead, already seated, no seat given); nothing has changed then
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	bool EnterSeat(UObject* Seat);

	/**
	 * Authority: leave the seat and stand. Called by the seat, which has freed itself.
	 * @param StandAt Where this actor's root stands, upright
	 * @return False when this actor is not seated
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	bool LeaveSeat(const FTransform& StandAt);

	/** @return The seat this actor sits in (an object that implements ICGFSeatInterface), or null */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	UObject* GetOccupiedSeat() const;

	/** @return True while this actor is seated */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	bool IsSeated() const;

	/**
	 * The room this actor needs to stand in: a seat looks for a free place of this size.
	 * @param OutRadius     The standing capsule's radius (cm)
	 * @param OutHalfHeight The standing capsule's half height (cm)
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Seat")
	void GetStandingSize(float& OutRadius, float& OutHalfHeight) const;
};
