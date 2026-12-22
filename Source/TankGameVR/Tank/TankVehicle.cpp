#include "Tank/TankVehicle.h"
#include "Tank/TankMovementComponent.h"
#include "Tank/TankVisionConeComponent.h"
#include "Audio/TankAudioComponent.h"
#include "Cockpit/CockpitCigaretteComponent.h"
#include "Cockpit/CockpitExtinguisherComponent.h"
#include "Cockpit/CockpitFireComponent.h"
#include "Cockpit/CockpitGrabUtils.h"
#include "Cockpit/CockpitJoystickComponent.h"
#include "Cockpit/CockpitSmokeLauncherComponent.h"
#include "Cockpit/CockpitRadioComponent.h"
#include "Cockpit/CockpitCableJoltComponent.h"
#include "CableComponent.h"
#include "Combat/TankDamageReactionComponent.h"
#include "Combat/TankHealthComponent.h"
#include "Weapons/TankBreechComponent.h"
#include "Weapons/TankCannonComponent.h"
#include "Weapons/TankShellComponent.h"
#include "Cockpit/TankSeatComponent.h"
#include "Settings/TankSettingsSubsystem.h"
#include "Targeting/TankTargetingComponent.h"
#include "UI/CockpitDisplayWidget.h"
#include "UI/TankStatusHudWidget.h"
#include "TankGameVR.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/WidgetComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/App.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "InputMappingContext.h"

