#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/TankTestUtils.h"
#include "Cockpit/CockpitFireComponent.h"
#include "Cockpit/CockpitJoystickComponent.h"
#include "Cockpit/CockpitRadioComponent.h"
#include "Cockpit/CockpitSmokeLauncherComponent.h"
#include "Cockpit/TankSeatComponent.h"
#include "Combat/TankDamageTypes.h"
#include "Combat/TankHealthComponent.h"
#include "Enemies/TankEnemy.h"
#include "Game/TankArenaDirector.h"
#include "Game/TankLevelSetupSubsystem.h"
#include "Misc/PackageName.h"
#include "Weapons/TankBreechComponent.h"
#include "Weapons/TankShellComponent.h"
#include "Settings/TankSettingsSubsystem.h"
#include "Tank/TankMovementComponent.h"
#include "Tank/TankVehicle.h"
#include "Targeting/TankTargetingComponent.h"
#include "Targeting/TargetRegistrySubsystem.h"
#include "Targeting/TargetableComponent.h"
#include "Testing/TankTestWaveSpawner.h"
#include "UI/AimAssistToggleWidget.h"
#include "UI/TankSettingButtons.h"
#include "UI/TankStatusHudWidget.h"
#include "UI/CockpitDisplayWidget.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputDeveloperSettings.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "MotionControllerComponent.h"
#include "UObject/StructOnScope.h"

using namespace TankTests;

namespace TankContentTests
{
	const TCHAR* ContentTestSlot = TEXT("TankAutomationContentSettings");

	ATankVehicle* SpawnPlayerTank(FWorld& Test, const FTransform& Transform = FTransform(FVector(0, 0, 90)))
	{
		return Test.World->SpawnActor<ATankVehicle>(LoadBlueprintClass(TEXT("/Game/TankGame/Blueprints/Tank/BP_PlayerTank")), Transform);
	}

	USceneComponent* FindComponentByName(AActor* Actor, const TCHAR* Name)
	{
		TArray<USceneComponent*> Components;
		Actor->GetComponents(Components);
		for (USceneComponent* Component : Components)
		{
			if (Component->GetName() == Name)
			{
				return Component;
			}
		}
		return nullptr;
	}

	/** Calls a Blueprint function with at most one object input; returns false if any bool output is false. */
	bool CallBlueprintFunction(UObject* Target, FName FunctionName, UObject* ObjectArgument)
	{
		UFunction* Function = Target ? Target->FindFunction(FunctionName) : nullptr;
		if (!Function)
		{
			return false;
		}
		FStructOnScope Params(Function);
		for (TFieldIterator<FProperty> It(Function); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			if (FObjectPropertyBase* ObjectParam = CastField<FObjectPropertyBase>(*It); ObjectParam && !It->HasAnyPropertyFlags(CPF_OutParm))
			{
				ObjectParam->SetObjectPropertyValue_InContainer(Params.GetStructMemory(), ObjectArgument);
			}
		}
		Target->ProcessEvent(Function, Params.GetStructMemory());
		for (TFieldIterator<FProperty> It(Function); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			if (FBoolProperty* BoolParam = CastField<FBoolProperty>(*It); BoolParam && It->HasAnyPropertyFlags(CPF_OutParm | CPF_ReturnParm)
				&& !BoolParam->GetPropertyValue_InContainer(Params.GetStructMemory()))
			{
				return false;
			}
		}
		return true;
	}
}

