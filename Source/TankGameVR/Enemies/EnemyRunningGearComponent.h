#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EnemyRunningGearComponent.generated.h"

class UStaticMeshComponent;

/**
 * Turns the wheels and runs the tracks with how the vehicle really moves, each side at its own speed in a turn.
 * Meshes are picked by component tag: "Wheel" rolls around its Y axis, "Track" gets the belt position in custom
 * primitive data 0 (M_EnemyVehicle moves the links with it).
 */
UCLASS(ClassGroup = (Enemies), meta = (BlueprintSpawnableComponent))
class TANKGAMEVR_API UEnemyRunningGearComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEnemyRunningGearComponent();

	/** Length of one track link. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Running Gear", meta = (ClampMin = "1.0", Units = "Centimeters"))
	float LinkPitch = 15.0f;

	/** Distance the ground passed under this mesh since the start, in cm (forward is positive). 0 for other meshes. */
	UFUNCTION(BlueprintPure, Category = "Running Gear")
	float GetTravel(const UStaticMeshComponent* Mesh) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	struct FMovingPart
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		FQuat Rest = FQuat::Identity;
		float SideOffset = 0.0f;
		float Radius = 0.0f;
		float Travel = 0.0f;
		bool bTrack = false;
	};

	TArray<FMovingPart> Parts;
	FVector LastLocation = FVector::ZeroVector;
	float LastYaw = 0.0f;
};