ATankVehicle::ATankVehicle()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	// Root sits 90 cm above the ground.
	HullCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("HullCollision"));
	HullCollision->SetBoxExtent(FVector(300.0, 160.0, 50.0));
	HullCollision->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	HullCollision->SetMobility(EComponentMobility::Movable);
	// We drive around, so don't carve the nav mesh the enemies use.
	HullCollision->SetCanEverAffectNavigation(false);
	SetRootComponent(HullCollision);

	TankMovement = CreateDefaultSubobject<UTankMovementComponent>(TEXT("TankMovement"));
	TankMovement->RideHeight = 90.0f;
	Targeting = CreateDefaultSubobject<UTankTargetingComponent>(TEXT("Targeting"));

	TurretPivot = CreateDefaultSubobject<USceneComponent>(TEXT("TurretPivot"));
	TurretPivot->SetupAttachment(HullCollision);
	// High enough that the gun swings over the driver's head, not through the open cockpit.
	TurretPivot->SetRelativeLocation(FVector(-60.0, 0.0, 150.0));

	BarrelPivot = CreateDefaultSubobject<USceneComponent>(TEXT("BarrelPivot"));
	BarrelPivot->SetupAttachment(TurretPivot);
	BarrelPivot->SetRelativeLocation(FVector(110.0, 0.0, 25.0));

	// Over the gun, looking where it points. It only renders for a periscope screen, a few times a second.
	Periscope = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Periscope"));
	Periscope->SetupAttachment(BarrelPivot);
	Periscope->SetRelativeLocation(FVector(0.0, 0.0, 45.0));
	Periscope->FOVAngle = 32.0f;
	Periscope->bCaptureEveryFrame = false;
	Periscope->bCaptureOnMovement = false;
	Periscope->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Periscope->MaxViewDistanceOverride = 25000.0f;
	Periscope->LODDistanceFactor = 2.0f;
	Periscope->ShowFlags.SetMotionBlur(false);
	Periscope->ShowFlags.SetAmbientOcclusion(false);
	Periscope->ShowFlags.SetScreenSpaceReflections(false);

	AimOrigin = CreateDefaultSubobject<USceneComponent>(TEXT("AimOrigin"));
	AimOrigin->SetupAttachment(TurretPivot);
	AimOrigin->SetRelativeLocation(FVector(110.0, 0.0, 25.0));

	// What the cockpit display looks through (fixed to the hull, not the turret).
	SightFrame = CreateDefaultSubobject<USceneComponent>(TEXT("SightFrame"));
	SightFrame->SetupAttachment(HullCollision);
	SightFrame->SetRelativeLocation(FVector(50.0, 0.0, 105.0));

	// Driver position front-left. CockpitRoot = seat floor.
	CockpitRoot = CreateDefaultSubobject<USceneComponent>(TEXT("CockpitRoot"));
	CockpitRoot->SetupAttachment(HullCollision);
	CockpitRoot->SetRelativeLocation(FVector(150.0, -70.0, 10.0));

	Seat = CreateDefaultSubobject<UTankSeatComponent>(TEXT("Seat"));
	Seat->SetupAttachment(CockpitRoot);

	DriveStick = CreateDefaultSubobject<UCockpitJoystickComponent>(TEXT("DriveStick"));
	DriveStick->SetupAttachment(CockpitRoot);
	DriveStick->SetRelativeLocation(FVector(38.0, -26.0, 68.0));

	AimStick = CreateDefaultSubobject<UCockpitJoystickComponent>(TEXT("AimStick"));
	AimStick->SetupAttachment(CockpitRoot);
	AimStick->SetRelativeLocation(FVector(38.0, 26.0, 68.0));

	// ~36 x 27 cm screen facing the seat.
	Display = CreateDefaultSubobject<UWidgetComponent>(TEXT("Display"));
	Display->SetupAttachment(CockpitRoot);
	Display->SetRelativeLocation(FVector(66.0, 0.0, 100.0));
	Display->SetRelativeRotation(FRotator(20.0, 180.0, 0.0));
	Display->SetRelativeScale3D(FVector(0.035));
	Display->SetWidgetSpace(EWidgetSpace::World);
	Display->SetDrawSize(FVector2D(1024.0, 768.0));
	Display->SetWidgetClass(UCockpitDisplayWidget::StaticClass());
	Display->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Display->SetTwoSided(false);
	Display->SetTickWhenOffscreen(true);

	// Loader's side: ready rack left of the seat, breech in front of it, bore pointing forward.
	Cannon = CreateDefaultSubobject<UTankCannonComponent>(TEXT("Cannon"));

	Breech = CreateDefaultSubobject<UTankBreechComponent>(TEXT("Breech"));
	Breech->SetupAttachment(CockpitRoot);
	Breech->SetRelativeLocation(FVector(22.0, -56.0, 64.0));

	// Two AP rounds on top, two HE rounds below.
	auto MakeRound = [this](const TCHAR* Name, int32 Slot, ETankRoundType Type)
	{
		UTankShellComponent* Round = CreateDefaultSubobject<UTankShellComponent>(Name);
		Round->SetupAttachment(CockpitRoot);
		Round->SetRelativeLocation(FVector(-30.0, -56.0, 87.0 - 14.0 * Slot));
		Round->RoundType = Type;
		return Round;
	};
	ShellA = MakeRound(TEXT("ShellA"), 0, ETankRoundType::AP);
	ShellB = MakeRound(TEXT("ShellB"), 1, ETankRoundType::AP);
	ShellC = MakeRound(TEXT("ShellC"), 2, ETankRoundType::HE);
	ShellD = MakeRound(TEXT("ShellD"), 3, ETankRoundType::HE);

	// On the ashtray, right side of the dashboard.
	Cigarette = CreateDefaultSubobject<UCockpitCigaretteComponent>(TEXT("Cigarette"));
	Cigarette->SetupAttachment(CockpitRoot);
	Cigarette->SetRelativeLocation(FVector(62.0, 40.0, 86.0));
	Cigarette->SetRelativeRotation(FRotator(0.0, 25.0, 0.0));

	// Extinguisher on a bracket on the right wall, nozzle forward.
	Extinguisher = CreateDefaultSubobject<UCockpitExtinguisherComponent>(TEXT("Extinguisher"));
	Extinguisher->SetupAttachment(CockpitRoot);
	Extinguisher->SetRelativeLocation(FVector(-8.0, 48.0, 62.0));

	// Guarded smoke switch, left side of the dashboard.
	SmokeLauncher = CreateDefaultSubobject<UCockpitSmokeLauncherComponent>(TEXT("SmokeLauncher"));
	SmokeLauncher->SetupAttachment(CockpitRoot);
	SmokeLauncher->SetRelativeLocation(FVector(64.0, -50.0, 83.0));

	// Radio set on the right wall ahead of the extinguisher; the handset hangs on its hook, the cord droops under it.
	Radio = CreateDefaultSubobject<UCockpitRadioComponent>(TEXT("Radio"));
	Radio->SetupAttachment(CockpitRoot);
	Radio->SetRelativeLocation(FVector(20.0, 50.0, 82.0));
	RadioCable = CreateDefaultSubobject<UCableComponent>(TEXT("RadioCable"));
	RadioCable->SetupAttachment(CockpitRoot);
	RadioCable->SetRelativeLocation(FVector(20.0, 54.0, 71.0));
	RadioCable->bAttachEnd = true;
	RadioCable->EndLocation = FVector(0.0, 0.0, -9.0);
	RadioCable->CableLength = 50.0f;
	RadioCable->NumSegments = 14;
	RadioCable->SolverIterations = 4;
	RadioCable->CableWidth = 1.2f;
	RadioCable->NumSides = 6;
	RadioCable->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CableJolt = CreateDefaultSubobject<UCockpitCableJoltComponent>(TEXT("CableJolt"));

	// Where hits start fires: under the dashboard, in front of the ammo rack, the cable loom on the right wall.
	auto MakeFireSpot = [this](const TCHAR* Name, const FVector& Location)
	{
		UCockpitFireComponent* Spot = CreateDefaultSubobject<UCockpitFireComponent>(Name);
		Spot->SetupAttachment(CockpitRoot);
		Spot->SetRelativeLocation(Location);
		return Spot;
	};
	FireSpotA = MakeFireSpot(TEXT("FireSpotA"), FVector(58.0, -12.0, 3.0));
	FireSpotB = MakeFireSpot(TEXT("FireSpotB"), FVector(20.0, -74.0, 3.0));
	FireSpotC = MakeFireSpot(TEXT("FireSpotC"), FVector(25.0, 55.0, 40.0));

	Health = CreateDefaultSubobject<UTankHealthComponent>(TEXT("Health"));
	Health->MaxHealth = 100.0f;
	// The crew patches the hull up slowly whenever the tank is left alone for a moment.
	Health->RepairPerSecond = 2.0f;
	Health->RepairDelay = 6.0f;
	Health->bDestroyOwnerOnDeath = false;
	DamageReaction = CreateDefaultSubobject<UTankDamageReactionComponent>(TEXT("DamageReaction"));
	VisionCone = CreateDefaultSubobject<UTankVisionConeComponent>(TEXT("VisionCone"));
	Sounds = CreateDefaultSubobject<UTankAudioComponent>(TEXT("Sounds"));

	// Overview camera behind and above the hull.
	OverviewArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("OverviewArm"));
	OverviewArm->SetupAttachment(HullCollision);
	OverviewArm->SetRelativeLocation(FVector(0.0, 0.0, 150.0));
	OverviewArm->SetRelativeRotation(FRotator(-40.0, 0.0, 0.0));
	OverviewArm->TargetArmLength = 1500.0f;
	OverviewArm->bDoCollisionTest = false;
	OverviewArm->bInheritPitch = false;
	OverviewArm->bInheritRoll = false;
	OverviewArm->bEnableCameraLag = true;
	OverviewArm->CameraLagSpeed = 6.0f;
	OverviewArm->bEnableCameraRotationLag = true;
	OverviewArm->CameraRotationLagSpeed = 4.0f;

	OverviewCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("OverviewCamera"));
	OverviewCamera->SetupAttachment(OverviewArm, USpringArmComponent::SocketName);
	OverviewCamera->SetFieldOfView(80.0f);

	OverviewHudClass = UTankStatusHudWidget::StaticClass();
	WaveSpawnerClass = TSoftClassPtr<AActor>(FSoftObjectPath(TEXT("/Game/TankGame/Ugurkan/BPs/Gameplay/BP_EnemySpawner.BP_EnemySpawner_C")));
}