using namespace TankContentTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankContentInputTest, "Tank.Content.InputMappings", TankTestFlags)
bool FTankContentInputTest::RunTest(const FString& Parameters)
{
	const UInputMappingContext* TankContext = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/TankGame/Input/IMC_Tank.IMC_Tank"));
	const UInputMappingContext* TemplateContext = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/XRFramework/Input/IMC_Default.IMC_Default"));
	if (!TestNotNull(TEXT("IMC_Tank"), TankContext) || !TestNotNull(TEXT("IMC_Default"), TemplateContext))
	{
		return false;
	}
	TSet<FKey> TankKeys;
	TMap<FString, TSet<FKey>> ButtonKeys;
	const UInputAction* FireAction = nullptr;
	for (const FEnhancedActionKeyMapping& Mapping : TankContext->GetMappings())
	{
		const FString ActionName = Mapping.Action ? Mapping.Action->GetName() : FString();
		if (Mapping.Action && Mapping.Action->ValueType == EInputActionValueType::Boolean)
		{
			ButtonKeys.FindOrAdd(ActionName).Add(Mapping.Key);
			TestEqual(FString::Printf(TEXT("%s is a button"), *ActionName), static_cast<int32>(Mapping.Action->ValueType), static_cast<int32>(EInputActionValueType::Boolean));
			FireAction = ActionName == TEXT("IA_Tank_Fire") ? Mapping.Action.Get() : FireAction;
			continue;
		}
		TankKeys.Add(Mapping.Key);
		TestEqual(TEXT("tank actions are 2D axes"), static_cast<int32>(Mapping.Action->ValueType), static_cast<int32>(EInputActionValueType::Axis2D));
	}
	const TSet<FKey>& ToggleViewKeys = ButtonKeys.FindOrAdd(TEXT("IA_Tank_ToggleView"));
	const TSet<FKey>& FireKeys = ButtonKeys.FindOrAdd(TEXT("IA_Tank_Fire"));
	const TSet<FKey>& AutoLoadKeys = ButtonKeys.FindOrAdd(TEXT("IA_Tank_AutoLoad"));
	TestTrue(TEXT("view toggle on C and gamepad Y"), ToggleViewKeys.Contains(EKeys::C) && ToggleViewKeys.Contains(EKeys::Gamepad_FaceButton_Top));
	TestTrue(TEXT("fire on Space and RT"), FireKeys.Contains(EKeys::SpaceBar) && FireKeys.Contains(EKeys::Gamepad_RightTrigger));
	TestTrue(TEXT("trigger keys are real keys"), FKey(TEXT("OculusTouch_Right_Trigger_Click")).IsValid());

	// VR triggers sit in their own context at the template's priority, so they don't outrank the menu/hand triggers.
	const UInputMappingContext* TriggerContext = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/TankGame/Input/IMC_TankTrigger.IMC_TankTrigger"));
	if (TestNotNull(TEXT("IMC_TankTrigger"), TriggerContext))
	{
		TSet<FKey> TriggerKeys;
		for (const FEnhancedActionKeyMapping& Mapping : TriggerContext->GetMappings())
		{
			// One action per hand, so the hand holding the extinguisher can spray instead of firing.
			const FString Name = Mapping.Action ? Mapping.Action->GetName() : FString();
			const bool bLeft = Mapping.Key.ToString().Contains(TEXT("Left"));
			TestEqual(FString::Printf(TEXT("%s goes to the trigger of its hand"), *Mapping.Key.ToString()), Name, FString(bLeft ? TEXT("IA_Tank_TriggerLeft") : TEXT("IA_Tank_TriggerRight")));
			TestTrue(FString::Printf(TEXT("%s does not swallow the trigger"), *Name), Mapping.Action && !Mapping.Action->bConsumeInput);
			TriggerKeys.Add(Mapping.Key);
		}
		TestTrue(TEXT("both Touch triggers mapped"), TriggerKeys.Contains(FKey(TEXT("OculusTouch_Right_Trigger_Click"))) && TriggerKeys.Contains(FKey(TEXT("OculusTouch_Left_Trigger_Click"))));
	}

	// OpenXR only binds keys from the default mapping contexts; anything missing there never reaches the game in VR.
	const UEnhancedInputDeveloperSettings* InputSettings = GetDefault<UEnhancedInputDeveloperSettings>();
	bool bTankListed = false;
	bool bTriggerListed = false;
	for (const FDefaultContextSetting& Setting : InputSettings->DefaultMappingContexts)
	{
		const FString Path = Setting.InputMappingContext.ToSoftObjectPath().ToString();
		if (Path.EndsWith(TEXT("IMC_Tank.IMC_Tank")))
		{
			bTankListed = true;
			TestFalse(TEXT("IMC_Tank is only added once seated"), Setting.bAddImmediately);
		}
		bTriggerListed |= Path.EndsWith(TEXT("IMC_TankTrigger.IMC_TankTrigger"));
	}
	TestTrue(TEXT("IMC_Tank is visible to OpenXR"), bTankListed);
	TestTrue(TEXT("IMC_TankTrigger is visible to OpenXR"), bTriggerListed);
	TestTrue(TEXT("fire does not swallow the trigger (menu laser, hand pose)"), FireAction && !FireAction->bConsumeInput);
	TestTrue(TEXT("auto load on R"), AutoLoadKeys.Contains(EKeys::R));
	TestTrue(TEXT("HE load on H"), ButtonKeys.FindOrAdd(TEXT("IA_Tank_LoadHE")).Contains(EKeys::H));
	TestTrue(TEXT("smoke on V"), ButtonKeys.FindOrAdd(TEXT("IA_Tank_Smoke")).Contains(EKeys::V));
	TestTrue(TEXT("extinguisher on G"), ButtonKeys.FindOrAdd(TEXT("IA_Tank_Extinguish")).Contains(EKeys::G));
	const TSet<FKey>& AssistKeys = ButtonKeys.FindOrAdd(TEXT("IA_Tank_ToggleAimAssist"));
	TestTrue(TEXT("aim assist toggle on T and left stick click"), AssistKeys.Contains(EKeys::T) && AssistKeys.Contains(EKeys::Gamepad_LeftThumbstick));
	// Every key the template uses for teleport/snap turn must be claimed while seated.
	for (const FEnhancedActionKeyMapping& Mapping : TemplateContext->GetMappings())
	{
		const FString ActionName = Mapping.Action ? Mapping.Action->GetName() : FString();
		if (ActionName == TEXT("IA_Move") || ActionName == TEXT("IA_Turn"))
		{
			TestTrue(FString::Printf(TEXT("%s key %s is overridden by the tank"), *ActionName, *Mapping.Key.ToString()), TankKeys.Contains(Mapping.Key));
		}
		// Buttons must not take one the template already uses.
		TestFalse(FString::Printf(TEXT("view toggle key %s is free in the template (%s)"), *Mapping.Key.ToString(), *ActionName), ToggleViewKeys.Contains(Mapping.Key));
		TestFalse(FString::Printf(TEXT("auto load key %s is free in the template (%s)"), *Mapping.Key.ToString(), *ActionName), AutoLoadKeys.Contains(Mapping.Key));
		TestFalse(FString::Printf(TEXT("aim assist key %s is free in the template (%s)"), *Mapping.Key.ToString(), *ActionName), AssistKeys.Contains(Mapping.Key));
	}
	TestTrue(TEXT("keyboard drive fallback"), TankKeys.Contains(EKeys::W) && TankKeys.Contains(EKeys::D));
	TestTrue(TEXT("keyboard aim fallback"), TankKeys.Contains(EKeys::Left) && TankKeys.Contains(EKeys::Right));

	// Run a full press through each mapping's saved modifiers.
	const TMap<FString, FVector2D> Expected = {
		{ TEXT("W"), FVector2D(0, 1) }, { TEXT("S"), FVector2D(0, -1) }, { TEXT("A"), FVector2D(-1, 0) }, { TEXT("D"), FVector2D(1, 0) },
		{ TEXT("Up"), FVector2D(0, 1) }, { TEXT("Down"), FVector2D(0, -1) }, { TEXT("Left"), FVector2D(-1, 0) }, { TEXT("Right"), FVector2D(1, 0) },
	};
	for (const FEnhancedActionKeyMapping& Mapping : TankContext->GetMappings())
	{
		if (!Mapping.Action || Mapping.Action->ValueType != EInputActionValueType::Axis2D)
		{
			continue;
		}
		FInputActionValue Value(EInputActionValueType::Axis2D, FVector(1.0, 0.0, 0.0));
		for (UInputModifier* Modifier : Mapping.Modifiers)
		{
			Value = Modifier ? Modifier->ModifyRaw(nullptr, Value, 0.0f) : Value;
		}
		const FVector2D Result = Value.Get<FVector2D>();
		const FString KeyName = Mapping.Key.GetFName().ToString();
		FVector2D Want;
		if (const FVector2D* Keyboard = Expected.Find(KeyName))
		{
			Want = *Keyboard;
		}
		else
		{
			// Analog axes: X -> X, Y -> Y
			Want = (KeyName.EndsWith(TEXT("Y"))) ? FVector2D(0, 1) : FVector2D(1, 0);
		}
		TestTrue(FString::Printf(TEXT("%s -> %s (got %s)"), *KeyName, *Want.ToString(), *Result.ToString()), Result.Equals(Want, 1e-4));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankContentPlayerTankTest, "Tank.Content.PlayerTankSetup", TankTestFlags)
bool FTankContentPlayerTankTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	ATankVehicle* Tank = SpawnPlayerTank(Test);
	if (!TestNotNull(TEXT("BP_PlayerTank spawns"), Tank))
	{
		return false;
	}
	Test.Tick(0.2f);
	TestNotNull(TEXT("mapping context assigned"), Tank->TankMappingContext.Get());
	TestNotNull(TEXT("drive action assigned"), Tank->DriveAction.Get());
	TestNotNull(TEXT("aim action assigned"), Tank->AimAction.Get());
	TestNotNull(TEXT("view toggle action assigned"), Tank->ToggleViewAction.Get());
	TestNotNull(TEXT("fire action assigned"), Tank->FireAction.Get());
	TestNotNull(TEXT("auto load action assigned"), Tank->AutoLoadAction.Get());
	TestNotNull(TEXT("aim assist toggle action assigned"), Tank->ToggleAimAssistAction.Get());
	TestNotNull(TEXT("HE load action assigned"), Tank->LoadHEAction.Get());
	TestNotNull(TEXT("smoke action assigned"), Tank->SmokeAction.Get());
	TestNotNull(TEXT("extinguish action assigned"), Tank->ExtinguishAction.Get());
	TestNotNull(TEXT("left trigger action assigned"), Tank->TriggerLeftAction.Get());
	TestNotNull(TEXT("right trigger action assigned"), Tank->TriggerRightAction.Get());
	TestTrue(TEXT("display uses the cockpit display widget"), Cast<UCockpitDisplayWidget>(Tank->GetDisplay()->GetWidget()) != nullptr);
	for (const TCHAR* Name : { TEXT("BreechBlock"), TEXT("ReadyLamp"), TEXT("CasingStub"), TEXT("MuzzleFlash"), TEXT("MuzzleFlashLight"),
		TEXT("ShellAGrab"), TEXT("ShellBGrab"), TEXT("ShellCGrab"), TEXT("ShellDGrab"), TEXT("CigaretteGrab"), TEXT("CigaretteEmber"), TEXT("CigaretteGlow"),
		TEXT("ExtinguisherGrab"), TEXT("SmokeCoverHinge"), TEXT("SmokeCoverGrab"), TEXT("SmokeButton"), TEXT("SmokeLamp"), TEXT("CockpitLight") })
	{
		TestNotNull(FString::Printf(TEXT("%s exists"), Name), FindComponentByName(Tank, Name));
	}
	USceneComponent* Flash = FindComponentByName(Tank, TEXT("MuzzleFlash"));
	TestTrue(TEXT("muzzle flash hidden until a shot"), Flash && !Flash->IsVisible());

	// Everything the VR hand can pick up.
	const TArray<FString> GrabSurfaces = { TEXT("DriveKnob"), TEXT("AimKnob"), TEXT("ShellACase"), TEXT("ShellBCase"), TEXT("ShellCCase"), TEXT("ShellDCase"), TEXT("CigarettePaper"),
		TEXT("ExtinguisherBottle"), TEXT("SmokeCover"), TEXT("RadioHandsetGrip") };
	for (const FString& KnobString : GrabSurfaces)
	{
		const TCHAR* KnobName = *KnobString;
		UPrimitiveComponent* Knob = Cast<UPrimitiveComponent>(FindComponentByName(Tank, KnobName));
		if (!TestNotNull(FString::Printf(TEXT("%s exists"), KnobName), Knob))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s is a PhysicsBody for the VR grab trace"), KnobName), static_cast<int32>(Knob->GetCollisionObjectType()), static_cast<int32>(ECC_PhysicsBody));
		TestEqual(FString::Printf(TEXT("%s does not physically collide"), KnobName), static_cast<int32>(Knob->GetCollisionEnabled()), static_cast<int32>(ECollisionEnabled::QueryOnly));
		TestFalse(FString::Printf(TEXT("%s does not simulate"), KnobName), Knob->IsSimulatingPhysics());
	}

	// Placeholder visuals never collide; only the hull box does.
	TArray<UStaticMeshComponent*> Meshes;
	Tank->GetComponents(Meshes);
	int32 Colliding = 0;
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		const bool bKnob = GrabSurfaces.Contains(Mesh->GetName());
		Colliding += (!bKnob && Mesh->GetCollisionEnabled() != ECollisionEnabled::NoCollision) ? 1 : 0;
	}
	TestEqual(TEXT("placeholder meshes have no collision"), Colliding, 0);
	TestTrue(TEXT("tank has many placeholder meshes (cockpit, hull, turret)"), Meshes.Num() > 20);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankContentGrabStickTest, "Tank.Content.VRGrabCockpitStick", TankTestFlags)
