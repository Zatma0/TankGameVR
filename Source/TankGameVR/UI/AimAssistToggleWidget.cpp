#include "UI/AimAssistToggleWidget.h"
#include "Settings/TankSettingsSubsystem.h"

void UAimAssistToggleWidget::Toggle()
{
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this))
	{
		Settings->ToggleAimAssist();
	}
}

FText UAimAssistToggleWidget::GetLabel() const
{
	const UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this);
	const bool bEnabled = !Settings || Settings->IsAimAssistEnabled();
	return FText::FromString(bEnabled ? TEXT("Aim Assist: On") : TEXT("Aim Assist: Off"));
}
