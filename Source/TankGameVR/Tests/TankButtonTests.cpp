#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/TankTestUtils.h"
#include "Cockpit/CockpitButtonComponent.h"
#include "Cockpit/CockpitLighterComponent.h"
#include "UI/CockpitDisplayWidget.h"
#include "Components/WidgetComponent.h"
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
	TestEqual(TEXT("four screens with their own page"), Pages.Num(), 4);
	TestFalse(TEXT("old display gone"), Tank->GetDisplay()->IsVisible());

	const UTankBreechComponent* Breech = Tank->GetBreech();
	TestTrue(TEXT("loading through Umay's tray"), Breech->HasTray());
	TestTrue(TEXT("breech sits on the tray, right of the seat"), Breech->GetRelativeLocation().Y > 100.0);
	return true;
}

#endif