bool FTankContentGrabStickTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	Test.World->SpawnActor<APlayerController>();
	ATankVehicle* Tank = SpawnPlayerTank(Test);
	Test.Tick(0.2f);

	// A motion controller "hand" riding in the tank.
	AActor* HandActor = Test.World->SpawnActor<AActor>();
	UMotionControllerComponent* Hand = NewObject<UMotionControllerComponent>(HandActor, TEXT("MotionControllerLeftGrip"));
	Hand->SetTrackingMotionSource(FName(TEXT("Left")));
	HandActor->SetRootComponent(Hand);
	Hand->RegisterComponent();
	HandActor->AttachToActor(Tank, FAttachmentTransformRules::KeepWorldTransform);

	USceneComponent* Grab = FindComponentByName(Tank, TEXT("DriveGrab"));
	USceneComponent* Knob = FindComponentByName(Tank, TEXT("DriveKnob"));
	UCockpitJoystickComponent* Stick = Tank->GetDriveStick();
	if (!TestNotNull(TEXT("DriveGrab"), Grab) || !TestNotNull(TEXT("DriveKnob"), Knob))
	{
		return false;
	}
	HandActor->SetActorLocation(Knob->GetComponentLocation());

	TestTrue(TEXT("template TryGrab succeeds on the stick knob"), CallBlueprintFunction(Grab, TEXT("TryGrab"), Hand));
	Test.Tick(0.1f);
	TestTrue(TEXT("knob stays on the stick (custom grab does not attach it to the hand)"), Knob->GetAttachParent() == Stick);
	TestTrue(TEXT("stick sees the hand"), Stick->IsHeld());
	TestTrue(TEXT("grabbing does not deflect the stick"), Stick->GetValue().IsNearlyZero(0.02));

	// Push the hand to the right: steering right; the tank turns right.
	const FTransform Base = Stick->GetAttachParent()->GetComponentTransform();
	HandActor->AddActorWorldOffset(Base.TransformVectorNoScale(FVector(0, 12, 0)));
	Test.Tick(0.1f);
	TestTrue(FString::Printf(TEXT("hand right -> stick right (%.2f)"), Stick->GetValue().X), Stick->GetValue().X > 0.5);
	const float YawBefore = Tank->GetActorRotation().Yaw;
	Test.Tick(2.0f);
	TestTrue(TEXT("held cockpit stick steers the tank to the right"), FRotator::NormalizeAxis(Tank->GetActorRotation().Yaw - YawBefore) > 3.0f);

	TestTrue(TEXT("template TryRelease succeeds"), CallBlueprintFunction(Grab, TEXT("TryRelease"), nullptr));
	Test.Tick(0.5f);
	TestFalse(TEXT("released"), Stick->IsHeld());
	TestTrue(TEXT("stick springs back"), Stick->GetValue().IsNearlyZero(0.01));
	TestTrue(TEXT("knob still on the stick after release"), Knob->GetAttachParent() == Stick);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankContentGrabShellTest, "Tank.Content.VRGrabAndLoadShell", TankTestFlags)
bool FTankContentGrabShellTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	Test.World->SpawnActor<APlayerController>();
	ATankVehicle* Tank = SpawnPlayerTank(Test);
	Test.Tick(0.2f);

	AActor* HandActor = Test.World->SpawnActor<AActor>();
	UMotionControllerComponent* Hand = NewObject<UMotionControllerComponent>(HandActor, TEXT("MotionControllerLeftGrip"));
	Hand->SetTrackingMotionSource(FName(TEXT("Left")));
	HandActor->SetRootComponent(Hand);
	Hand->RegisterComponent();
	HandActor->AttachToActor(Tank, FAttachmentTransformRules::KeepWorldTransform);

	UTankShellComponent* Round = Tank->GetShells().Last();
	UTankBreechComponent* Breech = Tank->GetBreech();
	USceneComponent* Grab = FindComponentByName(Tank, TEXT("ShellDGrab"));
	if (!TestNotNull(TEXT("ShellDGrab"), Grab))
	{
		return false;
	}
	HandActor->SetActorLocation(Grab->GetComponentLocation());
	TestTrue(TEXT("template TryGrab succeeds on the round"), CallBlueprintFunction(Grab, TEXT("TryGrab"), Hand));
	Test.Tick(0.05f);
	TestTrue(TEXT("round sees the hand"), Round->IsHeld());
	TestTrue(TEXT("custom grab: the round is not attached to the hand"), Round->GetAttachParent() != Hand);

	HandActor->AddActorWorldOffset(Breech->GetComponentLocation() - Breech->GetForwardVector() * 2.0 - Round->GetNoseLocation());
	Test.Tick(0.05f);
	TestEqual(TEXT("round enters the breech"), Breech->GetState(), ETankBreechState::Ramming);
	for (int32 Step = 0; Step < 10; ++Step)
	{
		HandActor->AddActorWorldOffset(Breech->GetForwardVector() * 6.0);
		Test.Tick(0.03f);
	}
	Test.Tick(0.5f);
	TestTrue(TEXT("loaded through the template grab"), Breech->IsLoaded());
	TestTrue(TEXT("template TryRelease succeeds"), CallBlueprintFunction(Grab, TEXT("TryRelease"), nullptr));
	Test.Tick(0.1f);
	TestTrue(TEXT("still loaded after letting go"), Breech->IsLoaded());

	UCockpitDisplayWidget* Display = Cast<UCockpitDisplayWidget>(Tank->GetDisplay()->GetWidget());
	if (Display)
	{
		Display->UpdateDisplay();
		TestTrue(TEXT("cockpit display shows UP"), Display->GetGunString().StartsWith(TEXT("UP")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankContentEnemyHitTest, "Tank.Content.CannonKillsEnemy", TankTestFlags)
bool FTankContentEnemyHitTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	// Don't depend on the player's saved Aim Assist choice.
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(Test.World))
	{
		Settings->SetSaveSlotForTesting(ContentTestSlot);
		Settings->SetAimAssistEnabled(true);
	}
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(ContentTestSlot, 0); };
	ATankVehicle* Tank = SpawnPlayerTank(Test);
	// 30 degrees to the side, so the turret has to turn to hit it.
	AActor* Enemy = Test.World->SpawnActor<AActor>(LoadBlueprintClass(TEXT("/Game/TankGame/Blueprints/Enemies/BP_EnemyTank_Placeholder")), FTransform(FVector(2600, 1500, 0)));
	if (!TestNotNull(TEXT("enemy spawns"), Enemy))
	{
		return false;
	}
	UTankHealthComponent* Health = Enemy->FindComponentByClass<UTankHealthComponent>();
	if (!TestNotNull(TEXT("enemy placeholder has health"), Health))
	{
		return false;
	}
	Test.Tick(1.0f);
	TestTrue(TEXT("enemy locked"), Tank->GetTargeting()->GetCurrentTarget() != nullptr);

	const float Start = Health->GetHealth();
	for (int32 Shot = 0; Shot < 2; ++Shot)
	{
		TestTrue(TEXT("auto load"), Tank->GetBreech()->AutoLoad());
		Test.Tick(1.6f);
		TestTrue(TEXT("fire"), Tank->Fire());
		Test.Tick(0.8f);
	}
	TestTrue(FString::Printf(TEXT("two hits kill the 50 HP placeholder (HP %.0f -> %.0f)"), Start, Health->GetHealth()), !IsValid(Enemy) || Enemy->IsActorBeingDestroyed() || Health->IsDead());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankContentBoardingTest, "Tank.Content.RiderMovesWithTank", TankTestFlags)