void ATankVehicle::BeginPlay()
{
	Super::BeginPlay();

	// After every component has started, so nothing re-ties it: the cord ends on the handset.
	RadioCable->SetAttachEndToComponent(Radio);

	if (UWorld* World = GetWorld(); World && !MenuSpawnHandle.IsValid())
	{
		MenuSpawnHandle = World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &ATankVehicle::HandleActorSpawned));
	}

	// Tick order: sticks -> tank -> movement -> targeting
	AddTickPrerequisiteComponent(DriveStick);
	AddTickPrerequisiteComponent(AimStick);
	TankMovement->AddTickPrerequisiteActor(this);
	Targeting->AddTickPrerequisiteComponent(TankMovement);

	Seat->OnBoarded.AddDynamic(this, &ATankVehicle::HandleBoarded);
	Radio->OnGrabbed.AddDynamic(this, &ATankVehicle::HandleRadioGrabbed);
	Health->OnDied.AddDynamic(this, &ATankVehicle::HandleTankDied);

	bLeansByDesign = TankMovement->bTiltWithGround;
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this))
	{
		Settings->OnSettingsChanged.AddDynamic(this, &ATankVehicle::ApplySettings);
		ApplySettings();
	}

	// The main display plus any other cockpit screen; a tag on the component picks its page (Sight, Status, ...).
	TArray<UWidgetComponent*> Screens;
	GetComponents<UWidgetComponent>(Screens);
	const UEnum* Pages = StaticEnum<ECockpitDisplayPage>();
	for (UWidgetComponent* Screen : Screens)
	{
		const UClass* WidgetClass = Screen->GetWidgetClass();
		if (Screen != Display && !(WidgetClass && WidgetClass->IsChildOf(UCockpitDisplayWidget::StaticClass())))
		{
			continue;
		}
		Screen->InitWidget();
		UCockpitDisplayWidget* DisplayWidget = Cast<UCockpitDisplayWidget>(Screen->GetWidget());
		if (!DisplayWidget)
		{
			continue;
		}
		DisplayWidget->DisplaySize = Screen->GetDrawSize();
		for (const FName& Tag : Screen->ComponentTags)
		{
			const int64 Value = Pages->GetValueByNameString(Tag.ToString());
			if (Value != INDEX_NONE)
			{
				DisplayWidget->SetPage(static_cast<ECockpitDisplayPage>(Value));
			}
		}
		DisplayWidget->SetTargeting(Targeting);
		DisplayWidget->SetBreech(Breech);
		DisplayWidget->SetTank(this);
		if (DisplayWidget->GetPage() == ECockpitDisplayPage::Camera && Periscope)
		{
			if (!Periscope->TextureTarget)
			{
				UTextureRenderTarget2D* Feed = NewObject<UTextureRenderTarget2D>(this, TEXT("PeriscopeFeed"));
				Feed->RenderTargetFormat = RTF_RGBA8_SRGB;
				Feed->ClearColor = FLinearColor::Black;
				Feed->InitAutoFormat(FMath::Max(PeriscopeResolution.X, 16), FMath::Max(PeriscopeResolution.Y, 16));
				Feed->UpdateResourceImmediate(true);
				Periscope->TextureTarget = Feed;
			}
			// Our own hull and barrel would only block the view.
			Periscope->HiddenActors.AddUnique(this);
			DisplayWidget->SetCameraFeed(Periscope->TextureTarget);
			bPeriscopeScreen = true;
		}
	}
}

