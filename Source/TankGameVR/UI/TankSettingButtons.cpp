#include "UI/TankSettingButtons.h"
#include "Settings/TankSettingsSubsystem.h"

void ULookAimToggleWidget::Toggle()
{
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this))
	{
		Settings->SetLookAimEnabled(!Settings->IsLookAimEnabled());
	}
}

FText ULookAimToggleWidget::GetLabel() const
{
	const UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this);
	return FText::FromString(!Settings || Settings->IsLookAimEnabled() ? TEXT("Look to Lock: On") : TEXT("Look to Lock: Off"));
}

void UHullLeanToggleWidget::Toggle()
{
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this))
	{
		Settings->SetHullLeanEnabled(!Settings->IsHullLeanEnabled());
	}
}

FText UHullLeanToggleWidget::GetLabel() const
{
	const UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this);
	return FText::FromString(!Settings || Settings->IsHullLeanEnabled() ? TEXT("Hull Lean: On") : TEXT("Hull Lean: Off"));
}

void UVolumeButtonWidget::Toggle()
{
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this))
	{
		const int32 Quarter = FMath::RoundToInt(Settings->GetMasterVolume() * 4.0f);
		Settings->SetMasterVolume((Quarter > 0 ? Quarter - 1 : 4) / 4.0f);
	}
}

FText UVolumeButtonWidget::GetLabel() const
{
	const UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this);
	const float Volume = Settings ? Settings->GetMasterVolume() : 1.0f;
	return FText::FromString(FString::Printf(TEXT("Volume: %d%%"), FMath::RoundToInt(Volume * 100.0f)));
}