bool FTankContentBoardingTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	ATankVehicle* Tank = SpawnPlayerTank(Test);
	APawn* Pawn = Test.World->SpawnActor<APawn>(LoadBlueprintClass(TEXT("/Game/XRFramework/Blueprints/BP_XRPawn")), FTransform(FVector(-500, 0, 0)));
	if (!TestNotNull(TEXT("BP_XRPawn spawns"), Pawn))
	{
		return false;
	}
	Test.Tick(0.1f);
	UTankSeatComponent* Seat = Tank->FindComponentByClass<UTankSeatComponent>();
	TestTrue(TEXT("pawn boards the seat"), Seat->Board(Pawn));
	Test.Tick(0.1f);
	TestTrue(TEXT("pawn is placed at the seat"), FVector::Dist2D(Pawn->GetActorLocation(), Seat->GetComponentLocation()) < 1.0);

	// No headset: calibration lifts the camera to eye height.
	Test.Tick(Seat->CalibrationDelay + 0.2f);
	const UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>();
	if (TestNotNull(TEXT("pawn camera"), Camera))
	{
		const double EyeHeight = Camera->GetComponentLocation().Z - Seat->GetComponentLocation().Z;
		TestTrue(FString::Printf(TEXT("eyes at the design height above the seat (%.1f cm)"), EyeHeight), FMath::IsNearlyEqual(EyeHeight, Seat->DesignEyeHeight, 1.0));
	}

	Tank->SetFallbackInputs(FVector2D(1.0, 0.5), FVector2D::ZeroVector);
	Test.Tick(3.0f);
	TestTrue(TEXT("rider stays in the seat while the tank drives and turns"), FVector::Dist2D(Pawn->GetActorLocation(), Seat->GetComponentLocation()) < 1.0);
	TestTrue(TEXT("rider's frame turns with the hull (camera itself is never rotated by code)"),
		FMath::IsNearlyEqual(FRotator::NormalizeAxis(Pawn->GetActorRotation().Yaw - Tank->GetActorRotation().Yaw), 0.0f, 0.5f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankContentOverviewCameraTest, "Tank.Content.OverviewCamera", TankTestFlags)
bool FTankContentOverviewCameraTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	ATankVehicle* Tank = SpawnPlayerTank(Test);
	APlayerController* PC = Test.World->SpawnActor<APlayerController>();
	APawn* Pawn = Test.World->SpawnActor<APawn>(LoadBlueprintClass(TEXT("/Game/XRFramework/Blueprints/BP_XRPawn")), FTransform(FVector(-500, 0, 0)));
	if (!TestNotNull(TEXT("BP_XRPawn spawns"), Pawn) || !TestNotNull(TEXT("BP_PlayerTank spawns"), Tank))
	{
		return false;
	}
	// Possessing BP_XRPawn in this test world crashes, so just board it.
	Test.Tick(0.1f);
	Tank->FindComponentByClass<UTankSeatComponent>()->Board(Pawn);
	Test.Tick(0.2f);
	TestFalse(TEXT("starts in the cockpit view"), Tank->IsOverviewViewActive());

	// The overview camera sits above and behind the hull, looking down at it.
	const UCameraComponent* Camera = Tank->GetOverviewCamera();
	if (TestNotNull(TEXT("overview camera"), Camera))
	{
		const FVector Local = Tank->GetActorTransform().InverseTransformPosition(Camera->GetComponentLocation());
		TestTrue(FString::Printf(TEXT("camera above the tank (%.0f cm)"), Local.Z), Local.Z > 500.0);
		TestTrue(FString::Printf(TEXT("camera behind the tank (%.0f cm)"), Local.X), Local.X < -500.0);
		const FVector ToTank = (Tank->GetActorLocation() - Camera->GetComponentLocation()).GetSafeNormal();
		TestTrue(TEXT("camera looks at the tank"), FVector::DotProduct(Camera->GetForwardVector(), ToTank) > 0.9);
	}

	Tank->SetOverviewView(true);
	Tank->SetFallbackInputs(FVector2D(0.0, 1.0), FVector2D::ZeroVector);
	Test.Tick(1.0f);
	TestTrue(TEXT("overview active"), Tank->IsOverviewViewActive());
	TestTrue(TEXT("player views through the tank's camera"), PC->PlayerCameraManager && PC->PlayerCameraManager->GetViewTarget() == Tank);
	UTankStatusHudWidget* Hud = Cast<UTankStatusHudWidget>(Tank->GetOverviewHud());
	if (TestNotNull(TEXT("status panel created"), Hud))
	{
		Hud->UpdateStatus();
		const FString Status = Hud->GetStatusString();
		TestTrue(FString::Printf(TEXT("status shows the speed (%s)"), *Status), Status.Contains(TEXT("SPEED:")) && !Status.Contains(TEXT("SPEED: 0 km/h")));
		TestTrue(TEXT("status shows Aim Assist"), Status.Contains(TEXT("AIM ASSIST:")));
	}

	// The camera keeps following the moving tank.
	if (Camera)
	{
		const double Distance = FVector::Dist(Camera->GetComponentLocation(), Tank->GetActorLocation());
		TestTrue(FString::Printf(TEXT("camera follows the tank (%.0f cm away)"), Distance), Distance < 2500.0);
	}

	Tank->ToggleOverviewView();
	Test.Tick(1.0f);
	TestFalse(TEXT("back to the cockpit"), Tank->IsOverviewViewActive());
	TestTrue(TEXT("player views through the rider's camera again"), PC->PlayerCameraManager && PC->PlayerCameraManager->GetViewTarget() == Pawn);
	TestTrue(TEXT("status panel hidden in the cockpit"), !Hud || Hud->GetVisibility() == ESlateVisibility::Collapsed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankContentWavesTest, "Tank.Content.WavesAndLockOn", TankTestFlags)
bool FTankContentWavesTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(Test.World))
	{
		Settings->SetSaveSlotForTesting(ContentTestSlot);
		Settings->SetAimAssistEnabled(true);
	}
	ATankVehicle* Tank = SpawnPlayerTank(Test);
	ATankTestWaveSpawner* Spawner = Test.World->SpawnActorDeferred<ATankTestWaveSpawner>(
		LoadBlueprintClass(TEXT("/Game/TankGame/Blueprints/Testing/BP_TankTestWaveSpawner")), FTransform(FVector(0, 0, 0)));
	Spawner->FirstWaveDelay = 0.2f;
	Spawner->TimeBetweenWaves = 0.5f;
	Spawner->EnemyLifetime = FVector2D(2.0, 2.0);
	Spawner->EnemiesPerWave = 3;
	Spawner->FinishSpawning(FTransform(FVector(0, 0, 0)));

	Test.Tick(1.0f);
	TestEqual(TEXT("wave 1 spawned"), Spawner->GetCurrentWave(), 1);
	TestEqual(TEXT("wave enemies are registered targets"), UTargetRegistrySubsystem::Get(Test.World)->GetValidTargetCount(), 3);
	UTargetableComponent* FirstLock = Tank->GetTargeting()->GetCurrentTarget();
	TestNotNull(TEXT("tank locks onto wave 1"), FirstLock);

	Tank->SetFallbackInputs(FVector2D::ZeroVector, FVector2D(1.0, 0.0));
	Test.Tick(0.1f);
	Tank->SetFallbackInputs(FVector2D::ZeroVector, FVector2D::ZeroVector);
	Test.Tick(0.3f);

	// Wave 1 expires (simulated kills); wave 2 arrives and is locked again.
	Test.Tick(2.5f);
	TestEqual(TEXT("wave 2 spawned"), Spawner->GetCurrentWave(), 2);
	UTargetableComponent* SecondLock = Tank->GetTargeting()->GetCurrentTarget();
	TestNotNull(TEXT("tank locks onto wave 2"), SecondLock);
	TestTrue(TEXT("lock belongs to the new wave"), SecondLock && SecondLock->GetTargetDisplayName().ToString().StartsWith(TEXT("W2")));

	// The player parked right where enemies would appear: nothing spawns inside or next to the tank.
	Spawner->SpawnDistance = FVector2D(300.0, 900.0);
	Spawner->SkipToNextWave();
	for (TActorIterator<AActor> It(Test.World); It; ++It)
	{
		if (It->FindComponentByClass<UTargetableComponent>() && *It != Tank && !It->IsActorBeingDestroyed())
		{
			TestTrue(FString::Printf(TEXT("%s keeps its distance from the player"), *It->GetName()),
				FVector::Dist2D(It->GetActorLocation(), Tank->GetActorLocation()) >= Spawner->MinDistanceFromPlayer);
		}
	}

	UGameplayStatics::DeleteGameInSlot(ContentTestSlot, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankUgurkanEnemyTest, "Tank.Content.UgurkanEnemiesBecomeOurs", TankTestFlags)