AActor* ATankVehicle::GetWaveSpawner() const
{
	UWorld* World = GetWorld();
	const FSoftObjectPath& Path = WaveSpawnerClass.ToSoftObjectPath();
	if (!World || Path.IsNull())
	{
		return nullptr;
	}
	// Only looked up, never loaded: the level that has one has already loaded its class.
	UClass* Class = WaveSpawnerClass.Get();
	if (!Class)
	{
		return nullptr;
	}
	for (TActorIterator<AActor> It(World, Class); It; ++It)
	{
		if (IsValid(*It))
		{
			return *It;
		}
	}
	return nullptr;
}

const FTimerHandle* ATankVehicle::FindNextWaveTimer(AActor* LevelSpawner) const
{
	const FStructProperty* Property = LevelSpawner ? FindFProperty<FStructProperty>(LevelSpawner->GetClass(), NextWaveTimerVariable) : nullptr;
	return Property && Property->Struct == FTimerHandle::StaticStruct() ? Property->ContainerPtrToValuePtr<FTimerHandle>(LevelSpawner) : nullptr;
}

bool ATankVehicle::IsWaitingForNextWave() const
{
	const FTimerHandle* Timer = FindNextWaveTimer(GetWaveSpawner());
	return Timer && GetWorldTimerManager().TimerExists(*Timer);
}

float ATankVehicle::GetSecondsToNextWave() const
{
	if (bResting)
	{
		return -1.0f;
	}
	const FTimerHandle* Timer = FindNextWaveTimer(GetWaveSpawner());
	return Timer && GetWorldTimerManager().TimerExists(*Timer) ? GetWorldTimerManager().GetTimerRemaining(*Timer) : -1.0f;
}

bool ATankVehicle::CallSpawnerEvent(FName EventName) const
{
	AActor* LevelSpawner = GetWaveSpawner();
	UFunction* Event = LevelSpawner && !EventName.IsNone() ? LevelSpawner->FindFunction(EventName) : nullptr;
	if (!Event || Event->ParmsSize != 0)
	{
		return false;
	}
	LevelSpawner->ProcessEvent(Event, nullptr);
	return true;
}

bool ATankVehicle::CallNextWave()
{
	if (IsDestroyed() || !IsWaitingForNextWave())
	{
		return false;
	}
	UE_LOG(LogTankGame, Log, TEXT("%s: radio picked up between waves, %s starts the next wave"), *GetName(), *GetNameSafe(GetWaveSpawner()));
	EndRest();
	return CallSpawnerEvent(NextWaveEvent);
}

bool ATankVehicle::IsWaveCleared(const AActor* LevelSpawner) const
{
	if (!LevelSpawner)
	{
		return false;
	}
	const UClass* Class = LevelSpawner->GetClass();
	const FBoolProperty* Active = FindFProperty<FBoolProperty>(Class, TEXT("WaveActive"));
	const FBoolProperty* AllSent = FindFProperty<FBoolProperty>(Class, TEXT("SpawnOver"));
	const FArrayProperty* List = FindFProperty<FArrayProperty>(Class, TEXT("EnemyList"));
	const FObjectPropertyBase* Entry = List ? CastField<FObjectPropertyBase>(List->Inner) : nullptr;
	if (!Active || !AllSent || !Entry || !Active->GetPropertyValue_InContainer(LevelSpawner) || !AllSent->GetPropertyValue_InContainer(LevelSpawner))
	{
		return false;
	}
	FScriptArrayHelper_InContainer Enemies(List, LevelSpawner);
	for (int32 Index = 0; Index < Enemies.Num(); ++Index)
	{
		if (IsValid(Entry->GetObjectPropertyValue(Enemies.GetRawPtr(Index))))
		{
			return false;
		}
	}
	return true;
}

