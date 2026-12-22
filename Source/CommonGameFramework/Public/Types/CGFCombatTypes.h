#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "AttributeSet.h"
#include "CGFCombatTypes.generated.h"

// ---------------------------------------------------------------------------
// ECGFDamageResult — outcome of a damage application request
// ---------------------------------------------------------------------------

/**
 * Result of asking a damageable target to take damage. Every rejection has its
 * own value so callers (abilities, traps, debug commands) can log or react
 * without re-deriving the reason.
 */
UENUM(BlueprintType)
enum class ECGFDamageResult : uint8
{
	/** Damage was applied to the target's attribute pipeline. */
	Applied,
	/** No damageable object was found on the target actor. */
	Rejected_NoTarget,
	/** Called without network authority — damage is server-authoritative. */
	Rejected_NotAuthority,
	/** Target is already dead. */
	Rejected_Dead,
	/** Target currently carries State.Invulnerable. */
	Rejected_Invulnerable,
	/** Instigator and target are not hostile and the context did not ignore factions. */
	Rejected_Friendly,
	/** Target has no ability system component to apply the effect to. */
	Rejected_NoAbilitySystem,
	/** The target's ICGFDamageableInterface::IsImmuneToDamage vetoed this context. */
	Rejected_ByTarget,
	/** The target is knocked down and takes no strike until it is up (appended last: saved values keep their meaning). */
	Rejected_Down,
};

// ---------------------------------------------------------------------------
// FCGFDamageContext — everything a damage source knows about one hit
// ---------------------------------------------------------------------------

/**
 * Describes a single damage event from the source's point of view. Built by
 * the attacker (ability, trap, projectile, debug command) and handed to the
 * target's damageable implementation, which turns it into attribute changes.
 *
 * Carries no logic: the receiving plugin decides how BaseDamage, DamageType
 * and the actors involved map onto its attribute/mitigation model.
 */
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FCGFDamageContext
{
	GENERATED_BODY()

	/** Actor responsible for the hit (usually a pawn). Null for environmental hazards. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	TWeakObjectPtr<AActor> InstigatorActor;

	/** Actor that physically caused the hit (weapon, trap, projectile). May equal InstigatorActor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	TWeakObjectPtr<AActor> CauserActor;

	/** Damage.Type.* tag. Receivers treat an empty tag as Damage.Type.Physical. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat", meta = (Categories = "Damage.Type"))
	FGameplayTag DamageType;

	/** Damage before the receiver's own modifiers (attack power, defense, resistances). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float BaseDamage = 0.f;

	/** World-space impact point, if known. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FVector HitLocation = FVector::ZeroVector;

	/** World-space impact normal, if known. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FVector HitNormal = FVector::ZeroVector;

	/** InstanceId of the FItemInstance that produced this hit (equipped weapon, thrown item). Invalid if none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FGuid SourceItemInstanceId;

	/** When true the receiver skips the faction/hostility check (hazards hurt everyone). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	bool bIgnoreFaction = false;

	/** Free-form tags for later systems (e.g. Damage.Source.Trap, Damage.Critical). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FGameplayTagContainer ContextTags;

	/** True when BaseDamage is positive and finite. */
	bool HasDamage() const { return FMath::IsFinite(BaseDamage) && BaseDamage > 0.f; }
};

// ---------------------------------------------------------------------------
// FCGFStrike — a hit that hurts, pushes and knocks down
// ---------------------------------------------------------------------------

/**
 * A strike: a hit whose force throws the one struck (a vehicle at speed). Built by the source and handed to the
 * target's damageable through UCGFCombatStatics::StrikeActor, which answers with an FCGFStrikeResult.
 *
 * Carries no logic: the receiving plugin decides how the hurt goes through its damage pipeline, how the push moves
 * the target and what lying down means for it. A strike is the server's.
 */
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FCGFStrike
{
	GENERATED_BODY()

	/** The hurt, as for any hit. With no damage in it (FCGFDamageContext::HasDamage false) the strike only pushes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FCGFDamageContext Damage;

	/** The velocity the one struck leaves with, world space, cm/s. Zero: no push. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FVector PushVelocity = FVector::ZeroVector;

	/** True when the one struck goes down, where it can. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	bool bKnockDown = false;

	/** How long, in seconds, the one struck lies before it starts to get up. The receiver clamps it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float DownSeconds = 0.f;

	/**
	 * Whether the strike pushes at all.
	 * @return True when PushVelocity is finite and not nearly zero.
	 */
	bool HasPush() const { return !PushVelocity.ContainsNaN() && !PushVelocity.IsNearlyZero(); }
};

/**
 * What a strike came to on its target: the damage result of the checks and the hurt, and whether the target was
 * pushed and knocked down.
 */
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FCGFStrikeResult
{
	GENERATED_BODY()

	/** What the checks and the hurt came to. Rejected_NoTarget when nothing on the target is damageable. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	ECGFDamageResult Damage = ECGFDamageResult::Rejected_NoTarget;

	/** True when the target was pushed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	bool bPushed = false;

	/** True when the target was knocked down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	bool bKnockedDown = false;
};

// ---------------------------------------------------------------------------
// FCGFAttributeModifier — one additive change to one attribute
// ---------------------------------------------------------------------------

/**
 * Data-driven stat change: "+3 Defense", "+25 Health". Authored on item fragments
 * (equipment stats, consumable effects) and applied through
 * UCGFGameplayEffectStatics without any gameplay-effect asset.
 */
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FCGFAttributeModifier
{
	GENERATED_BODY()

	/** Attribute to change (picked from any registered attribute set). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FGameplayAttribute Attribute;

	/** Added to the attribute (negative values subtract). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float Magnitude = 0.f;

	bool IsValid() const { return Attribute.IsValid() && FMath::IsFinite(Magnitude); }
};
