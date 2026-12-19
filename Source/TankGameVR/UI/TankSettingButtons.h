#pragma once

#include "CoreMinimal.h"
#include "UI/TankMenuButtonWidget.h"
#include "TankSettingButtons.generated.h"

// "Look to Lock: On/Off": the lock follows the player's eyes.
UCLASS()
class TANKGAMEVR_API ULookAimToggleWidget : public UTankMenuButtonWidget
{
	GENERATED_BODY()

public:
	virtual void Toggle() override;
	virtual FText GetLabel() const override;
};

// "Hull Lean: On/Off": off keeps the tank level on hills.
UCLASS()
class TANKGAMEVR_API UHullLeanToggleWidget : public UTankMenuButtonWidget
{
	GENERATED_BODY()

public:
	virtual void Toggle() override;
	virtual FText GetLabel() const override;
};

// "Volume: 100%", goes down a quarter per click and starts over after 0.
UCLASS()
class TANKGAMEVR_API UVolumeButtonWidget : public UTankMenuButtonWidget
{
	GENERATED_BODY()

public:
	virtual void Toggle() override;
	virtual FText GetLabel() const override;
};
