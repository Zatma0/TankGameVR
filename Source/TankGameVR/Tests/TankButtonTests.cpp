#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/TankTestUtils.h"
#include "Cockpit/CockpitButtonComponent.h"
#include "Cockpit/CockpitLighterComponent.h"
#include "UI/CockpitDisplayWidget.h"
#include "Components/WidgetComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Cockpit/TankSeatComponent.h"
#include "Tank/TankVehicle.h"
#include "Targeting/TankTargetingComponent.h"
#include "Weapons/TankBreechComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

using namespace TankTests;

namespace TankButtonTests
{
	const TCHAR* UgurkanTank = TEXT("/Game/TankGame/Blueprints/Tank/BP_PlayerTankUgurkan");

	USceneComponent* MakeFinger(FWorld& Test)
	{
		AActor* Holder = Test.World->SpawnActor<AActor>();
		USceneComponent* Finger = NewObject<USceneComponent>(Holder, TEXT("Finger"));
		Holder->SetRootComponent(Finger);
		Finger->RegisterComponent();
		Finger->SetWorldLocation(FVector(0, 0, -1000));
		return Finger;
	}

	/** Touch, hold for a moment, take the finger away and wait out the repeat delay. */
	void Touch(FWorld& Test, UCockpitButtonComponent* Button, USceneComponent* Finger)
	{
		Button->SetFingerOverride(Finger);
		Finger->SetWorldLocation(Button->GetFaceLocation());
		Test.Tick(0.05f);
		Test.Tick(0.05f);
		Finger->SetWorldLocation(FVector(0, 0, -1000));
		for (int32 Step = 0; Step < 10; ++Step)
		{
			Test.Tick(0.05f);
		}
		Button->SetFingerOverride(nullptr);
	}
}