bool FTankUgurkanEnemyTest::RunTest(const FString& Parameters)
{
	const FString Package = TEXT("/Game/TankGame/Ugurkan/BPs/Gameplay/BP_EnemyBase");
	if (!FPackageName::DoesPackageExist(Package))
	{
		AddInfo(TEXT("Ugurkan's BP_EnemyBase is not in this checkout, nothing to check"));
		return true;
	}
	UClass* Theirs = LoadBlueprintClass(Package);
	if (!TestNotNull(TEXT("Ugurkan's BP_EnemyBase loads"), Theirs))
	{
		return false;
	}
	FWorld Test;
	UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(Test.World);
	if (Settings)
	{
		Settings->SetSaveSlotForTesting(ContentTestSlot);
	}
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(ContentTestSlot, 0); };
	SpawnPlayerTank(Test);
	Test.Tick(0.1f);

	// Spawned the way BP_EnemySpawner does it, as an AT gun (third entry of E_EnemyTypes).
	const FTransform Where(FVector(3000, 0, 400));
	AActor* Enemy = Test.World->SpawnActorDeferred<AActor>(Theirs, Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!TestNotNull(TEXT("their enemy spawns"), Enemy))
	{
		return false;
	}
	const FProperty* TypeProperty = Theirs->FindPropertyByName(TEXT("SpawnedEnemyType"));
	if (const FEnumProperty* Enum = CastField<FEnumProperty>(TypeProperty))
	{
		Enum->GetUnderlyingProperty()->SetIntPropertyValue(Enum->ContainerPtrToValuePtr<void>(Enemy), static_cast<int64>(2));
	}
	else if (const FByteProperty* Byte = CastField<FByteProperty>(TypeProperty))
	{
		Byte->SetPropertyValue_InContainer(Enemy, 2);
	}
	else
	{
		AddError(TEXT("BP_EnemyBase has no SpawnedEnemyType variable any more"));
		return false;
	}
	Enemy->FinishSpawning(Where);
	const TWeakObjectPtr<AActor> Placeholder = Enemy;
	Test.Tick(0.3f);

	UTankLevelSetupSubsystem* Setup = Test.World->GetSubsystem<UTankLevelSetupSubsystem>();
	ATankEnemy* Ours = Setup ? Setup->GetReplacement(Enemy) : nullptr;
	if (!TestNotNull(TEXT("their placeholder became one of our enemies"), Ours))
	{
		return false;
	}
	TestTrue(TEXT("an AT gun, as asked"), Ours->EnemyType == ETankEnemyType::AntiTank);
	TestTrue(TEXT("theirs is hidden"), Placeholder.IsValid() && Placeholder->IsHidden());
	UGameplayStatics::ApplyDamage(Ours, 1000.0f, nullptr, nullptr, UTankDamageType_HE::StaticClass());
	Test.Tick(0.3f);
	TestFalse(TEXT("when ours is destroyed theirs goes too"), Placeholder.IsValid());
	return true;
}

// Killing the last enemy of a wave makes his spawner clear the others on the spot. That used to crash the game.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankUgurkanWaveEndTest, "Tank.Content.UgurkanWaveEndsWhileAnEnemyDies", TankTestFlags)
bool FTankUgurkanWaveEndTest::RunTest(const FString& Parameters)
{
	UClass* Theirs = LoadBlueprintClass(TEXT("/Game/TankGame/Ugurkan/BPs/Gameplay/BP_EnemyBase"));
	if (!TestNotNull(TEXT("Ugurkan's BP_EnemyBase loads"), Theirs))
	{
		return false;
	}
	FWorld Test;
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(Test.World))
	{
		Settings->SetSaveSlotForTesting(ContentTestSlot);
	}
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(ContentTestSlot, 0); };
	SpawnPlayerTank(Test);
	Test.Tick(0.1f);
	UTankLevelSetupSubsystem* Setup = Test.World->GetSubsystem<UTankLevelSetupSubsystem>();

	TArray<TWeakObjectPtr<AActor>> Placeholders;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Placeholders.Add(Test.World->SpawnActor<AActor>(Theirs, FTransform(FVector(3000, Index * 1500 - 1500, 400)), Params));
	}
	Test.Tick(0.3f);
	TArray<TWeakObjectPtr<ATankEnemy>> Ours;
	for (const TWeakObjectPtr<AActor>& Placeholder : Placeholders)
	{
		Ours.Add(Setup->GetReplacement(Placeholder.Get()));
		if (!TestTrue(TEXT("swapped for one of ours"), Ours.Last().IsValid()))
		{
			return false;
		}
	}
	// The other two go the moment the last one does.
	for (int32 Index = 0; Index < 2; ++Index)
	{
		FScriptDelegate Clear;
		Clear.BindUFunction(Placeholders[Index].Get(), TEXT("K2_DestroyActor"));
		Placeholders[2]->OnDestroyed.Add(Clear);
	}
	UGameplayStatics::ApplyDamage(Ours[2].Get(), 1000.0f, nullptr, nullptr, UTankDamageType_HE::StaticClass());
	Test.Tick(0.3f);
	TestTrue(TEXT("the killed one stays as a wreck"), Ours[2].IsValid() && Ours[2]->IsWrecked());
	for (int32 Index = 0; Index < 3; ++Index)
	{
		TestFalse(TEXT("stand-in gone"), Placeholders[Index].IsValid());
	}
	TestFalse(TEXT("the others are gone with theirs"), Ours[0].IsValid() || Ours[1].IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankContentSpawnerTest, "Tank.Content.UgurkanSpawnerRatesAndWaves", TankTestFlags)
