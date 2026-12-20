// Copyright Daniel Raquel. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "CGFSeatTypes.generated.h"

/**
 * Which seat an occupant sits in, as it replicates on the occupant: the actor that has the seat (a vehicle), the
 * seat's name on it, and the seat's role (CGFGameplayTags::State_Seated_Driver or State_Seated_Passenger).
 *
 * The role travels with the reference, so what a seat allows is known on a machine before the seat's actor has
 * arrived there. A reference with no name is no seat.
 */
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FCGFSeatRef
{
	GENERATED_BODY()

	/** The actor that has the seat; null on a machine it has not reached yet. */
	UPROPERTY(BlueprintReadOnly, Category = "Seat")
	TObjectPtr<AActor> SeatOwner = nullptr;

	/** The seat's name on its owner; None is no seat. */
	UPROPERTY(BlueprintReadOnly, Category = "Seat")
	FName SeatName;

	/** The seat's role: State.Seated.Driver or State.Seated.Passenger. */
	UPROPERTY(BlueprintReadOnly, Category = "Seat")
	FGameplayTag Role;

	/** @return True when this names a seat (whether or not its owner has arrived on this machine) */
	bool IsSet() const { return !SeatName.IsNone(); }

	bool operator==(const FCGFSeatRef& Other) const { return SeatOwner == Other.SeatOwner && SeatName == Other.SeatName && Role == Other.Role; }
	bool operator!=(const FCGFSeatRef& Other) const { return !(*this == Other); }
};