double* ATankVehicle::FindHudTime(AActor* LevelSpawner) const
{
	const FObjectPropertyBase* HudProperty = LevelSpawner ? FindFProperty<FObjectPropertyBase>(LevelSpawner->GetClass(), TEXT("WBP_Ref")) : nullptr;
	UObject* Hud = HudProperty ? HudProperty->GetObjectPropertyValue_InContainer(LevelSpawner) : nullptr;
	const FDoubleProperty* Time = IsValid(Hud) ? FindFProperty<FDoubleProperty>(Hud->GetClass(), TEXT("WBP_WaveTimer")) : nullptr;
	return Time ? Time->ContainerPtrToValuePtr<double>(Hud) : nullptr;
}

void ATankVehicle::BeginRest(AActor* LevelSpawner)
{
	const FTimerHandle* Timer = FindNextWaveTimer(LevelSpawner);
	bResting = true;
	RestAge = 0.0f;
	// The next wave waits for the radio, his timer only marks the rest (StartNextWave clears it).
	FTimerHandle Paused = *Timer;
	GetWorldTimerManager().PauseTimer(Paused);
	// The HUD time is also the limit of the next wave and would run down during the rest.
	const double* HudTime = FindHudTime(LevelSpawner);
	NextWaveLimit = HudTime ? *HudTime : 0.0;

	for (UCockpitFireComponent* Fire : GetFireSpots())
	{
		if (Fire)
		{
			Fire->PutOut();
		}
	}
	SmokeLauncher->Refill();
	// A call left over from the wave would have the player pick up the handset and start the next wave by accident.
	Radio->StopCalling();
	UE_LOG(LogTankGame, Log, TEXT("%s: wave over, the next one waits for the radio"), *GetName());
}

void ATankVehicle::EndRest()
{
	if (!bResting)
	{
		return;
	}
	bResting = false;
	Radio->StopCalling();
	if (double* HudTime = FindHudTime(GetWaveSpawner()))
	{
		*HudTime = NextWaveLimit;
	}
}

void ATankVehicle::UpdateRest(float DeltaSeconds)
{
	// One tank per level talks to the spawner, the same one the director follows.
	const TActorIterator<ATankVehicle> First(GetWorld());
	if (!bNextWaveOnRadio || !First || *First != this || IsDestroyed())
	{
		EndRest();
		return;
	}
	AActor* LevelSpawner = GetWaveSpawner();
	if (!bResting)
	{
		// The spawner only looks for the end of its wave when an enemy dies. If the last one died just before it was done
		// sending, nobody is left to end the wave and it would stand empty until the time limit.
		ClearedTime = IsWaveCleared(LevelSpawner) ? ClearedTime + DeltaSeconds : 0.0f;
		if (ClearedTime > 1.0f)
		{
			ClearedTime = 0.0f;
			CallSpawnerEvent(WaveOverEvent);
		}
		if (!IsWaitingForNextWave())
		{
			return;
		}
		BeginRest(LevelSpawner);
	}
	else if (!IsWaitingForNextWave())
	{
		// Somebody else started the wave.
		EndRest();
		return;
	}

	const float Before = RestAge;
	RestAge += DeltaSeconds;
	if (Before < RepairTime)
	{
		Health->Heal(RestRepair * (FMath::Min(RestAge, RepairTime) - Before) / RepairTime);
	}
	if (double* HudTime = FindHudTime(LevelSpawner))
	{
		*HudTime = NextWaveLimit;
	}
	// The crew is called back: it rings for a while, then again after a pause, until somebody picks up.
	if (RestAge >= RingDelay && !Radio->IsHeld() && Radio->GetTimeSinceLastCall() >= Radio->TimeBetweenCalls)
	{
		Radio->StartCalling();
	}
}

FString ATankVehicle::GetRestMessage() const
{
	if (!bResting)
	{
		return FString();
	}
	if (RestAge < RingDelay)
	{
		return Health->GetHealthFraction() < 1.0f ? TEXT("WAVE CLEAR - CREW REPAIRS") : TEXT("WAVE CLEAR");
	}
	return TEXT("PICK UP THE RADIO: NEXT WAVE");
}

void ATankVehicle::HandleRadioGrabbed(UCockpitGrabbableComponent* Grabbable)
{
	CallNextWave();
}

void ATankVehicle::HandleTankDied(UTankHealthComponent* HealthComponent, AActor* Killer)
{
	if (CallSpawnerEvent(PlayerDeathEvent))
	{
		UE_LOG(LogTankGame, Log, TEXT("%s destroyed: told %s (%s)"), *GetName(), *GetNameSafe(GetWaveSpawner()), *PlayerDeathEvent.ToString());
	}
}