using namespace TankButtonTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankCockpitButtonsTest, "Tank.Cockpit.ButtonsOnUgurkansTank", TankTestFlags)
bool FTankCockpitButtonsTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	ATankVehicle* Tank = Test.World->SpawnActor<ATankVehicle>(LoadBlueprintClass(UgurkanTank), FTransform(FVector(0, 0, 90)));
	if (!TestNotNull(TEXT("BP_PlayerTankUgurkan spawns"), Tank))
	{
		return false;
	}
	Test.Tick(0.1f);
	TMap<FString, UCockpitButtonComponent*> Buttons;
	TArray<UCockpitButtonComponent*> Found;
	Tank->GetComponents(Found);
	for (UCockpitButtonComponent* Button : Found)
	{
		Buttons.Add(Button->GetName(), Button);
	}

	// On the levers: they move with the lever and follow a controller key.
	const TPair<const TCHAR*, const TCHAR*> StickButtons[] = {
		{ TEXT("DriveTrigger"), TEXT("DriveLever") }, { TEXT("DriveButtonFront"), TEXT("DriveLever") }, { TEXT("DriveButtonBack"), TEXT("DriveLever") },
		{ TEXT("AimTrigger"), TEXT("AimLever") }, { TEXT("AimButtonTop"), TEXT("AimLever") } };
	for (const TPair<const TCHAR*, const TCHAR*>& Pair : StickButtons)
	{
		UCockpitButtonComponent* Button = Buttons.FindRef(Pair.Key);
		if (!TestNotNull(*FString::Printf(TEXT("%s is there"), Pair.Key), Button))
		{
			continue;
		}
		TestEqual(*FString::Printf(TEXT("%s sits on %s"), Pair.Key, Pair.Value), Button->GetAttachParent() ? Button->GetAttachParent()->GetName() : FString(), FString(Pair.Value));
		TestTrue(*FString::Printf(TEXT("%s follows a controller key"), Pair.Key), Button->MirrorKeys.Num() > 0);
		TestEqual(*FString::Printf(TEXT("%s does nothing by itself"), Pair.Key), Button->Action, ECockpitButtonAction::None);
		TestTrue(*FString::Printf(TEXT("%s has a mesh"), Pair.Key), Button->GetStaticMesh() != nullptr);
	}
	if (UCockpitButtonComponent* Trigger = Buttons.FindRef(TEXT("AimTrigger")))
	{
		const FVector Rest = Trigger->GetComponentLocation();
		Trigger->Press();
		Test.Tick(0.05f);
		TestTrue(TEXT("a pressed stick button sinks"), FVector::Dist(Trigger->GetComponentLocation(), Rest) > 0.05f);
		for (int32 Step = 0; Step < 10; ++Step)
		{
			Test.Tick(0.05f);
		}
		TestTrue(TEXT("and comes back up"), FVector::Dist(Trigger->GetComponentLocation(), Rest) < 0.02f);
	}

	// The panel: within reach from the seat, each one does its job.
	const FVector Eye = Tank->FindComponentByClass<UTankSeatComponent>()->GetComponentLocation() + Tank->GetActorUpVector() * 105.0f;
	for (const TCHAR* Name : { TEXT("ButtonAP"), TEXT("ButtonHE"), TEXT("ButtonRadio"), TEXT("ButtonAssist"), TEXT("ButtonLight") })
	{
		UCockpitButtonComponent* Button = Buttons.FindRef(Name);
		if (TestNotNull(*FString::Printf(TEXT("%s is there"), Name), Button))
		{
			TestTrue(*FString::Printf(TEXT("%s is within reach (%.0f cm)"), Name, FVector::Dist(Eye, Button->GetFaceLocation())), FVector::Dist(Eye, Button->GetFaceLocation()) < 80.0f);
			TestNotEqual(*FString::Printf(TEXT("%s has a job"), Name), Button->Action, ECockpitButtonAction::None);
		}
	}
	USceneComponent* Finger = MakeFinger(Test);

	if (UCockpitButtonComponent* AP = Buttons.FindRef(TEXT("ButtonAP")))
	{
		TestFalse(TEXT("gun empty at start"), Tank->GetBreech()->IsLoaded());
		Touch(Test, AP, Finger);
		for (int32 Step = 0; Step < 60 && !Tank->GetBreech()->IsLoaded(); ++Step)
		{
			Test.Tick(0.05f);
		}
		TestTrue(TEXT("AP button loads the gun"), Tank->GetBreech()->IsLoaded());
		TestEqual(TEXT("with an AP round"), Tank->GetBreech()->GetLoadedRoundType(), ETankRoundType::AP);
	}

	if (UCockpitButtonComponent* Light = Buttons.FindRef(TEXT("ButtonLight")))
	{
		UPointLightComponent* Lamp = nullptr;
		TArray<UPointLightComponent*> Lights;
		Tank->GetComponents(Lights);
		for (UPointLightComponent* Each : Lights)
		{
			Lamp = Each->GetName() == TEXT("CockpitLight") ? Each : Lamp;
		}
		if (TestNotNull(TEXT("cockpit light"), Lamp))
		{
			const bool bWasOn = Lamp->IsVisible();
			Touch(Test, Light, Finger);
			TestEqual(TEXT("light button switches the lamp"), Lamp->IsVisible(), !bWasOn);
			Touch(Test, Light, Finger);
			TestEqual(TEXT("and back"), Lamp->IsVisible(), bWasOn);
		}
	}

	if (UCockpitButtonComponent* Assist = Buttons.FindRef(TEXT("ButtonAssist")))
	{
		const bool bWasOn = Tank->GetTargeting()->IsAimAssistEnabled();
		Touch(Test, Assist, Finger);
		TestEqual(TEXT("assist button switches aim assist"), Tank->GetTargeting()->IsAimAssistEnabled(), !bWasOn);
		// Back as it was, the setting is saved.
		Touch(Test, Assist, Finger);
		TestEqual(TEXT("and back"), Tank->GetTargeting()->IsAimAssistEnabled(), bWasOn);
	}

	// A finger left on the button keeps it in.
	if (UCockpitButtonComponent* HE = Buttons.FindRef(TEXT("ButtonHE")))
	{
		HE->SetFingerOverride(Finger);
		Finger->SetWorldLocation(HE->GetFaceLocation());
		float Down = 0.0f;
		for (int32 Step = 0; Step < 30; ++Step)
		{
			Test.Tick(0.05f);
			Down = FMath::Max(Down, HE->GetPressAmount());
		}
		TestTrue(TEXT("HE button is held in"), HE->IsDown() && Down > 0.9f);
		TestTrue(TEXT("the gun stays loaded"), Tank->GetBreech()->IsLoaded());
		HE->SetFingerOverride(nullptr);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankPaintedCockpitTest, "Tank.Cockpit.UmaysPaintedInterior", TankTestFlags)
