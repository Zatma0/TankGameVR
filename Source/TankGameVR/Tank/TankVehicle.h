#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cockpit/CockpitButtonComponent.h"
#include "TankVehicle.generated.h"

class APawn;
class UBoxComponent;
class UCameraComponent;
class USpringArmComponent;
class UUserWidget;
class UCockpitCigaretteComponent;
class UCockpitExtinguisherComponent;
class UCockpitFireComponent;
class UCockpitSmokeLauncherComponent;
class UCockpitRadioComponent;
class UCockpitCableJoltComponent;
class UCockpitGrabbableComponent;
class UCableComponent;
class UTankDamageReactionComponent;
class UTankHealthComponent;
class UCockpitJoystickComponent;
class UInputAction;
class UTankBreechComponent;
class UTankCannonComponent;
class UTankShellComponent;
class UInputMappingContext;
class UTankMovementComponent;
class UTankSeatComponent;
class UTankTargetingComponent;
class UTankVisionConeComponent;
class UTankAudioComponent;
class UWidgetComponent;
class USceneCaptureComponent2D;
struct FInputActionValue;

/**
 * Player tank. Holds the gameplay components; the meshes live in BP_PlayerTank.
 * A held cockpit stick wins, otherwise the thumbstick/keyboard drives it. IMC_Tank is added on boarding.
 */
UCLASS(Blueprintable)
class TANKGAMEVR_API ATankVehicle : public AActor
{
	GENERATED_BODY()

public:
	ATankVehicle();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	TObjectPtr<UInputMappingContext> TankMappingContext;

	/** Axis2D: X = steer (right +), Y = throttle (forward +). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	TObjectPtr<UInputAction> DriveAction;

	/** Axis2D: X = aim/target switch (right +), Y = aim up/down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	TObjectPtr<UInputAction> AimAction;

	/** Button: switch between the cockpit view and the overview camera. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	TObjectPtr<UInputAction> ToggleViewAction;

	/** Button: fire the main gun (controller trigger). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	TObjectPtr<UInputAction> FireAction;

	/** Button: Aim Assist on/off (same saved setting as the VR menu button). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	TObjectPtr<UInputAction> ToggleAimAssistAction;

	/** Button: load a round without hands (keyboard/gamepad play). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	TObjectPtr<UInputAction> AutoLoadAction;

	/** Button: load an HE round without hands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	TObjectPtr<UInputAction> LoadHEAction;

	/** Button: fire the smoke grenades (the dashboard switch does the same in VR). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	TObjectPtr<UInputAction> SmokeAction;

	/** Button: hands-free extinguisher. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	TObjectPtr<UInputAction> ExtinguishAction;

	/** Button: listen to the radio without lifting the handset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	TObjectPtr<UInputAction> RadioAction;

	/** VR triggers per hand: a hand holding the extinguisher sprays, otherwise the trigger fires the gun. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	TObjectPtr<UInputAction> TriggerLeftAction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	TObjectPtr<UInputAction> TriggerRightAction;

	/** Above the template's IMC_Default (0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Input")
	int32 MappingPriority = 10;

	/** Blend time on a monitor; with a headset the switch is a cut. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|View", meta = (ClampMin = "0.0", Units = "Seconds"))
	float ViewBlendTime = 0.35f;

	/** Screen panel shown in the overview view. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|View")
	TSubclassOf<UUserWidget> OverviewHudClass;

	UFUNCTION(BlueprintCallable, Category = "Tank|View")
	void SetOverviewView(bool bEnable);

	UFUNCTION(BlueprintCallable, Category = "Tank|View")
	void ToggleOverviewView() { SetOverviewView(!bOverviewView); }

	UFUNCTION(BlueprintPure, Category = "Tank|View")
	bool IsOverviewViewActive() const { return bOverviewView; }

	UFUNCTION(BlueprintPure, Category = "Tank|View")
	UCameraComponent* GetOverviewCamera() const { return OverviewCamera; }

	UFUNCTION(BlueprintPure, Category = "Tank|View")
	UUserWidget* GetOverviewHud() const { return OverviewHud; }

	UFUNCTION(BlueprintPure, Category = "Tank")
	UTankMovementComponent* GetTankMovement() const { return TankMovement; }

	UFUNCTION(BlueprintPure, Category = "Tank")
	UTankTargetingComponent* GetTargeting() const { return Targeting; }

	UFUNCTION(BlueprintPure, Category = "Tank")
	UCockpitJoystickComponent* GetDriveStick() const { return DriveStick; }

	UFUNCTION(BlueprintPure, Category = "Tank")
	UCockpitJoystickComponent* GetAimStick() const { return AimStick; }

	UFUNCTION(BlueprintPure, Category = "Tank")
	UWidgetComponent* GetDisplay() const { return Display; }

	UFUNCTION(BlueprintPure, Category = "Tank|Weapons")
	UTankBreechComponent* GetBreech() const { return Breech; }

	UFUNCTION(BlueprintPure, Category = "Tank|Weapons")
	UTankCannonComponent* GetCannon() const { return Cannon; }

	UFUNCTION(BlueprintPure, Category = "Tank|Weapons")
	TArray<UTankShellComponent*> GetShells() const;

	UFUNCTION(BlueprintPure, Category = "Tank|Cockpit")
	UCockpitCigaretteComponent* GetCigarette() const { return Cigarette; }

	UFUNCTION(BlueprintPure, Category = "Tank|Cockpit")
	UCockpitExtinguisherComponent* GetExtinguisher() const { return Extinguisher; }

	UFUNCTION(BlueprintPure, Category = "Tank|Cockpit")
	UCockpitSmokeLauncherComponent* GetSmokeLauncher() const { return SmokeLauncher; }

	UFUNCTION(BlueprintPure, Category = "Tank|Cockpit")
	UCockpitRadioComponent* GetRadio() const { return Radio; }

	UFUNCTION(BlueprintPure, Category = "Tank|Cockpit")
	UCableComponent* GetRadioCable() const { return RadioCable; }

	UFUNCTION(BlueprintPure, Category = "Tank|Cockpit")
	TArray<UCockpitFireComponent*> GetFireSpots() const;

	UFUNCTION(BlueprintPure, Category = "Tank|Combat")
	UTankHealthComponent* GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Tank|Combat")
	UTankDamageReactionComponent* GetDamageReaction() const { return DamageReaction; }

	/** What the player can see right now; enemies are brought in outside of it. */
	UFUNCTION(BlueprintPure, Category = "Tank|Combat")
	UTankVisionConeComponent* GetVisionCone() const { return VisionCone; }