bool FTankContentSpawnerTest::RunTest(const FString& Parameters)
{
	UClass* SpawnerClass = LoadBlueprintClass(TEXT("/Game/TankGame/Ugurkan/BPs/Gameplay/BP_EnemySpawner"));
	if (!TestNotNull(TEXT("Ugurkan's BP_EnemySpawner loads"), SpawnerClass))
	{
		return false;
	}
	FWorld Test;
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(Test.World))
	{
		Settings->SetSaveSlotForTesting(ContentTestSlot);
	}
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(ContentTestSlot, 0); };
	ATankVehicle* Player = SpawnPlayerTank(Test);
	Player->GetHealth()->DamageMultipliers.Add(UDamageType::StaticClass(), 0.0f);
	UClass* DirectorClass = LoadBlueprintClass(TEXT("/Game/TankGame/Blueprints/Game/BP_TankArenaDirector"));
	ATankArenaDirector* Director = Test.World->SpawnActorDeferred<ATankArenaDirector>(DirectorClass, FTransform::Identity);
	Director->LostEnemyTimeout = 0.0f;
	Director->bReloadLevelForLevelSpawner = false;
	Director->FinishSpawning(FTransform::Identity);
	AActor* Spawner = Test.World->SpawnActor<AActor>(SpawnerClass, FTransform(FVector(0, 0, 200)));

	auto ReadInt = [&Spawner](const TCHAR* Name)
	{
		const FIntProperty* Property = FindFProperty<FIntProperty>(Spawner->GetClass(), Name);
		return Property ? Property->GetPropertyValue_InContainer(Spawner) : -1;
	};
	auto ReadFloat = [&Spawner](const TCHAR* Name)
	{
		const FNumericProperty* Property = FindFProperty<FNumericProperty>(Spawner->GetClass(), Name);
		return Property ? Property->GetFloatingPointPropertyValue(Property->ContainerPtrToValuePtr<void>(Spawner)) : -1.0;
	};
	auto ReadBool = [&Spawner](const TCHAR* Name)
	{
		const FBoolProperty* Property = FindFProperty<FBoolProperty>(Spawner->GetClass(), Name);
		return Property && Property->GetPropertyValue_InContainer(Spawner);
	};

	// His own budget sum (TotalForceCalculation), clamped as he does. -1 when he has renamed a part of it.
	auto ExpectedBudget = [&ReadFloat](int32 Wave)
	{
		const double Base = ReadFloat(TEXT("ForceBase"));
		const double Linear = ReadFloat(TEXT("LinearModifier"));
		const double Curve = ReadFloat(TEXT("ForceCurve"));
		const double Exponent = ReadFloat(TEXT("ForceCurveExponent"));
		if (Base < 0.0 || Linear < 0.0 || Curve < 0.0 || Exponent < 0.0)
		{
			return -1.0;
		}
		const double X = FMath::Max(Wave - 1, 0);
		return FMath::Clamp(Base + Linear * X + Curve * FMath::Pow(X, Exponent), 10.0, 200.0);
	};
	const double CarCost = 5.0;

	// His spawner buys enemies from a force budget per wave. The first waves are armored cars only.
	// Every one of ours appears a good way off, never right next to the player.
	double Closest = TNumericLimits<double>::Max();
	const FDelegateHandle Watch = Test.World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda([&Closest, Player](AActor* Actor)
	{
		if (Actor && Actor->IsA<ATankEnemy>())
		{
			Closest = FMath::Min(Closest, FVector::Dist2D(Actor->GetActorLocation(), Player->GetActorLocation()));
		}
	}));
	int32 Enemies = 0;
	for (int32 Step = 0; Step < 150; ++Step)
	{
		Test.Tick(0.1f);
	}
	// The rest of the first wave still on its way.
	const int32 FirstWaveCars = FMath::FloorToInt(ReadFloat(TEXT("TotalWaveForce")) / CarCost);
	for (int32 Step = 0; Step < 200 && !ReadBool(TEXT("SpawnOver")); ++Step)
	{
		Test.Tick(0.1f);
	}
	Test.Tick(0.3f);
	Test.World->RemoveOnActorSpawnedHandler(Watch);
	TestTrue(FString::Printf(TEXT("enemies appear at least %.0f m away (closest %.0f m)"), Director->MinDistanceFromPlayer / 100.0, Closest / 100.0),
		Closest >= Director->MinDistanceFromPlayer - 1.0 && Closest < TNumericLimits<double>::Max());
	const double Budget = ReadFloat(TEXT("TotalWaveForce"));
	const double Left = ReadFloat(TEXT("RemainingWaveForce"));
	int32 Cars = 0;
	for (TActorIterator<ATankEnemy> It(Test.World); It; ++It)
	{
		++Enemies;
		Cars += It->EnemyType == ETankEnemyType::ArmoredCar ? 1 : 0;
		TestFalse(FString::Printf(TEXT("%s came in out of the player's view"), *It->GetName()), Director->PlayerCanSee(It->GetActorLocation()));
	}
	TestTrue(TEXT("the first wave arrived"), Enemies > 0);
	TestEqual(TEXT("wave 1 is all armored cars"), Cars, Enemies);
	TestTrue(TEXT("the spawner runs the waves"), Director->HasExternalWaves());
	TestEqual(TEXT("director shows the spawner's wave"), Director->GetWave(), ReadInt(TEXT("WaveCount")));
	TestEqual(TEXT("wave 1 budget is his own sum"), Budget, ExpectedBudget(1) < 0.0 ? Budget : ExpectedBudget(1));
	TestTrue(FString::Printf(TEXT("the wave spends its force budget and never more (%.1f of %.1f left)"), Left, Budget), Budget > 0.0 && Left >= 0.0 && Left < Budget);

	auto Living = [&Test]()
	{
		TArray<ATankEnemy*> Out;
		for (TActorIterator<ATankEnemy> It(Test.World); It; ++It)
		{
			if (!It->IsWrecked())
			{
				Out.Add(*It);
			}
		}
		return Out;
	};
	auto Kill = [](ATankEnemy* Enemy)
	{
		UGameplayStatics::ApplyDamage(Enemy, 1000.0f, nullptr, nullptr, UTankDamageType_HE::StaticClass());
		UGameplayStatics::ApplyDamage(Enemy, 1000.0f, nullptr, nullptr, UTankDamageType_AP::StaticClass());
	};

	auto Hold = [&Test, Player]()
	{
		AActor* Holder = Test.World->SpawnActor<AActor>();
		USceneComponent* Hand = NewObject<USceneComponent>(Holder, TEXT("HandRight"));
		Holder->SetRootComponent(Hand);
		Hand->RegisterComponent();
		Hand->SetWorldLocation(Player->GetRadio()->GetComponentLocation());
		Player->GetRadio()->SetHeldByHand(Hand);
		Test.Tick(0.05f);
		Player->GetRadio()->ReleaseHand();
		Holder->Destroy();
		Test.Tick(0.05f);
	};
	// Kills whatever is out until his wave is over (more keep coming while some wait their turn).
	auto ClearWave = [&]()
	{
		for (int32 Step = 0; Step < 120 && ReadBool(TEXT("WaveActive")); ++Step)
		{
			const TArray<ATankEnemy*> Now = Living();
			TestTrue(TEXT("never more than the limit at once"), Now.Num() <= Director->MaxSpawnerEnemies);
			for (ATankEnemy* Enemy : Now)
			{
				Kill(Enemy);
			}
			Test.Tick(0.5f);
		}
	};
	auto WaitForEnemies = [&](float Seconds)
	{
		for (float Waited = 0.0f; Waited < Seconds && Living().Num() == 0; Waited += 0.1f)
		{
			Test.Tick(0.1f);
		}
		return Living().Num();
	};

	// One kill does not end the wave, and the radio does nothing while a wave runs.
	if (!TestEqual(TEXT("wave 1 is as many cars as its budget buys"), Living().Num(), FMath::Min(FirstWaveCars, Director->MaxSpawnerEnemies)) || Living().Num() < 2)
	{
		return false;
	}
	Kill(Living()[0]);
	for (int32 Step = 0; Step < 20; ++Step)
	{
		Test.Tick(0.1f);
	}
	TestTrue(TEXT("still wave 1 with cars left"), ReadBool(TEXT("WaveActive")) && ReadInt(TEXT("WaveCount")) == 1);
	TestFalse(TEXT("not waiting for a next wave yet"), Player->IsWaitingForNextWave());
	Hold();
	TestTrue(TEXT("the radio does not touch a running wave"), ReadBool(TEXT("WaveActive")) && ReadInt(TEXT("WaveCount")) == 1);

	// His own OnEnemyDied ends the wave once all of its enemies are dead (before his time limit).
	ClearWave();
	TestFalse(TEXT("wave 1 is over once its enemies are dead"), ReadBool(TEXT("WaveActive")));
	TestTrue(FString::Printf(TEXT("ended by the kills, not his time limit (%.0f s)"), Test.World->GetTimeSeconds()), Test.World->GetTimeSeconds() < 30.0);
	TestEqual(TEXT("his WaveOver counted on"), ReadInt(TEXT("WaveCount")), 2);
	TestEqual(TEXT("field is clear between waves"), Living().Num(), 0);
	TestTrue(TEXT("the spawner waits for the next wave"), Player->IsWaitingForNextWave());
	TestTrue(TEXT("the director waits for the radio"), Director->IsWaitingForRadio() && Director->GetTimeToNextWave() < 0.0f);
	TestTrue(FString::Printf(TEXT("status line asks for the radio (%s)"), *Director->GetStatusLine()), Director->GetStatusLine().EndsWith(TEXT("RADIO")));

	// Picking up the radio starts wave 2 now.
	Hold();
	TestTrue(TEXT("radio started the next wave"), ReadBool(TEXT("WaveActive")));
	TestFalse(TEXT("his rest timer is gone"), Player->IsWaitingForNextWave());
	TestTrue(TEXT("wave 2 enemies arrive"), WaitForEnemies(15.0f) > 0);
	const double Expected2 = ExpectedBudget(2);
	TestTrue(TEXT("the budget grows each wave"), ReadFloat(TEXT("TotalWaveForce")) > Budget);
	if (Expected2 >= 0.0)
	{
		TestEqual(TEXT("budget is his own sum"), ReadFloat(TEXT("TotalWaveForce")), Expected2, 0.01);
	}
	TestEqual(TEXT("director shows his wave"), Director->GetWave(), ReadInt(TEXT("WaveCount")));
	ClearWave();
	TestFalse(TEXT("wave 2 is over once its enemies are dead"), ReadBool(TEXT("WaveActive")));

	// Without the radio nothing comes, however long his own rest timer would have been.
	TestTrue(TEXT("waiting again"), Player->IsWaitingForNextWave());
	for (int32 Step = 0; Step < 400 && !ReadBool(TEXT("WaveActive")); ++Step)
	{
		Test.Tick(0.1f);
	}
	TestFalse(TEXT("no wave 3 without the radio"), ReadBool(TEXT("WaveActive")));
	TestTrue(TEXT("still waiting for the radio after 40 s"), Player->IsWaitingForRadio());
	Hold();
	TestTrue(TEXT("radio started wave 3"), ReadBool(TEXT("WaveActive")));
	TestTrue(TEXT("wave 3 enemies arrive"), WaitForEnemies(15.0f) > 0);

	// Our tank dies: the tank tells his PlayerDeath, and nothing else touches his spawner.
	const TWeakObjectPtr<AActor> OldSpawner = Spawner;
	Player->GetHealth()->DamageMultipliers.Reset();
	UGameplayStatics::ApplyDamage(Player, 100000.0f, nullptr, nullptr, UDamageType::StaticClass());
	TestTrue(TEXT("player tank destroyed"), Player->GetHealth()->IsDead());
	Player->GetHealth()->DamageMultipliers.Add(UDamageType::StaticClass(), 0.0f);
	Test.Tick(0.2f);
	TestTrue(TEXT("his spawner is still there"), OldSpawner.IsValid());
	TestFalse(TEXT("his PlayerDeath ran"), ReadBool(TEXT("PlayerAlive")) || ReadBool(TEXT("WaveActive")));
	TestEqual(TEXT("his PlayerDeath cleared the field"), Living().Num(), 0);
	TestTrue(TEXT("restart is announced"), Director->GetMessage().Contains(TEXT("RESTART")));
	Hold();
	TestFalse(TEXT("the radio starts nothing after the death"), ReadBool(TEXT("WaveActive")));
	return true;
}

