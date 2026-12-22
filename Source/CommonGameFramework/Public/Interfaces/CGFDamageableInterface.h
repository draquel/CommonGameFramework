#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "GameplayTagContainer.h"
#include "Types/CGFCombatTypes.h"
#include "CGFDamageableInterface.generated.h"

UINTERFACE(MinimalAPI, BlueprintType)
class UCGFDamageableInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implemented by anything that can be damaged and belongs to a faction.
 *
 * The usual implementer is a combat component on a pawn (same pattern as
 * IInteractable on UInteractableComponent); use UCGFCombatStatics::FindDamageable
 * to locate it from an actor. Applying plain damage is not part of the
 * contract — it lives with the implementer's attribute model. A strike is:
 * ReceiveStrike takes a hit that hurts, pushes and knocks down
 * (UCGFCombatStatics::StrikeActor finds the damageable and forwards it).
 * Beside that, this interface answers the questions every attacker needs
 * before and after a hit.
 *
 * The three questions have a generated default (empty faction, not dead, not
 * immune); implementers are expected to override all of them. ReceiveStrike's
 * default refuses (Rejected_ByTarget): an implementer that does nothing about
 * strikes keeps it.
 */
class COMMONGAMEFRAMEWORK_API ICGFDamageableInterface
{
	GENERATED_BODY()

public:
	/** Faction.* tag this damageable belongs to. Empty = not a combatant (never hostile). */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Combat")
	FGameplayTag GetFactionTag() const;

	/** True once the damageable has died. Dead targets reject further damage. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Combat")
	bool IsDead() const;

	/**
	 * Lets the target veto a specific hit (e.g. immune to Damage.Type.Fire).
	 * Default false = damage allowed. Checked after the dead and invulnerable checks and before the faction check, and
	 * possibly twice for one hit (a strike asks it among the checks that refuse the whole strike, then again when its
	 * damage is applied), so an override must answer from the context alone, with no side effects.
	 * @param Context The hit being evaluated.
	 * @return True to reject this hit with ECGFDamageResult::Rejected_ByTarget.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Combat")
	bool IsImmuneToDamage(const FCGFDamageContext& Context) const;

	/**
	 * Receives a strike: a hit that hurts, pushes and knocks down. The implementer runs its own hit checks, sends the
	 * hurt through its damage pipeline, pushes and puts down where it can. A strike is the server's: an implementer
	 * called without authority answers Rejected_NotAuthority and changes nothing (the default below answers
	 * Rejected_ByTarget whatever the authority).
	 * @param Strike The hurt, the push and whether (and for how long) the target goes down.
	 * @return What the strike came to. The default refuses: Rejected_ByTarget, nothing pushed, nothing put down.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Combat")
	FCGFStrikeResult ReceiveStrike(const FCGFStrike& Strike);

	/** The default answer: the strike is refused (Rejected_ByTarget), nothing is hurt, pushed or put down. */
	virtual FCGFStrikeResult ReceiveStrike_Implementation(const FCGFStrike& Strike)
	{
		FCGFStrikeResult Result;
		Result.Damage = ECGFDamageResult::Rejected_ByTarget;
		return Result;
	}
};