	UFUNCTION(BlueprintPure, Category = "Tank|Audio")
	UTankAudioComponent* GetSounds() const { return Sounds; }

	UFUNCTION(BlueprintPure, Category = "Tank|Combat")
	bool IsDestroyed() const;

	/** A VR trigger was pressed or released. */
	UFUNCTION(BlueprintCallable, Category = "Tank|Input")
	void HandleTrigger(bool bLeftHand, bool bPressed);

	UFUNCTION(BlueprintCallable, Category = "Tank|Weapons")
	bool Fire();

	/** Thumbstick/keyboard values (tests set them directly). */
	UFUNCTION(BlueprintCallable, Category = "Tank|Input")
	void SetFallbackInputs(FVector2D Drive, FVector2D Aim);

	/**
	 * The level's wave spawner (Ugurkan's BP_EnemySpawner). The tank tells it only two things: picking up the radio
	 * handset after its WaveOver starts the next wave (NextWaveEvent), and the tank being destroyed (PlayerDeathEvent).
	 * Everything else about the waves is up to the spawner.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Waves")
	TSoftClassPtr<AActor> WaveSpawnerClass;

	/** Spawner event that skips the rest between waves and starts the next one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Waves")
	FName NextWaveEvent = TEXT("StartNextWave");

	/** Spawner timer handle that runs from its WaveOver until the next wave starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Waves")
	FName NextWaveTimerVariable = TEXT("NextWaveDelayTimer");

	/** Spawner event for the tank being destroyed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Waves")
	FName PlayerDeathEvent = TEXT("PlayerDeath");

	/** Spawner event that ends its wave. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Waves")
	FName WaveOverEvent = TEXT("WaveOver");

	/** After a wave the next one waits until the radio is picked up. Off leaves the rest to the spawner's own timer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Waves")
	bool bNextWaveOnRadio = true;

	/** How long the crew patches up the hull after a wave. Starting the next wave earlier costs the rest of the repair. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Waves", meta = (ClampMin = "0.0", Units = "Seconds"))
	float RepairTime = 20.0f;

	/** Hull the crew patches up over RepairTime, on top of the slow repair that always runs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Waves", meta = (ClampMin = "0.0"))
	float RestRepair = 35.0f;

	/** After a wave the radio stays quiet this long (WAVE CLEAR on the display), then rings until it is picked up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Waves", meta = (ClampMin = "0.0", Units = "Seconds"))
	float RingDelay = 4.0f;

	/** The level's spawner, if it has one. */
	UFUNCTION(BlueprintPure, Category = "Tank|Waves")
	AActor* GetWaveSpawner() const;