// Where his spawner puts an enemy: a ring around the player, inside its marker actors, at its fixed height.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankContentSpawnLocationTest, "Tank.Content.UgurkanSpawnerPicksLocations", TankTestFlags)
bool FTankContentSpawnLocationTest::RunTest(const FString& Parameters)
{
	UClass* SpawnerClass = LoadBlueprintClass(TEXT("/Game/TankGame/Ugurkan/BPs/Gameplay/BP_EnemySpawner"));
	if (!TestNotNull(TEXT("Ugurkan's BP_EnemySpawner loads"), SpawnerClass))
	{
		return false;
	}
	FWorld Test;
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(Test.World))
	{
		Settings->SetSaveSlotForTesting(ContentTestSlot);
	}
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(ContentTestSlot, 0); };
	const ATankVehicle* Player = SpawnPlayerTank(Test);
	AActor* Spawner = Test.World->SpawnActorDeferred<AActor>(SpawnerClass, FTransform::Identity);
	const FArrayProperty* Bounds = FindFProperty<FArrayProperty>(SpawnerClass, TEXT("SpawnBoundActors"));
	UFunction* Find = SpawnerClass->FindFunctionByName(TEXT("FindSpawnLocation"));
	if (!Bounds || !Find)
	{
		AddInfo(TEXT("his spawner no longer picks locations this way, nothing to check"));
		return true;
	}
	auto ReadFloat = [&](const TCHAR* Name)
	{
		const FNumericProperty* Property = FindFProperty<FNumericProperty>(SpawnerClass, Name);
		return Property ? Property->GetFloatingPointPropertyValue(Property->ContainerPtrToValuePtr<void>(Spawner)) : -1.0;
	};
	const double Min = ReadFloat(TEXT("MinSpawnDistance"));
	const double Max = ReadFloat(TEXT("MaxSpawnDistance"));
	const double Height = ReadFloat(TEXT("SpawnHeight"));
	// The map ends right in front of the player, so only the half behind it is left.
	const FBox2D Area(FVector2D(-Max, -Max), FVector2D(500.0, Max));
	FScriptArrayHelper_InContainer Values(Bounds, Spawner);
	for (const FVector2D& Corner : { Area.Min, Area.Max })
	{
		AStaticMeshActor* Marker = Test.World->SpawnActor<AStaticMeshActor>(FVector(Corner, 0.0), FRotator::ZeroRotator);
		CastFieldChecked<FObjectPropertyBase>(Bounds->Inner)->SetObjectPropertyValue(Values.GetRawPtr(Values.AddValue()), Marker);
	}
	Spawner->FinishSpawning(FTransform::Identity);
	Test.Tick(0.1f);

	const FVector Center = Player->GetActorLocation();
	int32 Outside = 0;
	int32 WrongDistance = 0;
	int32 WrongHeight = 0;
	TSet<FIntPoint> Different;
	for (int32 Index = 0; Index < 100; ++Index)
	{
		FVector Location = FVector::ZeroVector;
		Spawner->ProcessEvent(Find, &Location);
		const double Distance = FVector::Dist2D(Location, Center);
		Outside += Area.IsInsideOrOn(FVector2D(Location)) ? 0 : 1;
		WrongDistance += Distance >= Min - 1.0 && Distance <= Max + 1.0 ? 0 : 1;
		WrongHeight += FMath::IsNearlyEqual(Location.Z, Height, 0.1) ? 0 : 1;
		Different.Add(FIntPoint(FMath::RoundToInt(Location.X), FMath::RoundToInt(Location.Y)));
	}
	TestEqual(TEXT("always inside the map markers"), Outside, 0);
	TestEqual(FString::Printf(TEXT("always %.0f to %.0f cm from the player"), Min, Max), WrongDistance, 0);
	TestEqual(TEXT("always at its fixed height"), WrongHeight, 0);
	TestTrue(TEXT("not the same place every time"), Different.Num() > 90);
	return true;
}

