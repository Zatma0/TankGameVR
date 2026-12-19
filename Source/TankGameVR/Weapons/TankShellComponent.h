#pragma once

#include "CoreMinimal.h"
#include "Cockpit/CockpitGrabbableComponent.h"
#include "Combat/TankDamageTypes.h"
#include "TankShellComponent.generated.h"

class USoundBase;

/**
 * One round in the ready rack. Pivot = middle of the round, +X = nose. After it is fired a new one comes up from the
 * ammo hoist in the floor and slides into the same rack slot.
 */
UCLASS(ClassGroup = (Weapons), meta = (BlueprintSpawnableComponent))
class TANKGAMEVR_API UTankShellComponent : public UCockpitGrabbableComponent
{
	GENERATED_BODY()

public:
	UTankShellComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shell")
	ETankRoundType RoundType = ETankRoundType::AP;

	/** Pivot to nose tip. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shell", meta = (ClampMin = "1.0", Units = "Centimeters"))
	float NoseOffset = 25.0f;

	/** Time until the rack slot is full again. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shell", meta = (ClampMin = "0.0", Units = "Seconds"))
	float RefillDelay = 4.0f;

	/** The last part of RefillDelay: the new round on its way up. 0 = it just appears. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shell|Hoist", meta = (ClampMin = "0.0", Units = "Seconds"))
	float HoistTime = 1.6f;

	/** Where the hoist shaft is, next to the rack slot (the rounds go up behind the others). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shell|Hoist")
	FVector HoistOffset = FVector(0.0, -18.0, 0.0);

	/** Height the rounds start from, in the same space as the rack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shell|Hoist")
	float HoistBottom = 12.0f;

	/** The round dropping into its slot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shell|Hoist")
	TSoftObjectPtr<USoundBase> SlotSound;

	UFUNCTION(BlueprintPure, Category = "Shell")
	FVector GetNoseLocation() const;

	/** Ready in the rack (or being carried), not fired. */
	UFUNCTION(BlueprintPure, Category = "Shell")
	bool IsAvailable() const { return GetState() != ECockpitGrabState::Away; }

	/** A new round is coming up, not ready to take yet. */
	UFUNCTION(BlueprintPure, Category = "Shell")
	bool IsOnHoist() const { return bOnHoist; }

	/** Fired: hide and start the refill timer. */
	UFUNCTION(BlueprintCallable, Category = "Shell")
	void Consume();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void MoveOnHoist(float Alpha);

	bool bOnHoist = false;
	float RefillRemaining = -1.0f;
};