	/** The spawner had its WaveOver and waits for the next wave. */
	UFUNCTION(BlueprintPure, Category = "Tank|Waves")
	bool IsWaitingForNextWave() const;

	/** The wave is over and the next one starts when the radio is picked up. */
	UFUNCTION(BlueprintPure, Category = "Tank|Waves")
	bool IsWaitingForRadio() const { return bResting; }

	/** Display line for the rest between waves, empty during a wave. */
	UFUNCTION(BlueprintPure, Category = "Tank|Waves")
	FString GetRestMessage() const;

	/** Seconds until the spawner starts the next wave by itself, -1 when it is not waiting or waits for the radio. */
	UFUNCTION(BlueprintPure, Category = "Tank|Waves")
	float GetSecondsToNextWave() const;

	/** What picking up the radio does between waves: the spawner's next wave starts now. False if it is not waiting. */
	UFUNCTION(BlueprintCallable, Category = "Tank|Waves")
	bool CallNextWave();

	/** A cockpit button was pressed: does what the same key does. */
	UFUNCTION(BlueprintCallable, Category = "Tank|Cockpit")
	void UseCockpitButton(ECockpitButtonAction Action);

	/** The lamp over the seat on or off. */
	UFUNCTION(BlueprintCallable, Category = "Tank|Cockpit")
	void ToggleCockpitLight();

	/** The VR menu (the template's BP_Menu) lies on the desk in front of the seat instead of floating at the hand. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Cockpit|Menu")
	bool bMenuOnDesk = true;

	/** Centre of the menu on the desk, actor space, tilted up to the seat's eyes. Right of the sight screen so it hides none of them. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Cockpit|Menu", meta = (EditCondition = "bMenuOnDesk"))
	FVector MenuDeskLocation = FVector(258.0, -36.0, 86.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Cockpit|Menu", meta = (EditCondition = "bMenuOnDesk", ClampMin = "10.0", Units = "Centimeters"))
	float MenuDeskWidth = 35.0f;

	/** Actors whose class name starts with this are taken as the menu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Cockpit|Menu", meta = (EditCondition = "bMenuOnDesk"))
	FString MenuClassPrefix = TEXT("BP_Menu");

	/** Periscope picture for a cockpit screen with the Camera page: frames per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Cockpit|Periscope", meta = (ClampMin = "1.0", ClampMax = "90.0"))
	float PeriscopeRate = 30.0f;

	/** Its picture size in pixels; kept small, it is rendered on top of the VR view. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tank|Cockpit|Periscope")
	FIntPoint PeriscopeResolution = FIntPoint(384, 512);

	/** Pictures taken so far (for tests and stats). */
	UFUNCTION(BlueprintPure, Category = "Tank|Cockpit|Periscope")
	int32 GetPeriscopeFrames() const { return PeriscopeFrames; }

	UFUNCTION(BlueprintPure, Category = "Tank|Cockpit|Periscope")
	USceneCaptureComponent2D* GetPeriscope() const { return Periscope; }

	/** The open menu lying on the desk, if any. */
	UFUNCTION(BlueprintPure, Category = "Tank|Cockpit|Menu")
	AActor* GetDeskMenu() const { return DeskMenu.Get(); }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void HandleBoarded(APawn* Pawn);

	UFUNCTION()
	void HandleRadioGrabbed(UCockpitGrabbableComponent* Grabbable);

	UFUNCTION()
	void HandleTankDied(UTankHealthComponent* HealthComponent, AActor* Killer);

	UFUNCTION()
	void ApplySettings();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank")
	TObjectPtr<UBoxComponent> HullCollision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank")
	TObjectPtr<UTankMovementComponent> TankMovement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank")
	TObjectPtr<UTankTargetingComponent> Targeting;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Turret")
	TObjectPtr<USceneComponent> TurretPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Turret")
	TObjectPtr<USceneComponent> BarrelPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Turret")
	TObjectPtr<USceneComponent> AimOrigin;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Turret")
	TObjectPtr<USceneComponent> SightFrame;

