#include "Settings/TankSettingsSubsystem.h"
#include "Audio/TankAudio.h"
#include "TankGameVR.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

const TCHAR* UTankSettingsSubsystem::DefaultSlotName = TEXT("TankPlayerSettings");

UTankSettingsSubsystem* UTankSettingsSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UTankSettingsSubsystem>() : nullptr;
}

void UTankSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UTankAudioSubsystem>();
	LoadSettings();
}

void UTankSettingsSubsystem::LoadSettings()
{
	const UTankSettingsSaveGame* Save = UGameplayStatics::DoesSaveGameExist(SlotName, 0)
		? Cast<UTankSettingsSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0))
		: nullptr;
	// No save yet: defaults.
	const UTankSettingsSaveGame* From = Save ? Save : GetDefault<UTankSettingsSaveGame>();
	bAimAssistEnabled = From->bAimAssistEnabled;
	bLookAimEnabled = From->bLookAimEnabled;
	bHullLeanEnabled = From->bHullLeanEnabled;
	MasterVolume = FMath::Clamp(From->MasterVolume, 0.0f, 1.0f);
	ApplyVolume();
}

bool UTankSettingsSubsystem::SaveSettings() const
{
	UTankSettingsSaveGame* Save = Cast<UTankSettingsSaveGame>(UGameplayStatics::CreateSaveGameObject(UTankSettingsSaveGame::StaticClass()));
	Save->bAimAssistEnabled = bAimAssistEnabled;
	Save->bLookAimEnabled = bLookAimEnabled;
	Save->bHullLeanEnabled = bHullLeanEnabled;
	Save->MasterVolume = MasterVolume;
	const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, SlotName, 0);
	if (!bSaved)
	{
		UE_LOG(LogTankGame, Warning, TEXT("Could not save tank settings to slot %s"), *SlotName);
	}
	return bSaved;
}

void UTankSettingsSubsystem::SetAimAssistEnabled(bool bEnabled)
{
	if (bAimAssistEnabled == bEnabled)
	{
		return;
	}
	bAimAssistEnabled = bEnabled;
	Changed();
	OnAimAssistChanged.Broadcast(bAimAssistEnabled);
}

void UTankSettingsSubsystem::SetLookAimEnabled(bool bEnabled)
{
	if (bLookAimEnabled != bEnabled)
	{
		bLookAimEnabled = bEnabled;
		Changed();
	}
}

void UTankSettingsSubsystem::SetHullLeanEnabled(bool bEnabled)
{
	if (bHullLeanEnabled != bEnabled)
	{
		bHullLeanEnabled = bEnabled;
		Changed();
	}
}

void UTankSettingsSubsystem::SetMasterVolume(float Volume)
{
	Volume = FMath::Clamp(Volume, 0.0f, 1.0f);
	if (!FMath::IsNearlyEqual(MasterVolume, Volume))
	{
		MasterVolume = Volume;
		ApplyVolume();
		Changed();
	}
}

void UTankSettingsSubsystem::Changed()
{
	SaveSettings();
	OnSettingsChanged.Broadcast();
}

void UTankSettingsSubsystem::ApplyVolume() const
{
	if (UTankAudioSubsystem* Audio = GetGameInstance()->GetSubsystem<UTankAudioSubsystem>())
	{
		Audio->Volume = MasterVolume;
	}
}