void ATankVehicle::ApplySettings()
{
	if (const UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this))
	{
		TankMovement->bTiltWithGround = bLeansByDesign && Settings->IsHullLeanEnabled();
	}
}

TArray<UTankShellComponent*> ATankVehicle::GetShells() const
{
	return { ShellA, ShellB, ShellC, ShellD };
}

TArray<UCockpitFireComponent*> ATankVehicle::GetFireSpots() const
{
	return { FireSpotA, FireSpotB, FireSpotC };
}

bool ATankVehicle::IsDestroyed() const
{
	return Health && Health->IsDead();
}

bool ATankVehicle::Fire()
{
	return !IsDestroyed() && Cannon->Fire();
}

void ATankVehicle::HandleTrigger(bool bLeftHand, bool bPressed)
{
	// The hand holding the extinguisher sprays with its trigger instead of firing the gun.
	const EControllerHand Side = bLeftHand ? EControllerHand::Left : EControllerHand::Right;
	if (Extinguisher->IsHeld() && Extinguisher->GetHand() && CockpitGrab::GetHandSide(Extinguisher->GetHand()) == Side)
	{
		Extinguisher->SetSpraying(bPressed);
		return;
	}
	if (bPressed)
	{
		Fire();
	}
}

void ATankVehicle::OnFire(const FInputActionValue& Value)
{
	Fire();
}

void ATankVehicle::OnAutoLoad(const FInputActionValue& Value)
{
	// R loads AP; if there is none left, whatever is there.
	if (!Breech->AutoLoadType(ETankRoundType::AP))
	{
		Breech->AutoLoad();
	}
}

void ATankVehicle::OnLoadHE(const FInputActionValue& Value)
{
	if (!Breech->AutoLoadType(ETankRoundType::HE))
	{
		Breech->AutoLoad();
	}
}

void ATankVehicle::OnSmoke(const FInputActionValue& Value)
{
	if (!IsDestroyed())
	{
		SmokeLauncher->Launch();
	}
}

void ATankVehicle::OnExtinguish(const FInputActionValue& Value)
{
	Extinguisher->AutoSpray();
}

void ATankVehicle::OnRadio(const FInputActionValue& Value)
{
	// Between waves the radio button calls the next wave, as picking up the handset does.
	if (!IsDestroyed() && !CallNextWave())
	{
		Radio->Answer();
	}
}

void ATankVehicle::OnToggleAimAssist(const FInputActionValue& Value)
{
	// Through the saved setting, so the VR menu button and the display stay in sync.
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this))
	{
		Settings->ToggleAimAssist();
	}
	else
	{
		Targeting->SetAimAssistEnabled(!Targeting->IsAimAssistEnabled());
	}
}

void ATankVehicle::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld(); World && MenuSpawnHandle.IsValid())
	{
		World->RemoveOnActorSpawnedHandler(MenuSpawnHandle);
		MenuSpawnHandle.Reset();
	}
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this))
	{
		Settings->OnSettingsChanged.RemoveDynamic(this, &ATankVehicle::ApplySettings);
	}
	if (OverviewHud)
	{
		OverviewHud->RemoveFromParent();
		OverviewHud = nullptr;
	}
	if (APlayerController* PC = InputController.Get())
	{
		if (ULocalPlayer* LocalPlayer = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				if (TankMappingContext)
				{
					Subsystem->RemoveMappingContext(TankMappingContext);
				}
			}
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ATankVehicle::HandleBoarded(APawn* Pawn)
{
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC)
	{
		return;
	}
	InputController = PC;
	EnableInput(PC);

	if (ULocalPlayer* LocalPlayer = PC->GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			if (TankMappingContext)
			{
				Subsystem->AddMappingContext(TankMappingContext, MappingPriority);
			}
		}
	}

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogTankGame, Warning, TEXT("%s: input component is not an Enhanced Input component; tank thumbstick input disabled"), *GetName());
		return;
	}
	if (DriveAction)
	{
		EnhancedInput->BindAction(DriveAction, ETriggerEvent::Triggered, this, &ATankVehicle::OnDriveAction);
		EnhancedInput->BindAction(DriveAction, ETriggerEvent::Completed, this, &ATankVehicle::OnDriveReleased);
	}
	if (AimAction)
	{
		EnhancedInput->BindAction(AimAction, ETriggerEvent::Triggered, this, &ATankVehicle::OnAimAction);
		EnhancedInput->BindAction(AimAction, ETriggerEvent::Completed, this, &ATankVehicle::OnAimReleased);
	}
	if (ToggleViewAction)
	{
		EnhancedInput->BindAction(ToggleViewAction, ETriggerEvent::Started, this, &ATankVehicle::OnToggleView);
	}
	if (FireAction)
	{
		EnhancedInput->BindAction(FireAction, ETriggerEvent::Started, this, &ATankVehicle::OnFire);
	}
	if (AutoLoadAction)
	{
		EnhancedInput->BindAction(AutoLoadAction, ETriggerEvent::Started, this, &ATankVehicle::OnAutoLoad);
	}
	if (ToggleAimAssistAction)
	{
		EnhancedInput->BindAction(ToggleAimAssistAction, ETriggerEvent::Started, this, &ATankVehicle::OnToggleAimAssist);
	}
	if (LoadHEAction)
	{
		EnhancedInput->BindAction(LoadHEAction, ETriggerEvent::Started, this, &ATankVehicle::OnLoadHE);
	}
	if (SmokeAction)
	{
		EnhancedInput->BindAction(SmokeAction, ETriggerEvent::Started, this, &ATankVehicle::OnSmoke);
	}
	if (ExtinguishAction)
	{
		// Triggered, so holding the key keeps it spraying.
		EnhancedInput->BindAction(ExtinguishAction, ETriggerEvent::Triggered, this, &ATankVehicle::OnExtinguish);
	}
	if (RadioAction)
	{
		EnhancedInput->BindAction(RadioAction, ETriggerEvent::Started, this, &ATankVehicle::OnRadio);
	}
	if (TriggerLeftAction)
	{
		EnhancedInput->BindAction(TriggerLeftAction, ETriggerEvent::Started, this, &ATankVehicle::OnTriggerLeftPressed);
		EnhancedInput->BindAction(TriggerLeftAction, ETriggerEvent::Completed, this, &ATankVehicle::OnTriggerLeftReleased);
	}
	if (TriggerRightAction)
	{
		EnhancedInput->BindAction(TriggerRightAction, ETriggerEvent::Started, this, &ATankVehicle::OnTriggerRightPressed);
		EnhancedInput->BindAction(TriggerRightAction, ETriggerEvent::Completed, this, &ATankVehicle::OnTriggerRightReleased);
	}
}