	/** Looks along the gun for the cockpit's periscope screen; only renders when there is one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit|Periscope")
	TObjectPtr<USceneCaptureComponent2D> Periscope;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<USceneComponent> CockpitRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<UTankSeatComponent> Seat;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<UCockpitJoystickComponent> DriveStick;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<UCockpitJoystickComponent> AimStick;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<UWidgetComponent> Display;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Weapons")
	TObjectPtr<UTankCannonComponent> Cannon;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Weapons")
	TObjectPtr<UTankBreechComponent> Breech;

	/** Ready rack, left of the seat. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Weapons")
	TObjectPtr<UTankShellComponent> ShellA;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Weapons")
	TObjectPtr<UTankShellComponent> ShellB;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Weapons")
	TObjectPtr<UTankShellComponent> ShellC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Weapons")
	TObjectPtr<UTankShellComponent> ShellD;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<UCockpitCigaretteComponent> Cigarette;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<UCockpitExtinguisherComponent> Extinguisher;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<UCockpitSmokeLauncherComponent> SmokeLauncher;

	/** Radio handset on the right wall (meshes and RadioGrab go under it). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<UCockpitRadioComponent> Radio;

	/** Cord from the radio set to the handset. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<UCableComponent> RadioCable;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<UCockpitCableJoltComponent> CableJolt;

	/** Places that can catch fire when hit. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<UCockpitFireComponent> FireSpotA;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<UCockpitFireComponent> FireSpotB;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Cockpit")
	TObjectPtr<UCockpitFireComponent> FireSpotC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Combat")
	TObjectPtr<UTankHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Combat")
	TObjectPtr<UTankDamageReactionComponent> DamageReaction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Combat")
	TObjectPtr<UTankVisionConeComponent> VisionCone;

	/** Engine, tracks, hits, beeps: what the crew hears. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|Audio")
	TObjectPtr<UTankAudioComponent> Sounds;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|View")
	TObjectPtr<USpringArmComponent> OverviewArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank|View")
	TObjectPtr<UCameraComponent> OverviewCamera;

private:
	/** Calls an event without inputs on the spawner. False if it has no such event. */
	bool CallSpawnerEvent(FName EventName) const;
	const FTimerHandle* FindNextWaveTimer(AActor* LevelSpawner) const;

	/** Runs the rest between two waves of the level's spawner: its length, the repairs and the countdown. */
	void UpdateRest(float DeltaSeconds);
	void BeginRest(AActor* LevelSpawner);
	void EndRest();
	/** Everything the spawner's running wave sent is dead and nothing more will come. */
	bool IsWaveCleared(const AActor* LevelSpawner) const;
	/** The time on the spawner's own HUD: the limit of its next wave. */
	double* FindHudTime(AActor* LevelSpawner) const;

	bool bResting = false;
	float RestAge = 0.0f;
	/** Limit of the next wave, held on his HUD during the rest (it would run down) and put back when the wave starts. */
	double NextWaveLimit = 0.0;
	/** How long the wave has been empty without its spawner noticing. */
	float ClearedTime = 0.0f;

	void OnDriveAction(const FInputActionValue& Value);
	void OnDriveReleased(const FInputActionValue& Value);
	void OnAimAction(const FInputActionValue& Value);
	void OnAimReleased(const FInputActionValue& Value);
	void OnToggleView(const FInputActionValue& Value);
	void OnFire(const FInputActionValue& Value);
	void OnAutoLoad(const FInputActionValue& Value);
	void OnToggleAimAssist(const FInputActionValue& Value);
	void OnLoadHE(const FInputActionValue& Value);
	void OnSmoke(const FInputActionValue& Value);
	void OnExtinguish(const FInputActionValue& Value);
	void OnRadio(const FInputActionValue& Value);
	void OnTriggerLeftPressed(const FInputActionValue& Value) { HandleTrigger(true, true); }
	void OnTriggerLeftReleased(const FInputActionValue& Value) { HandleTrigger(true, false); }
	void OnTriggerRightPressed(const FInputActionValue& Value) { HandleTrigger(false, true); }
	void OnTriggerRightReleased(const FInputActionValue& Value) { HandleTrigger(false, false); }

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> OverviewHud;

	bool bOverviewView = false;
	// What the Blueprint asks for; the menu can only switch it off.
	bool bLeansByDesign = true;

	TWeakObjectPtr<APlayerController> InputController;

	void HandleActorSpawned(AActor* Actor);
	void UpdatePeriscope(float DeltaSeconds);
	bool bPeriscopeScreen = false;
	float PeriscopeWait = 0.0f;
	int32 PeriscopeFrames = 0;
	void PlaceDeskMenu();
	TWeakObjectPtr<AActor> DeskMenu;
	FDelegateHandle MenuSpawnHandle;
	FVector2D FallbackDrive = FVector2D::ZeroVector;
	FVector2D FallbackAim = FVector2D::ZeroVector;
};
