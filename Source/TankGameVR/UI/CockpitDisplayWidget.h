#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CockpitDisplayWidget.generated.h"

class ATankVehicle;
class UBorder;
class UCanvasPanel;
class UImage;
class UTexture;
class UTankBreechComponent;
class UTankTargetingComponent;
class UTextBlock;

/** What one cockpit screen shows. */
UENUM(BlueprintType)
enum class ECockpitDisplayPage : uint8
{
	/** Everything on one screen. */
	Full,
	/** Crosshair, target markers, target line, gun state and warnings. */
	Sight,
	/** Hull, rack and smoke. */
	Status,
	/** Wave, enemies, score and warnings. */
	Arena,
	/** Gun state and rack, big. */
	Gun,
	/** The periscope: what the gun looks at, with a ring where it points. */
	Camera
};

/**
 * Cockpit sight: crosshair, target markers, Aim Assist state and target info.
 * Builds a default layout; a Blueprint subclass can supply its own Crosshair, StatusText and TargetText.
 */
UCLASS()
class TANKGAMEVR_API UCockpitDisplayWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Must match the Widget Component's Draw Size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Display")
	FVector2D DisplaySize = FVector2D(1024.0, 768.0);

	/** Horizontal FOV of the sight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Display", meta = (ClampMin = "10.0", ClampMax = "160.0"))
	float SightFieldOfView = 70.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Display", meta = (ClampMin = "0", ClampMax = "32"))
	int32 MaxTargetMarkers = 12;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Display|Colors")
	FLinearColor LockedColor = FLinearColor(1.0f, 0.15f, 0.1f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Display|Colors")
	FLinearColor SelectableColor = FLinearColor(1.0f, 0.85f, 0.2f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Display|Colors")
	FLinearColor InactiveColor = FLinearColor(0.45f, 0.5f, 0.45f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Display|Colors")
	FLinearColor ManualColor = FLinearColor(0.3f, 0.9f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Display|Colors")
	FLinearColor IdleColor = FLinearColor(0.85f, 0.95f, 0.85f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Display|Colors")
	FLinearColor ReadyColor = FLinearColor(0.3f, 1.0f, 0.35f);

	UFUNCTION(BlueprintCallable, Category = "Display")
	void SetTargeting(UTankTargetingComponent* InTargeting);

	UFUNCTION(BlueprintCallable, Category = "Display")
	void SetBreech(UTankBreechComponent* InBreech);

	/** Hull, ammo, smoke, fires and the arena lines. */
	UFUNCTION(BlueprintCallable, Category = "Display")
	void SetTank(ATankVehicle* InTank);

	UFUNCTION(BlueprintPure, Category = "Display")
	FString GetHullString() const { return LastHullLine; }

	UFUNCTION(BlueprintPure, Category = "Display")
	FString GetWarningString() const { return LastWarning; }

	UFUNCTION(BlueprintPure, Category = "Display")
	FString GetAmmoString() const { return LastAmmoLine; }

	UFUNCTION(BlueprintPure, Category = "Display")
	FString GetArenaString() const { return LastArenaLine; }

	UFUNCTION(BlueprintPure, Category = "Display")
	FString GetGunString() const { return LastGunLine; }

	/** 0..1 */
	UFUNCTION(BlueprintPure, Category = "Display")
	FVector2D GetCrosshairUV() const { return CrosshairUV; }

	UFUNCTION(BlueprintPure, Category = "Display")
	FString GetStatusString() const { return LastStatus; }

	UFUNCTION(BlueprintPure, Category = "Display")
	FString GetTargetString() const { return LastTargetLine; }

	UFUNCTION(BlueprintCallable, Category = "Display")
	void UpdateDisplay();

	/** Shows only part of the lines, laid out big for a small or far screen. Call after DisplaySize is set. */
	UFUNCTION(BlueprintCallable, Category = "Display")
	void SetPage(ECockpitDisplayPage InPage);

	UFUNCTION(BlueprintPure, Category = "Display")
	ECockpitDisplayPage GetPage() const { return Page; }

	/** The picture the Camera page shows (the tank's periscope). */
	UFUNCTION(BlueprintCallable, Category = "Display")
	void SetCameraFeed(UTexture* Feed);

	UFUNCTION(BlueprintPure, Category = "Display")
	UTexture* GetCameraFeed() const;

	virtual bool Initialize() override;

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(BlueprintReadOnly, Category = "Display", meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> Canvas;

	UPROPERTY(BlueprintReadOnly, Category = "Display", meta = (BindWidgetOptional))
	TObjectPtr<UBorder> Crosshair;

	UPROPERTY(BlueprintReadOnly, Category = "Display", meta = (BindWidgetOptional))
	TObjectPtr<UImage> CameraImage;

	UPROPERTY(BlueprintReadOnly, Category = "Display", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(BlueprintReadOnly, Category = "Display", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TargetText;

	UPROPERTY(BlueprintReadOnly, Category = "Display", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> GunText;

	UPROPERTY(BlueprintReadOnly, Category = "Display", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> HullText;

	UPROPERTY(BlueprintReadOnly, Category = "Display", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> AmmoText;

	UPROPERTY(BlueprintReadOnly, Category = "Display", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ArenaText;

	UPROPERTY(BlueprintReadOnly, Category = "Display", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> WarningText;

	/** Red frame that flashes on a hit. */
	UPROPERTY(BlueprintReadOnly, Category = "Display", meta = (BindWidgetOptional))
	TObjectPtr<UBorder> HitFrame;

private:
	void UpdateTankLines();
	void BuildDefaultLayout();
	UBorder* MakeRing(const FLinearColor& Color, float Thickness, bool bCircle);
	UTextBlock* MakeText(int32 Size);
	void PlaceCentered(UWidget* Widget, const FVector2D& UV, const FVector2D& Size) const;
	void PlaceLine(UTextBlock* Text, const FVector2D& UV, int32 FontSize) const;
	/** Sets a line and shrinks it if it would run off the screen's edges. */
	void SetLine(UTextBlock* Text, const FString& Line) const;
	void FitLine(UTextBlock* Text) const;
	bool ShowsSight() const { return Page == ECockpitDisplayPage::Full || Page == ECockpitDisplayPage::Sight; }
	void SetRingColor(UBorder* Ring, const FLinearColor& Color) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Markers;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Boresight;

	ECockpitDisplayPage Page = ECockpitDisplayPage::Full;

	void UpdateGunLine();

	TWeakObjectPtr<UTankTargetingComponent> Targeting;
	TWeakObjectPtr<UTankBreechComponent> Breech;
	TWeakObjectPtr<ATankVehicle> Tank;
	FString LastHullLine;
	FString LastWarning;
	FString LastAmmoLine;
	FString LastArenaLine;
	FVector2D CrosshairUV = FVector2D(0.5, 0.5);
	FString LastGunLine;
	FString LastStatus;
	FString LastTargetLine;
};
