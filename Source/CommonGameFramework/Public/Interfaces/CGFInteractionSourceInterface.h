#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CGFInteractionSourceInterface.generated.h"

UINTERFACE(MinimalAPI, BlueprintType)
class UCGFInteractionSourceInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implemented by actors that perform interactions (players, AI).
 * Returns UActorComponent* — consumers in InteractionSystem cast to UInteractionComponent*.
 */
class COMMONGAMEFRAMEWORK_API ICGFInteractionSourceInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	UActorComponent* GetInteractionComponent() const;

	/**
	 * Whether this actor refuses to interact now, whatever the target (it is seated, say). The interaction request
	 * check asks it on the machine that asks and on the server; a refusal is EInteractionResult::NotAllowed. The
	 * question is put this way round because an interface's generated default answers false: an actor that says
	 * nothing refuses nothing.
	 * @return True when every interaction request of this actor is refused now
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	bool IsInteractionRefused() const;
};
