#pragma once

#include "CoreMinimal.h"
#include "UI/TankMenuButtonWidget.h"
#include "AimAssistToggleWidget.generated.h"

// "Aim Assist: On/Off" button for the in-game menu.
UCLASS()
class TANKGAMEVR_API UAimAssistToggleWidget : public UTankMenuButtonWidget
{
	GENERATED_BODY()

public:
	virtual void Toggle() override;
	virtual FText GetLabel() const override;
};