void ATankVehicle::OnToggleView(const FInputActionValue& Value)
{
	ToggleOverviewView();
}

void ATankVehicle::UseCockpitButton(ECockpitButtonAction Action)
{
	const FInputActionValue None;
	switch (Action)
	{
	case ECockpitButtonAction::LoadAP: OnAutoLoad(None); break;
	case ECockpitButtonAction::LoadHE: OnLoadHE(None); break;
	case ECockpitButtonAction::ToggleAimAssist: OnToggleAimAssist(None); break;
	case ECockpitButtonAction::Radio: OnRadio(None); break;
	case ECockpitButtonAction::Smoke: OnSmoke(None); break;
	case ECockpitButtonAction::ToggleView: OnToggleView(None); break;
	case ECockpitButtonAction::CockpitLight: ToggleCockpitLight(); break;
	case ECockpitButtonAction::Fire: Fire(); break;
	default: break;
	}
}

void ATankVehicle::ToggleCockpitLight()
{
	TArray<UPointLightComponent*> Lights;
	GetComponents(Lights);
	for (UPointLightComponent* Light : Lights)
	{
		if (Light->GetFName() == TEXT("CockpitLight"))
		{
			Light->SetVisibility(!Light->IsVisible());
		}
	}
}

void ATankVehicle::SetOverviewView(bool bEnable)
{
	bOverviewView = bEnable;

	APlayerController* PC = InputController.Get();
	if (!PC && GetWorld())
	{
		PC = GetWorld()->GetFirstPlayerController();
	}
	if (PC)
	{
		AActor* ViewTarget = bEnable ? static_cast<AActor*>(this) : static_cast<AActor*>(Seat->GetRider());
		if (!ViewTarget)
		{
			ViewTarget = PC->GetPawn();
		}
		if (ViewTarget)
		{
			const bool bHeadset = UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();
			PC->SetViewTargetWithBlend(ViewTarget, bHeadset ? 0.0f : ViewBlendTime, VTBlend_Cubic);
		}
	}

	if (bEnable && !OverviewHud && OverviewHudClass && GetWorld())
	{
		OverviewHud = (PC && PC->GetLocalPlayer()) ? CreateWidget<UUserWidget>(PC, OverviewHudClass) : CreateWidget<UUserWidget>(GetWorld(), OverviewHudClass);
		if (UTankStatusHudWidget* StatusHud = Cast<UTankStatusHudWidget>(OverviewHud))
		{
			StatusHud->SetTank(this);
		}
		if (OverviewHud && PC && PC->GetLocalPlayer() && GetWorld()->GetGameViewport())
		{
			OverviewHud->AddToViewport(10);
		}
	}
	if (OverviewHud)
	{
		OverviewHud->SetVisibility(bEnable ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	UE_LOG(LogTankGame, Log, TEXT("%s view: %s"), *GetName(), bEnable ? TEXT("overview camera") : TEXT("cockpit"));
}

void ATankVehicle::OnDriveAction(const FInputActionValue& Value)
{
	FallbackDrive = Value.Get<FVector2D>();
}

void ATankVehicle::OnDriveReleased(const FInputActionValue& Value)
{
	FallbackDrive = FVector2D::ZeroVector;
}

void ATankVehicle::OnAimAction(const FInputActionValue& Value)
{
	FallbackAim = Value.Get<FVector2D>();
}

void ATankVehicle::OnAimReleased(const FInputActionValue& Value)
{
	FallbackAim = FVector2D::ZeroVector;
}

void ATankVehicle::SetFallbackInputs(FVector2D Drive, FVector2D Aim)
{
	FallbackDrive = Drive;
	FallbackAim = Aim;
}

void ATankVehicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Held stick wins over the thumbstick.
	DriveStick->SetExternalValue(FallbackDrive);
	AimStick->SetExternalValue(FallbackAim);
	FVector2D Drive = DriveStick->IsHeld() ? DriveStick->GetValue() : FallbackDrive;
	FVector2D Aim = AimStick->IsHeld() ? AimStick->GetValue() : FallbackAim;
	if (IsDestroyed())
	{
		// Knocked out: engine and turret dead until the restart.
		Drive = FVector2D::ZeroVector;
		Aim = FVector2D::ZeroVector;
	}

	TankMovement->SetDriveInput(Drive);
	Targeting->SetAimInput(Aim);
	UpdateRest(DeltaSeconds);
	if (AActor* Menu = DeskMenu.Get())
	{
		if (Seat->GetRider())
		{
			PlaceDeskMenu();
		}
		else
		{
			// Whoever opened it got out: close it rather than leave it hanging in the hull.
			PrimaryActorTick.RemovePrerequisite(Menu, Menu->PrimaryActorTick);
			DeskMenu.Reset();
			Menu->Destroy();
		}
	}
	UpdatePeriscope(DeltaSeconds);
}

void ATankVehicle::UpdatePeriscope(float DeltaSeconds)
{
	// Nobody looks at it in an empty or burnt-out tank.
	if (!bPeriscopeScreen || !Periscope || !Periscope->TextureTarget || !Seat->GetRider() || IsDestroyed())
	{
		return;
	}
	PeriscopeWait -= DeltaSeconds;
	if (PeriscopeWait > 0.0f)
	{
		return;
	}
	PeriscopeWait = FMath::Max(PeriscopeWait + 1.0f / FMath::Max(PeriscopeRate, 1.0f), 0.0f);
	++PeriscopeFrames;
	if (FApp::CanEverRender())
	{
		Periscope->CaptureSceneDeferred();
	}
}

void ATankVehicle::HandleActorSpawned(AActor* Actor)
{
	// Only the tank someone sits in takes the menu.
	if (!bMenuOnDesk || !Actor || !Seat->GetRider() || !Actor->GetClass()->GetName().StartsWith(MenuClassPrefix))
	{
		return;
	}
	if (AActor* Old = DeskMenu.Get(); Old && Old != Actor)
	{
		PrimaryActorTick.RemovePrerequisite(Old, Old->PrimaryActorTick);
	}
	DeskMenu = Actor;
	// The menu positions itself at the hand on its own tick; ours comes after it.
	PrimaryActorTick.AddPrerequisite(Actor, Actor->PrimaryActorTick);
	PlaceDeskMenu();
}

void ATankVehicle::PlaceDeskMenu()
{
	AActor* Menu = DeskMenu.Get();
	const UWidgetComponent* Widget = Menu ? Menu->FindComponentByClass<UWidgetComponent>() : nullptr;
	USceneComponent* MenuRoot = Menu ? Menu->GetRootComponent() : nullptr;
	if (!Widget || !MenuRoot || Menu->IsActorBeingDestroyed())
	{
		return;
	}
	const FVector Spot = GetActorTransform().TransformPosition(MenuDeskLocation);
	const FVector Eye = Seat->GetComponentTransform().TransformPosition(FVector(0.0, 0.0, Seat->DesignEyeHeight));
	const float Scale = MenuDeskWidth / FMath::Max(1.0f, static_cast<float>(Widget->GetDrawSize().X));
	const FTransform WidgetWorld((Eye - Spot).Rotation(), Spot, FVector(Scale));
	// The widget sits under the menu's root: put the root where that leaves the widget on the desk.
	const FTransform RootWorld = Widget->GetRelativeTransform().Inverse() * WidgetWorld;
	if (MenuRoot->GetAttachParent() != GetRootComponent())
	{
		MenuRoot->SetMobility(EComponentMobility::Movable);
		Menu->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
	}
	if (!Menu->GetActorTransform().Equals(RootWorld, 0.01))
	{
		Menu->SetActorTransform(RootWorld);
	}
}