bool FTankPaintedCockpitTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	ATankVehicle* Tank = Test.World->SpawnActor<ATankVehicle>(LoadBlueprintClass(UgurkanTank), FTransform(FVector(0, 0, 90)));
	if (!TestNotNull(TEXT("BP_PlayerTankUgurkan spawns"), Tank))
	{
		return false;
	}
	int32 Painted = 0;
	int32 Old = 0;
	TArray<UStaticMeshComponent*> Meshes;
	Tank->GetComponents(Meshes);
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		if (!Mesh->GetName().StartsWith(TEXT("Int_")) || !Mesh->IsVisible() || !Mesh->GetStaticMesh())
		{
			continue;
		}
		const FString Path = Mesh->GetStaticMesh()->GetPathName();
		Painted += Path.Contains(TEXT("/Umay/CockpitInterior/"));
		Old += Path.Contains(TEXT("/Ugurkan/Assets/TankAsset/ModularImport/"));
	}
	TestTrue(*FString::Printf(TEXT("the interior is Umay's painted model (%d parts)"), Painted), Painted >= 120);
	TestEqual(TEXT("none of the unpainted parts left showing"), Old, 0);

	// The parts the game moves keep their meshes and get her paint.
	for (const TCHAR* Name : { TEXT("DriveLever"), TEXT("AimLever"), TEXT("ShellARound"), TEXT("ShellCRound"), TEXT("CigaretteBody") })
	{
		UStaticMeshComponent* Part = nullptr;
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			Part = Mesh->GetName() == Name ? Mesh : Part;
		}
		if (TestNotNull(*FString::Printf(TEXT("%s is there"), Name), Part))
		{
			const UMaterialInterface* First = Part->GetMaterial(0);
			TestTrue(*FString::Printf(TEXT("%s is painted"), Name), First && First->GetPathName().Contains(TEXT("/Umay/CockpitInterior/")));
		}
	}

	// Her levers, her radio, her lighter, her screens and her loader tray are the working ones.
	auto Find = [&Meshes](const TCHAR* Name) -> UStaticMeshComponent*
	{
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh->GetName() == Name)
			{
				return Mesh;
			}
		}
		return nullptr;
	};
	for (const TCHAR* Name : { TEXT("DriveLever"), TEXT("DriveLeverShaft"), TEXT("AimLever"), TEXT("AimLeverShaft"), TEXT("RadioBody"), TEXT("LighterBody") })
	{
		const UStaticMeshComponent* Part = Find(Name);
		TestTrue(*FString::Printf(TEXT("%s is Umay's model"), Name), Part && Part->IsVisible() && Part->GetStaticMesh()
			&& Part->GetStaticMesh()->GetPathName().Contains(TEXT("/Umay/CockpitInterior/")));
	}
	const UStaticMeshComponent* OldHandset = Find(TEXT("RadioHandsetGrip"));
	TestTrue(TEXT("old handset hidden"), OldHandset && !OldHandset->IsVisible());
	TestNotNull(TEXT("lighter"), Tank->FindComponentByClass<UCockpitLighterComponent>());

	TArray<UWidgetComponent*> Screens;
	Tank->GetComponents(Screens);
	TSet<FString> Pages;
	for (const UWidgetComponent* Screen : Screens)
	{
		const UCockpitDisplayWidget* Widget = Cast<UCockpitDisplayWidget>(Screen->GetWidget());
		if (Widget && Screen->IsVisible())
		{
			Pages.Add(StaticEnum<ECockpitDisplayPage>()->GetNameStringByValue(static_cast<int64>(Widget->GetPage())));
			TestTrue(*FString::Printf(TEXT("%s has text"), *Screen->GetName()), !Widget->GetHullString().IsEmpty());
		}
	}
	TestEqual(TEXT("five screens with their own page"), Pages.Num(), 5);
	TestFalse(TEXT("old display gone"), Tank->GetDisplay()->IsVisible());

	const UTankBreechComponent* Breech = Tank->GetBreech();
	TestTrue(TEXT("loading through Umay's tray"), Breech->HasTray());
	TestTrue(TEXT("breech sits on the tray, right of the seat"), Breech->GetRelativeLocation().Y > 100.0);

	// Cigarette, lighter and radio stand on the shelf by the seat, where a seated player's hand gets to.
	const UTankSeatComponent* Seat = Tank->FindComponentByClass<UTankSeatComponent>();
	const FVector Eye = Seat->GetComponentTransform().TransformPosition(FVector(0.0, 0.0, Seat->DesignEyeHeight));
	const UStaticMeshComponent* Shelf = Find(TEXT("SideShelf"));
	if (TestNotNull(TEXT("shelf by the seat"), Shelf))
	{
		const FBox ShelfBox = Shelf->Bounds.GetBox();
		for (const TCHAR* Name : { TEXT("CigaretteBody"), TEXT("LighterBody"), TEXT("RadioBody") })
		{
			const UStaticMeshComponent* Part = Find(Name);
			if (!TestNotNull(Name, Part))
			{
				continue;
			}
			const FBox Box = Part->Bounds.GetBox();
			const double Reach = FVector::Dist(Box.GetCenter(), Eye);
			TestTrue(*FString::Printf(TEXT("%s within reach (%.0f cm from the eyes)"), Name, Reach), Reach < 80.0);
			TestTrue(*FString::Printf(TEXT("%s rests on the shelf (%s - %s, shelf %s - %s)"), Name, *Box.Min.ToCompactString(), *Box.Max.ToCompactString(), *ShelfBox.Min.ToCompactString(), *ShelfBox.Max.ToCompactString()), FMath::Abs(Box.Min.Z - ShelfBox.Max.Z) < 2.5
				&& Box.GetCenter().X > ShelfBox.Min.X && Box.GetCenter().X < ShelfBox.Max.X && Box.GetCenter().Y > ShelfBox.Min.Y && Box.GetCenter().Y < ShelfBox.Max.Y);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankPeriscopeTest, "Tank.Cockpit.PeriscopeScreen", TankTestFlags)
bool FTankPeriscopeTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	ATankVehicle* Tank = Test.World->SpawnActor<ATankVehicle>(LoadBlueprintClass(UgurkanTank), FTransform(FVector(0, 0, 90)));
	if (!TestNotNull(TEXT("tank"), Tank))
	{
		return false;
	}
	// Someone aboard: the periscope only runs for a crew.
	Tank->FindComponentByClass<UTankSeatComponent>()->Board(Test.World->SpawnActor<APawn>(APawn::StaticClass(), FTransform(FVector(0, 0, 300))));
	TArray<UWidgetComponent*> Screens;
	Tank->GetComponents(Screens);
	const UCockpitDisplayWidget* Camera = nullptr;
	const UWidgetComponent* CameraScreen = nullptr;
	for (const UWidgetComponent* Screen : Screens)
	{
		const UCockpitDisplayWidget* Widget = Cast<UCockpitDisplayWidget>(Screen->GetWidget());
		if (Widget && Widget->GetPage() == ECockpitDisplayPage::Camera)
		{
			Camera = Widget;
			CameraScreen = Screen;
		}
	}
	USceneCaptureComponent2D* Periscope = Tank->GetPeriscope();
	if (!TestNotNull(TEXT("a screen shows the periscope"), Camera) || !TestNotNull(TEXT("periscope"), Periscope))
	{
		return false;
	}
	TestTrue(TEXT("the tall screen top left"), CameraScreen->GetDrawSize().Y > CameraScreen->GetDrawSize().X
		&& Tank->GetActorTransform().InverseTransformPosition(CameraScreen->GetComponentLocation()).Z > 180.0);
	TestTrue(TEXT("it shows the periscope's picture"), Periscope->TextureTarget && Camera->GetCameraFeed() == Periscope->TextureTarget);
	TestTrue(TEXT("picture is upright like the screen"), Periscope->TextureTarget && Periscope->TextureTarget->SizeY > Periscope->TextureTarget->SizeX);
	TestTrue(TEXT("own tank left out of the picture"), Periscope->HiddenActors.Contains(Tank));
	TestFalse(TEXT("not rendering every frame"), Periscope->bCaptureEveryFrame);

	// It looks where the gun points, also when the turret turns.
	const USceneComponent* Barrel = Periscope->GetAttachParent();
	TestTrue(TEXT("rides on the gun"), Barrel && Barrel->GetName() == TEXT("BarrelPivot"));
	Test.Tick(0.1f);
	TestTrue(TEXT("looks along the gun"), Barrel && FVector::DotProduct(Periscope->GetForwardVector(), Barrel->GetForwardVector()) > 0.999);
	if (USceneComponent* Pivot = const_cast<USceneComponent*>(Barrel))
	{
		const FVector Before = Periscope->GetForwardVector();
		Pivot->AddRelativeRotation(FRotator(6.0, 35.0, 0.0));
		TestTrue(TEXT("turns with the gun"), FVector::DotProduct(Periscope->GetForwardVector(), Pivot->GetForwardVector()) > 0.999
			&& FVector::DotProduct(Periscope->GetForwardVector(), Before) < 0.95);
	}

	// A steady picture, but no more often than PeriscopeRate.
	const int32 Before = Tank->GetPeriscopeFrames();
	for (int32 Frame = 0; Frame < 90; ++Frame)
	{
		Test.Tick(1.0f / 90.0f);
	}
	const int32 Taken = Tank->GetPeriscopeFrames() - Before;
	TestTrue(FString::Printf(TEXT("about %.0f pictures a second (%d)"), Tank->PeriscopeRate, Taken), FMath::Abs(Taken - FMath::RoundToInt(Tank->PeriscopeRate)) <= 2);

	// An empty tank doesn't pay for it: the frame time goes to the headset.
	ATankVehicle* Empty = Test.World->SpawnActor<ATankVehicle>(LoadBlueprintClass(UgurkanTank), FTransform(FVector(2000, 0, 90)));
	if (TestNotNull(TEXT("second tank"), Empty))
	{
		const int32 EmptyBefore = Empty->GetPeriscopeFrames();
		for (int32 Frame = 0; Frame < 30; ++Frame)
		{
			Test.Tick(1.0f / 90.0f);
		}
		TestEqual(TEXT("no pictures in an empty tank"), Empty->GetPeriscopeFrames(), EmptyBefore);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankDeskMenuTest, "Tank.Cockpit.MenuOnTheDesk", TankTestFlags)
bool FTankDeskMenuTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	ATankVehicle* Tank = Test.World->SpawnActor<ATankVehicle>(LoadBlueprintClass(UgurkanTank), FTransform(FVector(0, 0, 90)));
	UClass* MenuClass = LoadBlueprintClass(TEXT("/Game/XRFramework/Blueprints/BP_Menu"));
	if (!TestNotNull(TEXT("tank"), Tank) || !TestNotNull(TEXT("the VR menu"), MenuClass))
	{
		return false;
	}
	UTankSeatComponent* Seat = Tank->FindComponentByClass<UTankSeatComponent>();

	// An empty tank leaves menus alone.
	AActor* Loose = Test.World->SpawnActor<AActor>(MenuClass, FTransform(FVector(0, 0, 600)));
	Test.Tick(0.1f);
	TestNull(TEXT("no one aboard: not taken"), Tank->GetDeskMenu());
	Loose->Destroy();

	APawn* Rider = Test.World->SpawnActor<APawn>(APawn::StaticClass(), FTransform(FVector(0, 0, 300)));
	Seat->Board(Rider);
	AActor* Menu = Test.World->SpawnActor<AActor>(MenuClass, FTransform(FVector(800, 600, 400)));
	Test.Tick(0.1f);
	TestTrue(TEXT("the opened menu goes on the desk"), Tank->GetDeskMenu() == Menu);
	const UWidgetComponent* Widget = Menu->FindComponentByClass<UWidgetComponent>();
	if (!TestNotNull(TEXT("menu widget"), Widget))
	{
		return false;
	}
	auto Check = [&](const TCHAR* When)
	{
		const FVector Eye = Seat->GetComponentTransform().TransformPosition(FVector(0.0, 0.0, Seat->DesignEyeHeight));
		const FVector Centre = Widget->GetComponentLocation();
		const FVector Local = Tank->GetActorTransform().InverseTransformPosition(Centre);
		TestTrue(*FString::Printf(TEXT("%s: on the desk in front of the seat (%s)"), When, *Local.ToCompactString()), Local.Equals(Tank->MenuDeskLocation, 1.0));
		TestTrue(*FString::Printf(TEXT("%s: faces the seat"), When), FVector::DotProduct(Widget->GetForwardVector(), (Eye - Centre).GetSafeNormal()) > 0.99);
		const double Width = Widget->GetComponentScale().X * Widget->GetDrawSize().X;
		TestTrue(*FString::Printf(TEXT("%s: tablet sized (%.0f cm)"), When, Width), FMath::IsNearlyEqual(Width, static_cast<double>(Tank->MenuDeskWidth), 0.5));
		const double Height = Widget->GetComponentScale().Z * Widget->GetDrawSize().Y;
		const double Bottom = (Centre - Widget->GetUpVector() * Height * 0.5 - Tank->GetActorLocation()).Z;
		TestTrue(*FString::Printf(TEXT("%s: rests on the desk, not in it (bottom edge %.0f)"), When, Bottom), Bottom > 64.0 && Bottom < 75.0);
		TestTrue(*FString::Printf(TEXT("%s: in easy view and reach"), When), FVector::Dist(Eye, Centre) < 130.0);

		// No cockpit screen hides behind it: the line from the eye to each screen misses the menu.
		TArray<UWidgetComponent*> Screens;
		Tank->GetComponents(Screens);
		for (const UWidgetComponent* Screen : Screens)
		{
			const FVector Target = Screen->GetComponentLocation();
			const FVector Normal = Widget->GetForwardVector();
			const double Along = FVector::DotProduct(Target - Eye, Normal);
			if (FMath::IsNearlyZero(Along))
			{
				continue;
			}
			const double T = FVector::DotProduct(Centre - Eye, Normal) / Along;
			if (T <= 0.0 || T >= 1.0)
			{
				continue;
			}
			const FVector Hit = Eye + (Target - Eye) * T - Centre;
			const bool bCovered = FMath::Abs(FVector::DotProduct(Hit, Widget->GetRightVector())) < Width * 0.5
				&& FMath::Abs(FVector::DotProduct(Hit, Widget->GetUpVector())) < Height * 0.5;
			TestFalse(*FString::Printf(TEXT("%s: %s is not hidden behind the menu"), When, *Screen->GetName()), bCovered);
		}
	};
	Check(TEXT("opened"));

	// It rides along with the tank.
	Tank->SetActorLocationAndRotation(FVector(600, 200, 90), FRotator(0, 40, 0));
	Test.Tick(0.1f);
	Check(TEXT("tank moved"));

	Menu->Destroy();
	Test.Tick(0.05f);
	TestNull(TEXT("closed"), Tank->GetDeskMenu());

	// The rider goes away with it open: it closes instead of hanging in the hull.
	TWeakObjectPtr<AActor> Again = Test.World->SpawnActor<AActor>(MenuClass, FTransform(FVector(800, 600, 400)));
	Test.Tick(0.05f);
	TestTrue(TEXT("opened again"), Again.IsValid() && Tank->GetDeskMenu() == Again.Get());
	Rider->Destroy();
	Test.Tick(0.05f);
	TestNull(TEXT("rider gone: let go"), Tank->GetDeskMenu());
	TestTrue(TEXT("rider gone: menu closed"), !Again.IsValid() || Again->IsActorBeingDestroyed());
	return true;
}

#endif