/** Both player tanks tell the level's spawner the same things and give the player a rest between waves. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankContentSpawnerHooksTest, "Tank.Content.TanksTalkToTheSpawner", TankTestFlags)
bool FTankContentSpawnerHooksTest::RunTest(const FString& Parameters)
{
	UClass* SpawnerClass = LoadBlueprintClass(TEXT("/Game/TankGame/Ugurkan/BPs/Gameplay/BP_EnemySpawner"));
	if (!TestNotNull(TEXT("Ugurkan's BP_EnemySpawner loads"), SpawnerClass))
	{
		return false;
	}
	for (const TCHAR* TankPath : { TEXT("/Game/TankGame/Blueprints/Tank/BP_PlayerTank"), TEXT("/Game/TankGame/Blueprints/Tank/BP_PlayerTankUgurkan") })
	{
		const FString Name = FPaths::GetBaseFilename(TankPath);
		UClass* TankClass = LoadBlueprintClass(TankPath);
		if (!TestNotNull(*FString::Printf(TEXT("%s loads"), *Name), TankClass))
		{
			continue;
		}
		FWorld Test;
		ATankVehicle* Tank = Test.World->SpawnActor<ATankVehicle>(TankClass, FTransform(FVector(0, 0, 90)));
		ATankArenaDirector* Director = Test.World->SpawnActorDeferred<ATankArenaDirector>(LoadBlueprintClass(TEXT("/Game/TankGame/Blueprints/Game/BP_TankArenaDirector")), FTransform::Identity);
		Director->bReloadLevelForLevelSpawner = false;
		// As in the level: his spawner sends the enemies, the director none of its own.
		Director->SetExternalWaves(true);
		Director->FinishSpawning(FTransform::Identity);
		AActor* Spawner = Test.World->SpawnActor<AActor>(SpawnerClass, FTransform(FVector(0, 0, 200)));
		auto ReadBool = [Spawner](const TCHAR* Property)
		{
			const FBoolProperty* Found = FindFProperty<FBoolProperty>(Spawner->GetClass(), Property);
			return Found && Found->GetPropertyValue_InContainer(Spawner);
		};
		auto Hold = [&Test, Tank]()
		{
			AActor* Holder = Test.World->SpawnActor<AActor>();
			USceneComponent* Hand = NewObject<USceneComponent>(Holder, TEXT("HandLeft"));
			Holder->SetRootComponent(Hand);
			Hand->RegisterComponent();
			Hand->SetWorldLocation(Tank->GetRadio()->GetComponentLocation());
			Tank->GetRadio()->SetHeldByHand(Hand);
			Test.Tick(0.05f);
			Tank->GetRadio()->ReleaseHand();
			Holder->Destroy();
			Test.Tick(0.05f);
		};
		for (int32 Step = 0; Step < 40; ++Step)
		{
			Test.Tick(0.1f);
		}
		TestEqual(*FString::Printf(TEXT("%s finds the spawner"), *Name), Tank->GetWaveSpawner(), Spawner);
		TestTrue(*FString::Printf(TEXT("%s: his wave 1 runs"), *Name), ReadBool(TEXT("WaveActive")));
		TestFalse(*FString::Printf(TEXT("%s: no rest during a wave"), *Name), Tank->IsWaitingForNextWave() || Tank->CallNextWave());

		// His wave ends (as his own WaveOver ends it), the tank waits for the radio.
		Spawner->ProcessEvent(Spawner->FindFunction(TEXT("WaveOver")), nullptr);
		Test.Tick(0.1f);
		TestTrue(*FString::Printf(TEXT("%s: rest after WaveOver"), *Name), !ReadBool(TEXT("WaveActive")) && Tank->IsWaitingForNextWave());
		TestTrue(*FString::Printf(TEXT("%s: waits for the radio, no countdown"), *Name), Tank->IsWaitingForRadio() && Tank->GetSecondsToNextWave() < 0.0f);
		Hold();
		TestTrue(*FString::Printf(TEXT("%s: picking up the radio starts the next wave"), *Name), ReadBool(TEXT("WaveActive")) && !Tank->IsWaitingForNextWave());
		TestTrue(*FString::Printf(TEXT("%s: no rest message in a wave"), *Name), Tank->GetRestMessage().IsEmpty());

		// A long rest: repairs, fires out, smoke loaded, the radio rings; the wave only starts from the radio, with its full limit.
		UGameplayStatics::ApplyDamage(Tank, Tank->GetHealth()->MaxHealth * 0.9f, nullptr, nullptr, UDamageType::StaticClass());
		const float Hurt = Tank->GetHealth()->GetHealth();
		Tank->GetFireSpots()[0]->Ignite(0.5f);
		Tank->GetSmokeLauncher()->Launch();
		Spawner->ProcessEvent(Spawner->FindFunction(TEXT("WaveOver")), nullptr);
		Test.Tick(0.1f);
		TestFalse(*FString::Printf(TEXT("%s: fire is out"), *Name), Tank->GetFireSpots()[0]->IsBurning());
		TestEqual(*FString::Printf(TEXT("%s: smoke is loaded"), *Name), Tank->GetSmokeLauncher()->GetCharges(), Tank->GetSmokeLauncher()->MaxCharges);
		TestTrue(*FString::Printf(TEXT("%s: display tells the rest (%s)"), *Name, *Director->GetMessage()), Director->GetMessage().StartsWith(TEXT("WAVE CLEAR")));
		TestFalse(*FString::Printf(TEXT("%s: quiet radio first"), *Name), Tank->GetRadio()->IsCalling());
		bool bRang = false;
		for (float Rested = 0.1f; Rested < 60.0f; Rested += 0.1f)
		{
			Test.Tick(0.1f);
			bRang |= Tank->GetRadio()->IsCalling();
		}
		TestFalse(*FString::Printf(TEXT("%s: no wave by itself after a minute"), *Name), ReadBool(TEXT("WaveActive")));
		TestTrue(*FString::Printf(TEXT("%s: the radio rang for the crew"), *Name), bRang);
		TestEqual(*FString::Printf(TEXT("%s: display asks for the radio"), *Name), Director->GetMessage(), FString(TEXT("PICK UP THE RADIO: NEXT WAVE")));
		TestTrue(*FString::Printf(TEXT("%s: the crew repaired the hull (%.0f to %.0f)"), *Name, Hurt, Tank->GetHealth()->GetHealth()), Tank->GetHealth()->GetHealth() >= Hurt + Tank->RestRepair * 0.95f);
		Hold();
		TestTrue(*FString::Printf(TEXT("%s: radio started the wave"), *Name), ReadBool(TEXT("WaveActive")) && !Tank->IsWaitingForRadio());
		TestFalse(*FString::Printf(TEXT("%s: radio stops ringing"), *Name), Tank->GetRadio()->IsCalling());

		// Every enemy is gone but nobody told the spawner: the tank ends the wave instead of waiting for the limit.
		if (FBoolProperty* Sent = FindFProperty<FBoolProperty>(Spawner->GetClass(), TEXT("SpawnOver")))
		{
			Sent->SetPropertyValue_InContainer(Spawner, true);
		}
		if (const FArrayProperty* List = FindFProperty<FArrayProperty>(Spawner->GetClass(), TEXT("EnemyList")))
		{
			FScriptArrayHelper_InContainer(List, Spawner).EmptyValues();
		}
		for (int32 Step = 0; Step < 15; ++Step)
		{
			Test.Tick(0.1f);
		}
		TestTrue(*FString::Printf(TEXT("%s: an empty wave ends"), *Name), !ReadBool(TEXT("WaveActive")) && Tank->IsWaitingForNextWave());

		// The tank is destroyed: his PlayerDeath.
		UGameplayStatics::ApplyDamage(Tank, 100000.0f, nullptr, nullptr, UDamageType::StaticClass());
		Test.Tick(0.1f);
		TestTrue(*FString::Printf(TEXT("%s destroyed"), *Name), Tank->GetHealth()->IsDead());
		TestFalse(*FString::Printf(TEXT("%s: his PlayerDeath ran"), *Name), ReadBool(TEXT("PlayerAlive")) || ReadBool(TEXT("WaveActive")));
		TestTrue(*FString::Printf(TEXT("%s: his spawner is left in place"), *Name), IsValid(Spawner));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankContentMenuTest, "Tank.Content.MenuAimAssistToggle", TankTestFlags)
bool FTankContentMenuTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(Test.World);
	if (!TestNotNull(TEXT("settings"), Settings))
	{
		return false;
	}
	Settings->SetSaveSlotForTesting(ContentTestSlot);
	Settings->SetAimAssistEnabled(true);

	UClass* MenuClass = LoadBlueprintClass(TEXT("/Game/XRFramework/Blueprints/WBP_Menu"));
	UUserWidget* Menu = MenuClass ? CreateWidget<UUserWidget>(Test.World, MenuClass) : nullptr;
	if (!TestNotNull(TEXT("existing VR menu widget"), Menu))
	{
		return false;
	}
	const TStrongObjectPtr<UUserWidget> KeepMenu(Menu);
	UAimAssistToggleWidget* Toggle = nullptr;
	Menu->WidgetTree->ForEachWidget([&Toggle](UWidget* Widget)
	{
		Toggle = Toggle ? Toggle : Cast<UAimAssistToggleWidget>(Widget);
	});
	if (!TestNotNull(TEXT("menu contains the Aim Assist option"), Toggle))
	{
		return false;
	}
	TestEqual(TEXT("label shows On"), Toggle->GetLabel().ToString(), FString(TEXT("Aim Assist: On")));
	Toggle->Toggle();
	TestFalse(TEXT("menu option switches the setting off"), Settings->IsAimAssistEnabled());
	TestEqual(TEXT("label shows Off"), Toggle->GetLabel().ToString(), FString(TEXT("Aim Assist: Off")));
	Toggle->Toggle();
	TestTrue(TEXT("and back on"), Settings->IsAimAssistEnabled());

	// The other settings sit next to it, styled the same.
	TMap<UClass*, UTankMenuButtonWidget*> Buttons;
	Menu->WidgetTree->ForEachWidget([&Buttons](UWidget* Widget)
	{
		if (UTankMenuButtonWidget* Button = Cast<UTankMenuButtonWidget>(Widget))
		{
			Buttons.Add(Button->GetClass(), Button);
		}
	});
	Settings->SetLookAimEnabled(true);
	Settings->SetHullLeanEnabled(true);
	Settings->SetMasterVolume(1.0f);
	const TPair<UClass*, const TCHAR*> Expected[] = {
		{ ULookAimToggleWidget::StaticClass(), TEXT("Look to Lock: Off") },
		{ UHullLeanToggleWidget::StaticClass(), TEXT("Hull Lean: Off") },
		{ UVolumeButtonWidget::StaticClass(), TEXT("Volume: 75%") } };
	for (const TPair<UClass*, const TCHAR*>& Entry : Expected)
	{
		UTankMenuButtonWidget* const* Button = Buttons.Find(Entry.Key);
		if (TestTrue(FString::Printf(TEXT("menu has %s"), *Entry.Key->GetName()), Button != nullptr))
		{
			TestTrue(TEXT("looks like the other buttons"), (*Button)->bUseCustomStyle);
			(*Button)->Toggle();
			TestEqual(TEXT("one click"), (*Button)->GetLabel().ToString(), FString(Entry.Value));
		}
	}
	UGameplayStatics::DeleteGameInSlot(ContentTestSlot, 0);
	return true;
}

#endif
