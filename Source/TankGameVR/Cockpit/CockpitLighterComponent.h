#pragma once

#include "CoreMinimal.h"
#include "Cockpit/CockpitGrabbableComponent.h"
#include "CockpitLighterComponent.generated.h"

class UMaterialInterface;
class UPointLightComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Petrol lighter. Pick it up and it flicks open with a small flame on top; hold the flame to the cigarette's
 * ember end for a moment and the cigarette is lit. Put it down and it snaps shut.
 * Pivot = middle, +Z = the lid end.
 */
UCLASS(ClassGroup = (Cockpit), meta = (BlueprintSpawnableComponent))
class TANKGAMEVR_API UCockpitLighterComponent : public UCockpitGrabbableComponent
{
	GENERATED_BODY()

public:
	UCockpitLighterComponent();

	/** Pivot to the bottom of the flame, along +Z. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lighter", meta = (Units = "Centimeters"))
	float FlameHeight = 4.0f;

	/** Width and height of the flame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lighter", meta = (Units = "Centimeters"))
	FVector2D FlameSize = FVector2D(1.2, 3.2);

	/** The cigarette tip has to be this close to the flame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lighter", meta = (ClampMin = "0.5", Units = "Centimeters"))
	float LightDistance = 5.0f;

	/** Time the tip has to stay in the flame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lighter", meta = (ClampMin = "0.0", Units = "Seconds"))
	float LightTime = 0.4f;

	/** Candelas. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lighter")
	float GlowIntensity = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lighter")
	TObjectPtr<UStaticMesh> FlameMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lighter")
	TSoftObjectPtr<UMaterialInterface> FlameMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lighter")
	TSoftObjectPtr<USoundBase> FlickSound;

	UFUNCTION(BlueprintPure, Category = "Lighter")
	bool IsFlameOn() const { return bFlame; }

	/** Opens or shuts it without a hand (tests). */
	UFUNCTION(BlueprintCallable, Category = "Lighter")
	void SetFlame(bool bOn);

	UFUNCTION(BlueprintPure, Category = "Lighter")
	FVector GetFlameLocation() const;

	UFUNCTION(BlueprintPure, Category = "Lighter")
	int32 GetLitCount() const { return LitCount; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void HandleGrabbed() override;
	virtual void HandleReleased() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Flame;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Glow;

	float InFlame = 0.0f;
	float Flicker = 0.0f;
	int32 LitCount = 0;
	bool bFlame = false;
};
