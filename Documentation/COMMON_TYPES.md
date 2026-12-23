# CommonGameFramework — Shared Types Reference

> State as of 2026-11-02 (code review CR5); the strike (`FCGFStrike`, `ReceiveStrike`, `StrikeActor`, four tags) as of
> 2026-12-22 (the vehicle plan's P5c).

## Overview

The reference for every type, interface, delegate and gameplay tag CommonGameFramework defines. The other framework
plugins and the game layer build on them, so a change here ripples across the suite: change conservatively. Headers are
under `Source/CommonGameFramework/Public/` (`Types/`, `Interfaces/`, `Tags/`, `Utilities/`, `Testing/`).

---

## Core Structs

### FItemInstance

`Types/CGFItemTypes.h`. The runtime representation of one item or one stack.

```cpp
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FItemInstance
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FGuid InstanceId;                    // Globally unique, server-generated

    UPROPERTY(BlueprintReadOnly)
    FPrimaryAssetId ItemDefinitionId;    // The UItemDefinition asset (ItemInventoryPlugin)

    UPROPERTY(BlueprintReadOnly)
    int32 StackCount = 1;                // >= 1 for valid instances

    UPROPERTY(BlueprintReadOnly, Instanced)
    TArray<TObjectPtr<UItemInstanceFragment>> InstanceFragments;  // Mutable per-instance data

    bool IsValid() const;                // a GUID, a definition id and StackCount >= 1
    bool operator==(const FItemInstance& Other) const;   // equal when InstanceId matches
    bool operator!=(const FItemInstance& Other) const;
    bool Identical(const FItemInstance* Other, uint32 PortFlags) const;  // id, definition, count, fragment objects
                                                                         // and the fragment revision
    bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess);

    template<typename T> const T* FindFragment() const;  // first instance fragment of type T, to read
    template<typename T> T* EditFragment();              // the same, to change in place: bumps the fragment revision

private:
    uint32 FragmentRevision = 0;         // a count of fragment edits; compared by Identical, never sent or saved
};
```

**Lifecycle rules:**
- Created only on the server, through `UItemDatabaseSubsystem::CreateItemInstance()` (ItemInventoryPlugin)
- Identified across the network by `InstanceId`, never by array index
- `StackCount = 0` means the instance should be removed; nothing may hold it after that
- Resolve `ItemDefinitionId` through `UItemDatabaseSubsystem`; never load the asset directly
- `InstanceFragments` are owned, instanced UObjects: the one place UObjects carry per-item data

**Serialization:**
- Network: custom `NetSerialize` (`TStructOpsTypeTraits`: `WithNetSerializer`, `WithIdentical`)
- Two comparisons: `operator==` is identity (the same `InstanceId`), what game code finds an instance by; `Identical`
  compares what `NetSerialize` sends (the id, the definition, `StackCount`, the fragment objects) and the fragment
  revision, and is what replication compares a property with its last sent state through, so a count changed in place
  reaches the clients (G135) and so do a fragment's contents changed in place (G136)
- The fragments are compared as objects, never read: replication's copy of the last sent state shares the live item's
  fragment objects (a copy of an item is shallow) without keeping them alive, so nothing could see their contents change.
  The revision is a plain number in the item, copied into that state by value: `EditFragment<T>()` bumps it, and
  `FindFragment<T>()` returns a const fragment, so a change in place goes through `EditFragment` or does not compile
- Change a fragment on the item where it is held: an inventory slot's own item, an equipment slot's. A copy of an item
  shares its fragment objects with the original, so a change through a copy lands on both and marks only the copy; write
  the copy back (`UInventoryComponent::TryReplaceItem` with its own id), or the change never replicates. A held item in
  a fast array also needs its slot marked dirty, which the owning component's operations do
- Storage: ItemInventoryPlugin's `FItemSerializationUtils` writes the JSON; each fragment writes its own data through
  `SerializeFragment`. The revision is neither sent nor saved: a client's copy gets new fragment objects at every
  receive, and a loaded item starts at 0

### UItemInstanceFragment (Base Class)

```cpp
UCLASS(Abstract, BlueprintType, EditInlineNew, DefaultToInstanced)
class COMMONGAMEFRAMEWORK_API UItemInstanceFragment : public UObject
{
    GENERATED_BODY()
public:
    virtual TSharedPtr<FJsonObject> SerializeFragment() const;           // persistence
    virtual void DeserializeFragment(const TSharedPtr<FJsonObject>& Data);

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Item|Fragment")
    FText GetFragmentDisplayText() const;                                 // UI text

    virtual bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess);
    virtual void OnAttachedToInstance(const FItemInstance& OwningInstance);
};
```

**Rules:**
- `EditInlineNew` + `DefaultToInstanced`, so they are edited inline on item definitions and created as instanced subobjects
- Subclasses declare their own `UPROPERTY` fields for mutable state and implement `SerializeFragment` /
  `DeserializeFragment` for persistence and `NetSerialize` for replication
- Those fields are `EditAnywhere` (a definition's defaults) and `BlueprintReadOnly`: a held item's fragment changes in C++
  through `FItemInstance::EditFragment`, which a Blueprint writing the field would bypass (G136)
- The base lives here (not in ItemInventoryPlugin) so that every plugin can carry `FItemInstance`; the subclasses
  (`UInstanceFragment_DurabilityState`, `UInstanceFragment_CustomDataMap`) live in ItemInventoryPlugin

### FInventorySlot and FInventorySlotArray

`Types/CGFItemTypes.h`. One inventory slot, and the `FFastArraySerializer` that replicates the slot array.

```cpp
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FInventorySlot : public FFastArraySerializerItem
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FItemInstance Item;

    UPROPERTY(BlueprintReadOnly)
    int32 SlotIndex = -1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTagContainer SlotTags;    // carried; no code reads it today

    UPROPERTY(BlueprintReadOnly)
    bool bIsOccupied = false;

    void PreReplicatedRemove(const FInventorySlotArray& ArraySerializer);
    void PostReplicatedAdd(const FInventorySlotArray& ArraySerializer);
    void PostReplicatedChange(const FInventorySlotArray& ArraySerializer);
};

USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FInventorySlotArray : public FFastArraySerializer
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<FInventorySlot> Items;

    UActorComponent* OwningComponent = nullptr;     // the UInventoryComponent (not nameable here)

    // Bound by the owning component so its delegates fire on clients
    TFunction<void(const FInventorySlot&)> OnSlotAddedCallback;
    TFunction<void(const FInventorySlot&)> OnSlotRemovedCallback;
    TFunction<void(const FInventorySlot&)> OnSlotChangedCallback;

    bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms);  // WithNetDeltaSerializer
};
```

**Rules:**
- `SlotIndex` is stable: it never changes after the component allocates its slots
- Removing an item sets `bIsOccupied = false` and clears `Item`; the slot stays in the array

### FInteractionOption

`Types/CGFInteractionTypes.h`.

```cpp
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FInteractionOption
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag InteractionType;      // Interaction.Type.Pickup, etc.

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FText DisplayText;                 // "Pick Up", "Open", "Search"

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 Priority = 0;                // Higher = shown first

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool bRequiresHold = false;        // True = channeled interaction

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "bRequiresHold"))
    float HoldDuration = 0.0f;         // Seconds to hold

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "bRequiresHold"))
    bool bRepeatWhileHeld = false;     // The hold starts again each time it completes, while the key stays down

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool bAlternateKey = false;        // On the alternate interact key, not the first
};
```

A point offers a player at most one option per interact key, the first in its list on that key. A repeating hold runs
its handler once per completed hold and ends on any answer but `Success` (pouring fuel a second at a time; the vehicle
plan's P4). The keys and the holds are InteractionPlugin's (`INTERACTION_SYSTEM.md`, "Two Keys, and Holds From a Key").

### FInteractionContext

```cpp
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FInteractionContext
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    TWeakObjectPtr<AActor> Interactor;           // Who is interacting

    UPROPERTY(BlueprintReadOnly)
    TWeakObjectPtr<AActor> InteractableActor;    // What is being interacted with

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag InteractionType;                // Which interaction

    UPROPERTY(BlueprintReadOnly)
    FVector InteractionLocation = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly)
    float Distance = 0.0f;                       // Between the two actors
};
```

### FEquipmentSlotDefinition

`Types/CGFEquipmentTypes.h`. Configuration of one equipment slot, set on `UEquipmentManagerComponent::AvailableSlots`.

```cpp
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FEquipmentSlotDefinition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag SlotTag;                        // Equipment.Slot.Head, etc.

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTagContainer AcceptedItemTags;      // The item needs any of these (empty = any)

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FText SlotDisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName AttachSocket;                          // Skeletal mesh socket for the visual

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FTransform AttachOffset = FTransform::Identity;  // The slot's skeleton correction for the visual

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag DrawSlotTag;                    // Set on a sheath: the hand its item is drawn into (MainHand)
};
```

A slot with a `DrawSlotTag` is a sheath (the equipment sheathing plan, D77): its item hangs at `AttachSocket` until it is
drawn into that hand, and its abilities and effects apply only while drawn (`EQUIPMENT_SYSTEM.md`, "Sheaths"). An item
whose `EquipmentSlotTag` names another hand of the owner is drawn into that one instead (a shield on the back, into the
off hand). A sheath is one place on the body and holds one item (the sheath loadout plan, D95): the back holds one of a
bow, a two-hander or a shield.

### FLootContext and FLootResult

`Types/CGFLootTypes.h`.

```cpp
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FLootContext
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 Level = 1;                   // Against an entry's MinLevel / MaxLevel

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTagContainer ContextTags; // Loot.Source.*, biome, difficulty

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 PartySize = 1;               // carried; the loot subsystem does not read it

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float LuckModifier = 1.0f;         // carried; the loot subsystem does not read it

    UPROPERTY(BlueprintReadOnly)
    FRandomStream RandomStream;        // Used when its initial seed is non-zero (deterministic rolls)
};

USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FLootResult
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    TArray<FItemInstance> Items;

    UPROPERTY(BlueprintReadOnly)
    bool bSuccess = false;
};
```

### FCGFDamageContext

`Types/CGFCombatTypes.h`. Built by whatever causes a hit (ability, trap, projectile, debug command) and handed to the
target's damageable. It carries no logic: the receiving plugin maps it onto its own attribute and mitigation model.

```cpp
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FCGFDamageContext
{
    GENERATED_BODY()

    TWeakObjectPtr<AActor> InstigatorActor;  // Responsible actor (pawn); null for hazards
    TWeakObjectPtr<AActor> CauserActor;      // Weapon / trap / projectile; may equal the instigator
    FGameplayTag DamageType;                 // Damage.Type.*; empty = Physical
    float BaseDamage = 0.f;                  // Before receiver-side modifiers
    FVector HitLocation, HitNormal;          // Impact, if known
    FGuid SourceItemInstanceId;              // The FItemInstance behind the hit, if any
    bool bIgnoreFaction = false;             // Hazards: skip the hostility check
    FGameplayTagContainer ContextTags;       // Free-form (Damage.Critical, ...)

    bool HasDamage() const;                  // BaseDamage > 0 and finite
};
```

### FCGFStrike and FCGFStrikeResult

`Types/CGFCombatTypes.h` (the vehicle plan's P5c, 2026-12-22). A strike is a hit that hurts, pushes and knocks down:
what a car does to a character it meets at speed, and what a later source (an explosion, a charging animal, a trap)
can do through the same call with no change to the receiver. Handed to `ICGFDamageableInterface::ReceiveStrike`,
usually through `UCGFCombatStatics::StrikeActor`.

```cpp
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FCGFStrike
{
    FCGFDamageContext Damage;                // The hurt, as for any hit; no damage in it: the strike only pushes
    FVector PushVelocity = FVector::ZeroVector;  // The velocity the one struck leaves with (world, cm/s); zero: no push
    bool bKnockDown = false;                 // The one struck goes down, where it can
    float DownSeconds = 0.f;                 // How long it lies before it gets up; the receiver clamps it

    bool HasPush() const;                    // PushVelocity finite and not nearly zero
};

USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FCGFStrikeResult
{
    ECGFDamageResult Damage = ECGFDamageResult::Rejected_NoTarget;  // What the checks and the hurt came to
    bool bPushed = false;
    bool bKnockedDown = false;
};
```

A result can say `Rejected_Friendly` with `bPushed` and `bKnockedDown` true: a receiver may refuse a friend the hurt
and still push it and put it down (VoxelCharacterPlugin's does). The receiver decides what a push that is too large
or seconds that are not a number become; the character caps a push at 30 m/s and clamps the seconds to 0.1 to 30
(`CHARACTER_SYSTEM.md`, "Struck, pushed and knocked down").

### FCGFAttributeModifier

`Types/CGFCombatTypes.h`. One additive attribute change ("+3 Defense"), authored on item fragments (equipment stats,
consumable effects) and applied by `UCGFGameplayEffectStatics` without a gameplay-effect asset.

```cpp
USTRUCT(BlueprintType)
struct COMMONGAMEFRAMEWORK_API FCGFAttributeModifier
{
    GENERATED_BODY()
    FGameplayAttribute Attribute;   // Picked from any registered attribute set
    float Magnitude = 0.f;          // Added (negative subtracts)
    bool IsValid() const;
};
```

---

## Enums

`Types/CGFCommonEnums.h` and, for damage, `Types/CGFCombatTypes.h`. Rarity is the `Item.Rarity.*` gameplay tag alone
(the `EItemRarity` enum was named by nothing and was deleted in CR1, FW-11).

### EInventoryOperationResult
```
Success, Pending, InvalidItem, InsufficientSpace, WeightExceeded, FilterRejected,
NotAuthorized, ItemNotFound, SlotOccupied, StackFull, InvalidSlot, Failed
```

### EInteractionResult
```
Success, Failed, NotAllowed, OutOfRange, Cancelled, InProgress
```

### EEquipmentResult
```
Success, Failed, InvalidItem, IncompatibleSlot, SlotOccupied,
NoInventorySpace (for unequip-to-inventory), NotAuthorized,
HandBlocked (an item in another hand blocks the slot: the off hand beside a pickaxe or a bow, no shield or torch, G175)
```

### ECGFDamageResult
```
Applied, Rejected_NoTarget, Rejected_NotAuthority, Rejected_Dead, Rejected_Invulnerable,
Rejected_Friendly, Rejected_NoAbilitySystem, Rejected_ByTarget, Rejected_Down
```
The outcome of a damage request; each rejection has its own value so callers can log or react without re-deriving it.
`Rejected_Down` (P5c, appended last so saved values keep their meaning) is a strike's: the target is knocked down and
takes no strike until it is up. Plain damage on a target that is down lands as usual.

---

## Interfaces

All eight are `UINTERFACE(MinimalAPI, BlueprintType)` with `BlueprintNativeEvent` functions (call them through
`Execute_*`). Who implements and calls each is in `ARCHITECTURE.md` §4.1.

### ICGFInteractableInterface

```cpp
bool CanInteract(AActor* Interactor, const FInteractionContext& Context) const;
TArray<FInteractionOption> GetInteractionOptions(AActor* Interactor) const;
EInteractionResult Interact(AActor* Interactor, FGameplayTag InteractionType);
```

Declared for interactables; nothing in the project implements it. InteractionPlugin's flow finds the target's
`UInteractableComponent` (which has the same three functions) with `FindComponentByClass`.

### ICGFInventoryInterface

```cpp
UActorComponent* GetInventoryComponent() const;             // the UInventoryComponent
TArray<UActorComponent*> GetInventoryComponents() const;    // actors with several inventories
```

Returns `UActorComponent*` because `UInventoryComponent` lives in ItemInventoryPlugin; callers cast. Implemented by the
player character (`AVCCharacterBase`).

### ICGFEquippableInterface

```cpp
FGameplayTag GetEquipmentSlot() const;
TArray<TSubclassOf<UGameplayAbility>> GetGrantedAbilities() const;
TArray<TSubclassOf<UGameplayEffect>> GetAppliedEffects() const;
```

Declared; nothing implements it. EquipmentPlugin reads `UItemFragment_Equipment` from the item definition instead.

### ICGFItemStorageInterface

Persistence abstraction. Implemented by `ULocalItemStorage` and `URemoteItemStorage` (ItemInventoryPlugin).

```cpp
bool SaveInventory(const FString& OwnerId, const TArray<FItemInstance>& Items);
TArray<FItemInstance> LoadInventory(const FString& OwnerId);
bool DeleteInventory(const FString& OwnerId);

// Opaque JSON documents next to the inventories (the world save, VoxelWorldSave)
bool SaveBlob(const FString& Key, const FString& Json);
bool LoadBlob(const FString& Key, FString& OutJson);
bool DeleteBlob(const FString& Key);
bool HasBlob(const FString& Key);

// Asynchronous (G93): return at once, report on the game thread through the callback
void SaveInventoryAsync(const FString& OwnerId, const TArray<FItemInstance>& Items, const FOnStorageComplete& Callback);
void LoadInventoryAsync(const FString& OwnerId, const FOnStorageLoadComplete& Callback);
void DeleteInventoryAsync(const FString& OwnerId, const FOnStorageComplete& Callback);
```

Generated defaults of the blob functions do nothing and return false. The asynchronous calls default to the synchronous
ones with the callback run at once, so a backend that answers at once implements only the synchronous calls; a backend
that waits on a network implements the asynchronous ones (`URemoteItemStorage`). The ordering rule every backend keeps:
for one `OwnerId`, operations land in the order requested, and of overlapping saves the last one requested is the one
that lands (a superseded save's callback reports the save that superseded it). A load's `bSuccess` false means the read
failed (keep what you have); true with no items means nothing is stored.

### ICGFInteractionSourceInterface

```cpp
UActorComponent* GetInteractionComponent() const;
bool IsInteractionRefused() const;           // true = every interaction request of this actor is refused now
```

Implemented by actors that perform interactions (VoxelCharacterPlugin's `AVCCharacterBase`). The interaction request
check asks `IsInteractionRefused` of the interaction component's owner on the machine that asks and on the server
(`INTERACTION_SYSTEM.md`, the fifth test); a refusal is `EInteractionResult::NotAllowed`. A seated character refuses.
The question is put this way round because an interface's generated default answers false: an actor that says
nothing refuses nothing.

### ICGFSeatInterface, ICGFSeatOccupantInterface and FCGFSeatRef

A seat and whoever sits in it, each knowing the other only through its interface: a vehicle plugin knows occupants
as `ICGFSeatOccupantInterface`, a character plugin knows seats as `ICGFSeatInterface`. The seat decides who sits and
when they leave; the occupant does the sitting.

```cpp
// ICGFSeatInterface: implemented by a seat (VehicleFramework's UVFSeatComponent)
FName GetSeatName() const;                        // unique on the seat's actor
FGameplayTag GetSeatRole() const;                 // State.Seated.Driver or State.Seated.Passenger
USceneComponent* GetSeatAttachParent() const;     // what the occupant's root is attached to
FTransform GetSeatRelativeTransform() const;      // the root's place relative to it
UAnimSequenceBase* GetSeatPose() const;           // the pose held in the seat, or null
AActor* GetSeatViewTarget() const;                // what the occupant's player looks through, or null for its own view
FVector GetSeatVelocity() const;                  // cm/s: what the occupant travels at
void AddSeatLook(AActor* Occupant, FVector2D Look);                        // the occupant's look input, on its own machine
bool CanOccupantLeave(const AActor* Occupant, FText& OutWhyNot) const;     // the same on every machine
bool RequestOccupantLeave(AActor* Occupant, bool bForced);                 // authority; forced = no rule refuses
bool GetOccupantStandTransform(const AActor* Occupant, FTransform& OutTransform) const;   // nobody moves

// ICGFSeatOccupantInterface: implemented by an actor that can sit (AVCCharacterBase)
bool EnterSeat(UObject* Seat);                    // authority; false = cannot sit now, nothing changed
bool LeaveSeat(const FTransform& StandAt);        // authority; called by the seat, which has freed itself
UObject* GetOccupiedSeat() const;
bool IsSeated() const;
void GetStandingSize(float& OutRadius, float& OutHalfHeight) const;        // the room it needs to stand in
```

`FCGFSeatRef` (`Types/CGFSeatTypes.h`) is which seat an occupant sits in, as it replicates on the occupant: the actor
that has the seat (`SeatOwner`, null on a machine it has not reached), the seat's name on it (`SeatName`; `IsSet()` is
a name that is not None) and the seat's role (`Role`). The role travels with the reference, so what a seat allows is
known on a machine before the seat's actor has arrived there.

The generated defaults answer false, null and zero: an actor that implements neither sits nowhere and seats nobody.

### ICGFDamageableInterface

Implemented by anything that can be damaged and belongs to a faction, usually a combat component on a pawn
(VoxelCharacterPlugin's `UVCCombatComponent`). Find it with `UCGFCombatStatics::FindDamageable`. Applying plain
damage is not part of the contract: it lives with the implementer's attribute model. A strike is (P5c).

```cpp
FGameplayTag GetFactionTag() const;                          // Faction.*; empty = not a combatant
bool IsDead() const;
bool IsImmuneToDamage(const FCGFDamageContext& Context) const;   // Per-hit veto; default false
FCGFStrikeResult ReceiveStrike(const FCGFStrike& Strike);        // A hit that hurts, pushes and knocks down
```

Generated defaults are empty faction, not dead, not immune. `ReceiveStrike`'s default refuses: `Rejected_ByTarget`,
nothing hurt, pushed or put down, so an implementer that does nothing about strikes (a dungeon container, a Blueprint
damageable) keeps it. An implementer runs its own hit checks, sends the hurt through its damage pipeline and pushes and
puts down where it can; a strike is the server's, and an implementer called without authority answers
`Rejected_NotAuthority` and changes nothing. `IsImmuneToDamage` is asked after the dead and invulnerable checks and
before the faction check, and may be asked twice for one strike (among the checks that refuse the whole strike, then
again when its damage is applied): an override answers from the context alone, with no side effects.

### ICGFLightBearerInterface

```cpp
float GetCarriedLightLevel() const;          // 0 = dark, about 1 = a torch; every machine
bool ConsumeCarriedLightFuel(float Seconds); // authority
```

Implemented by actors that can carry a light (the player character, through its equipment manager's
`UItemFragment_LightSource` item, whose durability is the fuel). Read by dungeon sconces that need a flame and by NPC AI.
Generated defaults are dark. `Item.Category.Light` marks light-source items.

### ICGFRestPointInterface

```cpp
bool Rest(AActor* User);                     // authority; false when refused
bool SleepUntilMorning(AActor* User);        // authority; false when refused
bool CanSleepNow() const;
FGameplayTag GetCraftingStationTag() const;  // a Crafting.Station.* tag; empty = no crafting
virtual FSimpleMulticastDelegate* GetSleepAvailabilityChangedEvent();   // C++ only, may be null
```

Implemented by VoxelWorldPOI's campsites. The character's campsite UI calls it through server RPCs; the rest point
decides what resting means. `Crafting.Station.Campfire` is the first station; recipes with no station craft by hand.

### ICGFWaterSurfaceInterface, FCGFWaterSurfaceSample and UCGFWaterSubsystem

```cpp
// Interfaces/CGFWaterSurfaceInterface.h: implemented by what knows the world's water
bool SampleWaterSurface(const FVector& Location, float ReachAbove, FCGFWaterSurfaceSample& OutSample) const;

// Types/CGFWaterTypes.h
struct FCGFWaterSurfaceSample
{
    bool bWater;            // water is there: the position is in it, or its surface lies within ReachAbove below it
    double Depth;           // the position's depth under the surface: positive in the water, negative above it
    FVector SurfacePoint;   // the point of the surface straight over (or under) the position, along Up
    FVector Up;             // the surface's up: world +Z on a flat world, the direction from the centre on a planet
};

// Subsystems/CGFWaterSubsystem.h: a world subsystem
void SetProvider(const TScriptInterface<ICGFWaterSurfaceInterface>& Provider);   // the game layer, once
void ClearProvider(const UObject* Provider);                                     // only if it is the registered one
bool HasProvider() const;
bool SampleWaterSurface(const FVector& Location, float ReachAbove, FCGFWaterSurfaceSample& OutSample) const;
void NotifyWaterChanged(const FBox& Bounds);                                     // the water's owner; invalid box = everywhere
FCGFOnWaterChanged OnWaterChanged;                                               // (const FBox& Bounds), BlueprintAssignable
```

The framework plugins know no world plugin, so a framework actor that rests at a water surface asks the subsystem, and
the game layer registers the answer: VoxelCharacterPlugin's `UVCWaterSurfaceBridge` (a world subsystem) answers from the
voxel world's water levels (`FVoxelWaterLevels::Sample` and the voxel's water flag: not rock, not a dry cave below the
level). `SampleWaterSurface` returns false when there is no provider or the provider knows no surface over the place;
`bWater` then says whether water is really there. The first caller is InteractionPlugin's `AWorldItem::SnapToGround`.

A sample is taken per position and never kept as the world's level: a world may have several bodies of water, and a
body's level may change. `OnWaterChanged` fires on `SetProvider`, `ClearProvider` and `NotifyWaterChanged`, on the
machine that called them; the item pool settles its items in the bounds again. Nothing polls. The same position gets
the same answer on every machine: water comes from the world, not from replication.

`UCGFTestWaterSurface` (`Testing/CGFTestWaterSurface.h`) is a provider for tests: a plane at a height or a sphere about
a centre, with boxes that hold no water.

---

## Gameplay Tags

Declared in `Tags/CGFGameplayTags.h` (`UE_DECLARE_GAMEPLAY_TAG_EXTERN`, namespace `CGFGameplayTags`) and defined in
`Private/Tags/CGFGameplayTags.cpp` (`UE_DEFINE_GAMEPLAY_TAG_COMMENT`).

### Item Tags
```
Item.Category.Weapon          — Weapons (swords, bows, staves)
Item.Category.Armor           — Armor pieces
Item.Category.Consumable      — Potions, food, scrolls
Item.Category.Material        — Crafting materials, resources
Item.Category.Quest           — Quest items
Item.Category.Misc            — Everything else
Item.Category.Light           — Carried light sources (torches)
Item.Category.Quiver          — Quivers, worn beside a bow (D97)

Item.Type.Bow                 — A bow: the item a quiver can share the back with (D97)

Item.Rarity.Common / Uncommon / Rare / Epic / Legendary

Item.Key.DungeonBoss          — Key identity: opens a dungeon boss-room door (keys are items with a Key fragment)
```

### Inventory Tags
```
Inventory.Type.Player / Container / NPC / Loot   — carried on UInventoryComponent::InventoryTypeTag; not read by code
```

### Equipment Tags
```
Equipment.Slot.Head
Equipment.Slot.Chest
Equipment.Slot.Legs
Equipment.Slot.Feet
Equipment.Slot.Hands
Equipment.Slot.MainHand
Equipment.Slot.OffHand
Equipment.Slot.Accessory1
Equipment.Slot.Accessory2
Equipment.Slot.Sheath.HipLeft     — a carried one-handed sword
Equipment.Slot.Sheath.Back        — one of a carried bow, two-hander or shield (D95)
Equipment.Slot.Sheath.Belt        — a carried tool, at the right hip
Equipment.Slot.Quiver             — where a quiver is worn: on the back, beside a bow only (D97)

An equipment fragment naming the parent Equipment.Slot.Accessory goes to the first empty child slot; a sheath tag works
the same way (an item's SheathSlotTag may name Equipment.Slot.Sheath).
```

### Interaction Tags
```
Interaction.Type.Pickup       — Pick up an item
Interaction.Type.Drop         — Drop an item
Interaction.Type.Use          — Use / activate (context-dependent)
Interaction.Type.Open         — Open a container, door, etc.
Interaction.Type.Equip        — Equip an item directly from the world
Interaction.Type.Inspect      — Examine without taking
Interaction.Type.Search       — Search a container for loot
Interaction.Type.Unlock       — Unlock a lock with a key
```

### Crafting Tags
```
Crafting.Station.Campfire     — The campsite's station; UCraftingRecipe::RequiredStationTag
```

### Loot Tags
```
Loot.Source.DungeonTreasure   — Roll context: a dungeon treasure-room chest
Loot.Source.DungeonContainer  — Roll context: a searchable dungeon crate / barrel
Loot.Source.DungeonBoss       — Roll context: a dungeon boss's death reward
Loot.Source.DungeonEnemy      — Roll context: a regular dungeon enemy's drop
Loot.Source.SurfaceNPC        — Roll context: surface wildlife (deer, wolves)
```

### Combat Tags
```
Faction.Player                — Player characters
Faction.Monster               — Hostile creatures and dungeon enemies
Faction.Neutral               — Never hostile to anyone
Faction.Object                — Breakable props: a valid target for anyone, never an attacker
Faction.Animal                — Wildlife: hunted by Player and Monster; animals never fight each other

Damage.Type.Physical          — Mitigated by defense
Damage.Type.Fire
Damage.Type.Poison
Damage.Type.Pure              — Unmitigated
Damage.Critical               — Context tag on a hit that rolled a critical
Damage.Blocked                — Context tag on a hit a guard took (reduced by the shield)
Damage.Source.Vehicle         — Context tag on a vehicle's strike
Damage.Trait.NoAttackPower    — Context tag: the hurt does not take the instigator's attack power; the target's defence still counts

State.Dead                    — Rejects damage and ability activation
State.Downed                  — Knocked out but recoverable
State.KnockedDown             — Knocked down by a strike: lying, then getting up; takes no strike until it is up
State.Invulnerable            — Takes no damage while held
State.Blocking                — Guarding: hits from the front within the shield's arc lose part of their damage
State.GuardBroken             — The guard broke; no block until it lifts
State.Seated                  — Sits in a seat; held with one of the two below while seated
State.Seated.Driver           — A seat's role: the occupant has the vehicle's wheel
State.Seated.Passenger        — A seat's role: the occupant rides

Event.Combat.Damaged          — Gameplay event sent to the target ASC after a hit
Event.Combat.Downed
Event.Combat.KnockedDown      — Sent to the target ASC when a strike knocks it down
Event.Combat.Died
Event.Objective.Completed     — Sent to the completing player's ASC when an objective is cleared

Objective.Kind.BossKill       — Objective kind: defeat the room's boss (dungeon objectives)

Ability.Attack.Melee          — Ability identity for TryActivateAbilitiesByTag
SetByCaller.Damage            — Magnitude key on damage effect specs
SetByCaller.Stat              — Root of SetByCaller.Stat.<AttributeName> keys on stat-modifier effects
```

### Extending Tags

Plugins and game code add child tags under any of these roots, for example:

```
Item.Category.Weapon.Melee.Sword    (game-specific)
Interaction.Type.Hack               (game-specific)
Equipment.Slot.Mount                (game-specific)
```

A new root namespace belongs in CommonGameFramework only when several plugins share the concept.

---

## Utility Functions

### UCGFStatics

`Utilities/CGFStatics.h`, a Blueprint function library.

```cpp
static bool IsItemInstanceValid(const FItemInstance& Instance);
static FString GetItemInstanceDebugString(const FItemInstance& Instance);
static bool ItemMatchesTagFilter(const FGameplayTagContainer& ItemTags,
    const FGameplayTagContainer& AllowedTags, const FGameplayTagContainer& DeniedTags);
static FGuid GenerateNewGuid();
static bool IsGuidValid(const FGuid& Guid);
```

### UCGFCombatStatics

`Utilities/CGFCombatStatics.h`. Helpers over the combat contracts; no state, no damage application of their own.

```cpp
// Actor itself first, then its components (C++ or Blueprint implementers)
static TScriptInterface<ICGFDamageableInterface> FindDamageable(AActor* Actor);
// Finds the damageable as FindDamageable does and hands it the strike; none: Rejected_NoTarget
static FCGFStrikeResult StrikeActor(AActor* Target, const FCGFStrike& Strike);
static FGameplayTag GetFactionTag(AActor* Actor);
static bool IsActorDead(AActor* Actor);

// The hostility rule, in one place so a relationship table can replace it
static bool AreHostileFactions(FGameplayTag FactionA, FGameplayTag FactionB);
static bool AreHostile(AActor* ActorA, AActor* ActorB);
```

Blueprint implementers leave the native interface pointer inside `TScriptInterface` null, so C++ callers go through
`ICGFDamageableInterface::Execute_*` on `GetObject()`.

### UCGFGameplayEffectStatics

`Utilities/CGFGameplayEffectStatics.h`. Applies `FCGFAttributeModifier` lists without effect assets. Server only; callers
check authority.

```cpp
// Build a modifier from an attribute set class + property name (scripts, data tools)
static FCGFAttributeModifier MakeAttributeModifier(TSubclassOf<UAttributeSet> AttributeSet, FName AttributeName,
    float Magnitude, bool& bOutValid);
static FGameplayTag MakeStatSetByCallerTag(const FGameplayAttribute& Attribute);   // SetByCaller.Stat.<Name>

// Instant: a transient instant effect (never kept as an active effect, so safe to replicate)
static bool ApplyInstantAttributeModifiers(UAbilitySystemComponent* ASC, const TArray<FCGFAttributeModifier>& Modifiers,
    UObject* SourceObject);

// Lasting: a source-defined class whose modifiers are SetByCaller keyed SetByCaller.Stat.<Name>;
// unrequested stats are set to 0. (A transient infinite effect would not replicate to the owning client.)
static FActiveGameplayEffectHandle ApplyStatModifierEffect(UAbilitySystemComponent* ASC,
    TSubclassOf<UGameplayEffect> EffectClass, const TArray<FCGFAttributeModifier>& Modifiers, UObject* SourceObject);
static TArray<FGameplayAttribute> GetStatEffectAttributes(TSubclassOf<UGameplayEffect> EffectClass);
```

### CGFTesting::FTestGameInstance

`Testing/CGFTestGameInstance.h`, compiled only with `WITH_AUTOMATION_TESTS`: a standalone game instance with a game world
for the framework plugins' automation tests, so game-instance subsystems (the item database) and world subsystems (loot
generation) exist. Play has not begun: a component's `BeginPlay` does not run.

---

## Delegate Signatures

Inventory, equipment and storage delegates are declared in `Types/CGFItemTypes.h`; interaction delegates in
`Types/CGFInteractionTypes.h`.

```cpp
// Inventory events
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInventoryItemAdded, const FItemInstance&, Item, int32, SlotIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInventoryItemRemoved, const FItemInstance&, Item, int32, SlotIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnInventoryItemMoved, const FItemInstance&, Item, int32, OldSlot, int32, NewSlot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInventoryItemUpdated, const FItemInstance&, Item, int32, SlotIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryChanged);

// Equipment events
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnItemEquipped, const FItemInstance&, Item, FGameplayTag, SlotTag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnItemUnequipped, const FItemInstance&, Item, FGameplayTag, SlotTag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnEquipmentChanged);

// Storage callbacks
DECLARE_DYNAMIC_DELEGATE_TwoParams(FOnStorageComplete, const FString&, OwnerId, bool, bSuccess);
DECLARE_DYNAMIC_DELEGATE_ThreeParams(FOnStorageLoadComplete, const FString&, OwnerId, bool, bSuccess, const TArray<FItemInstance>&, Items);

// Interaction events (CGFInteractionTypes.h)
// The two carry the interaction point (InteractionPlugin's UInteractableComponent, named here as a plain component:
// this plugin knows no InteractionPlugin type; a receiver that needs the interactable casts). An actor may carry
// several points. The lost event carries null when the point was destroyed.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInteractableFound, UActorComponent*, InteractionPoint);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInteractableLost, UActorComponent*, InteractionPoint);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInteractionStarted, const FInteractionContext&, Context);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInteractionCompleted, const FInteractionContext&, Context, EInteractionResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInteractionFailed, const FInteractionContext&, Context, EInteractionResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnChanneledInteractionProgress, float, Progress);
```
