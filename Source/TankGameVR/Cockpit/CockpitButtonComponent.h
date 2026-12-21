#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "InputCoreTypes.h"
#include "CockpitButtonComponent.generated.h"

class UHapticFeedbackEffect_Base;
class USoundBase;

/** What a cockpit button does when a finger presses it. */
UENUM(BlueprintType)
enum class ECockpitButtonAction : uint8
{
	None,
	LoadAP,
	LoadHE,
	ToggleAimAssist,
	Radio,
	Smoke,
	ToggleView,
	CockpitLight,
	Fire
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCockpitButtonPressed, ECockpitButtonAction, Action);

/**
 * A button mesh in the cockpit. It sinks in while it is pressed.
 * - Panel buttons (Action set): a fingertip touching the top presses it once and the tank does the action.
 *   A hand that is holding a lever or a round does not count, so driving does not press the panel by accident.
 * - Stick buttons (MirrorKeys set): they follow the controller button under the same finger, e.g. the
 *   trigger. Only the key state is read, the input itself is left to whoever uses it.
 */
UCLASS(ClassGroup = (TankGame), meta = (BlueprintSpawnableComponent))
class TANKGAMEVR_API UCockpitButtonComponent : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
	UCockpitButtonComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button")
	ECockpitButtonAction Action = ECockpitButtonAction::None;

	/** Controller keys that hold this button down (visual only). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button")
	TArray<FKey> MirrorKeys;

	/** How far it sinks, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button", meta = (ClampMin = "0.0"))
	float Travel = 0.5f;

	/** Direction it sinks in, in its own space. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button")
	FVector PressAxis = FVector(0.0f, 0.0f, -1.0f);

	/** Fingertip must come this close to the face of the button, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button", meta = (ClampMin = "0.5"))
	float PressRadius = 3.5f;

	/** Fingertip in front of the controller, cm (same as the smoke switch). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button")
	float FingerOffset = 7.0f;

	/** Face of the button above its pivot, against PressAxis, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button")
	float FaceOffset = 1.0f;

	/** Seconds before the same button can be pressed again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button", meta = (ClampMin = "0.0"))
	float RepeatDelay = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button|Feedback")
	TSoftObjectPtr<USoundBase> ClickSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button|Feedback")
	TSoftObjectPtr<UHapticFeedbackEffect_Base> ClickHaptic;

	/** After the tank did the action. */
	UPROPERTY(BlueprintAssignable, Category = "Button")
	FCockpitButtonPressed OnPressed;

	/** Does the action and clicks, as a finger press does. */
	UFUNCTION(BlueprintCallable, Category = "Button")
	void Press();

	/** 0 up, 1 fully in. */
	UFUNCTION(BlueprintPure, Category = "Button")
	float GetPressAmount() const { return PressAmount; }

	UFUNCTION(BlueprintPure, Category = "Button")
	bool IsDown() const { return bDown; }

	/** Where a fingertip has to be. */
	UFUNCTION(BlueprintPure, Category = "Button")
	FVector GetFaceLocation() const;

	/** Fingertip to test instead of the rider's controllers (tests). */
	void SetFingerOverride(USceneComponent* Finger) { FingerOverride = Finger; }

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	bool IsFingerOnFace() const;
	bool IsMirrorKeyDown() const;

	TWeakObjectPtr<USceneComponent> FingerOverride;
	FVector RestLocation = FVector::ZeroVector;
	float PressAmount = 0.0f;
	float LastPressTime = -100.0f;
	bool bDown = false;
	bool bFingerWasOn = false;
};
