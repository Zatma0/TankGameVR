#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TankSettingsSubsystem.generated.h"

// Saved player settings.
UCLASS()
class TANKGAMEVR_API UTankSettingsSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 Version = 1;

	UPROPERTY()
	bool bAimAssistEnabled = true;

	UPROPERTY()
	bool bLookAimEnabled = true;

	UPROPERTY()
	bool bHullLeanEnabled = true;

	UPROPERTY()
	float MasterVolume = 1.0f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAimAssistSettingChanged, bool, bEnabled);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTankSettingsChanged);

// Loads the settings at startup, saves on every change and notifies listeners.
UCLASS()
class TANKGAMEVR_API UTankSettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UTankSettingsSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintPure, Category = "Tank|Settings")
	bool IsAimAssistEnabled() const { return bAimAssistEnabled; }

	UFUNCTION(BlueprintCallable, Category = "Tank|Settings")
	void SetAimAssistEnabled(bool bEnabled);

	UFUNCTION(BlueprintCallable, Category = "Tank|Settings")
	void ToggleAimAssist() { SetAimAssistEnabled(!bAimAssistEnabled); }

	UPROPERTY(BlueprintAssignable, Category = "Tank|Settings")
	FOnAimAssistSettingChanged OnAimAssistChanged;

	/** Any of the settings changed. */
	UPROPERTY(BlueprintAssignable, Category = "Tank|Settings")
	FOnTankSettingsChanged OnSettingsChanged;

	/** The lock goes to the enemy the player looks at. Only matters with Aim Assist on. */
	UFUNCTION(BlueprintPure, Category = "Tank|Settings")
	bool IsLookAimEnabled() const { return bLookAimEnabled; }

	UFUNCTION(BlueprintCallable, Category = "Tank|Settings")
	void SetLookAimEnabled(bool bEnabled);

	/** Off: the hull stays level on hills (easier on the stomach in VR). */
	UFUNCTION(BlueprintPure, Category = "Tank|Settings")
	bool IsHullLeanEnabled() const { return bHullLeanEnabled; }

	UFUNCTION(BlueprintCallable, Category = "Tank|Settings")
	void SetHullLeanEnabled(bool bEnabled);

	/** 0 to 1. */
	UFUNCTION(BlueprintPure, Category = "Tank|Settings")
	float GetMasterVolume() const { return MasterVolume; }

	UFUNCTION(BlueprintCallable, Category = "Tank|Settings")
	void SetMasterVolume(float Volume);

		UFUNCTION(BlueprintCallable, Category = "Tank|Settings")
	void LoadSettings();

	UFUNCTION(BlueprintCallable, Category = "Tank|Settings")
	bool SaveSettings() const;

		void SetSaveSlotForTesting(const FString& InSlotName) { SlotName = InSlotName; }

	static const TCHAR* DefaultSlotName;

private:
	void Changed();
	void ApplyVolume() const;

	FString SlotName = DefaultSlotName;
	bool bAimAssistEnabled = true;
	bool bLookAimEnabled = true;
	bool bHullLeanEnabled = true;
	float MasterVolume = 1.0f;
};
