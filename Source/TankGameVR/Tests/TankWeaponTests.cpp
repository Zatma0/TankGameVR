#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/TankTestUtils.h"
#include "Cockpit/CockpitCigaretteComponent.h"
#include "Cockpit/CockpitLighterComponent.h"
#include "Combat/TankBlast.h"
#include "Combat/TankHealthComponent.h"
#include "Tank/TankVehicle.h"
#include "Targeting/TankTargetingComponent.h"
#include "Weapons/TankBreechComponent.h"
#include "Weapons/TankCannonComponent.h"
#include "Weapons/TankShellComponent.h"
#include "Weapons/TankShellProjectile.h"
#include "EngineUtils.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"

using namespace TankTests;

namespace TankWeaponTests
{
	struct FGunTest
	{
		FWorld Test;
		ATankVehicle* Tank = nullptr;
		UTankBreechComponent* Breech = nullptr;
		UTankShellComponent* Round = nullptr;
		USceneComponent* Hand = nullptr;

		FGunTest()
		{
			Tank = Test.World->SpawnActor<ATankVehicle>(ATankVehicle::StaticClass(), FTransform(FVector(0, 0, 90)));
			Test.Tick(0.2f);
			Breech = Tank->GetBreech();
			Round = Tank->GetShells().Last();
		}

		/** A "hand" riding in the tank, holding the round at its middle. */
		void Grab(UCockpitGrabbableComponent* Item)
		{
			AActor* HandActor = Test.World->SpawnActor<AActor>();
			Hand = NewObject<USceneComponent>(HandActor, TEXT("HandLeft"));
			HandActor->SetRootComponent(Hand);
			Hand->RegisterComponent();
			Hand->SetWorldLocation(Item->GetComponentLocation());
			HandActor->AttachToActor(Tank, FAttachmentTransformRules::KeepWorldTransform);
			Item->SetHeldByHand(Hand);
			Test.Tick(0.05f);
		}

		/** Nose just outside the mouth, round lined up with the bore. */
		void BringToMouth()
		{
			Hand->AddWorldOffset(Breech->GetComponentLocation() - Breech->GetForwardVector() * 2.0 - Round->GetNoseLocation());
			Test.Tick(0.05f);
		}

		/** Puts the round's middle at Middle with the given rotation (the hand holds it at its middle). */
		void HoldRoundAt(const FVector& Middle, const FQuat& Rotation)
		{
			Hand->SetWorldRotation(Rotation * Round->GetComponentQuat().Inverse() * Hand->GetComponentQuat());
			Hand->SetWorldLocation(Middle);
			Test.Tick(0.05f);
		}

		void Push(float Centimeters, int32 Steps = 10)
		{
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				Hand->AddWorldOffset(Breech->GetForwardVector() * (Centimeters / Steps));
				Test.Tick(0.03f);
			}
		}

		int32 CountProjectiles() const
		{
			int32 Count = 0;
			for (TActorIterator<ATankShellProjectile> It(Test.World); It; ++It)
			{
				Count += IsValid(*It) ? 1 : 0;
			}
			return Count;
		}
	};
}

using namespace TankWeaponTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankLoadAndFireTest, "Tank.Weapons.LoadByHandAndFire", TankTestFlags)
bool FTankLoadAndFireTest::RunTest(const FString& Parameters)
{
	FGunTest Gun;
	// A 50 HP block 30 m in front of the barrel.
	AStaticMeshActor* Target = Gun.Test.SpawnBlock(FVector(3000, 0, 200), FVector(2, 4, 4));
	UTankHealthComponent* Health = NewObject<UTankHealthComponent>(Target);
	Health->MaxHealth = 50.0f;
	Health->DestroyDelay = 0.0f;
	Health->RegisterComponent();
	Gun.Test.Tick(0.1f);

	TestEqual(TEXT("breech starts open"), Gun.Breech->GetState(), ETankBreechState::Open);
	TestTrue(TEXT("display asks for a round"), Gun.Breech->GetStatusText().Contains(TEXT("EMPTY")));
	TestFalse(TEXT("firing while empty does nothing"), Gun.Tank->Fire());
	TestEqual(TEXT("no round left the barrel"), Gun.CountProjectiles(), 0);

	Gun.Grab(Gun.Round);
	TestTrue(TEXT("round is in the hand"), Gun.Round->IsHeld());
	const FVector Before = Gun.Round->GetComponentLocation();
	Gun.Hand->AddWorldOffset(FVector(0, 0, 10));
	Gun.Test.Tick(0.05f);
	TestTrue(TEXT("round follows the hand"), FVector::Dist(Gun.Round->GetComponentLocation(), Before + FVector(0, 0, 10)) < 0.5);

	Gun.BringToMouth();
	TestEqual(TEXT("nose at the mouth -> ramming"), Gun.Breech->GetState(), ETankBreechState::Ramming);
	TestTrue(TEXT("round is now on the bore axis"), Gun.Round->IsOnRail(Gun.Breech));

	Gun.Push(60.0f);
	TestTrue(TEXT("pushed in -> breech closes"), Gun.Breech->GetState() == ETankBreechState::Closing || Gun.Breech->IsLoaded());
	Gun.Test.Tick(0.5f);
	TestTrue(TEXT("loaded"), Gun.Breech->IsLoaded());
	TestTrue(TEXT("display says UP"), Gun.Breech->GetStatusText().StartsWith(TEXT("UP")));
	const FVector RoundInBreech = Gun.Breech->GetComponentTransform().InverseTransformPosition(Gun.Round->GetNoseLocation());
	TestTrue(FString::Printf(TEXT("round is fully home (nose depth %.1f)"), RoundInBreech.X), FMath::IsNearlyEqual(RoundInBreech.X, Gun.Breech->RamDepth, 0.5));

	Gun.Round->ReleaseHand();
	Gun.Test.Tick(0.1f);
	TestEqual(TEXT("letting go keeps the round in the breech"), Gun.Round->GetState(), ECockpitGrabState::Locked);

	TestTrue(TEXT("fires when loaded"), Gun.Tank->Fire());
	TestEqual(TEXT("one round in flight"), Gun.CountProjectiles(), 1);
	for (TActorIterator<ATankShellProjectile> It(Gun.Test.World); It; ++It)
	{
		const FVector Velocity = It->GetProjectileMovement()->Velocity.GetSafeNormal();
		TestTrue(TEXT("round flies along the aim"), FVector::DotProduct(Velocity, Gun.Tank->GetTargeting()->GetAimDirection()) > 0.999);
	}
	TestFalse(TEXT("fired round is used up"), Gun.Round->IsAvailable());
	Gun.Test.Tick(0.4f);
	TestEqual(TEXT("hit took 25 HP"), Health->GetHealth(), 25.0f);
	TestFalse(TEXT("second shot needs a new round"), Gun.Tank->Fire());

	Gun.Test.Tick(0.8f);
	TestEqual(TEXT("breech opens again after recoil"), Gun.Breech->GetState(), ETankBreechState::Open);
	Gun.Test.Tick(Gun.Round->RefillDelay);
	TestTrue(TEXT("rack slot refilled"), Gun.Round->IsAvailable() && Gun.Round->IsAtHome());
	TestTrue(TEXT("refilled round is back in its slot"), Gun.Round->GetRelativeTransform().Equals(Gun.Round->GetHomeRelativeTransform(), 0.1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankHoistTest, "Tank.Weapons.NewRoundsComeUpTheHoist", TankTestFlags)
bool FTankHoistTest::RunTest(const FString& Parameters)
{
	FGunTest Gun;
	UTankShellComponent* Round = Gun.Tank->GetShells()[0];
	const FVector Slot = Round->GetHomeRelativeTransform().GetLocation();
	Round->Consume();
	Gun.Test.Tick(Round->RefillDelay - Round->HoistTime - 0.2f);
	TestTrue(TEXT("nothing to see yet"), !Round->IsOnHoist() && !Round->IsVisible());

	Gun.Test.Tick(0.3f);
	TestTrue(TEXT("new round shows up on the hoist"), Round->IsOnHoist() && Round->IsVisible());
	const FVector Start = Round->GetRelativeLocation();
	TestTrue(FString::Printf(TEXT("down at the floor, next to the rack (%s)"), *Start.ToString()), Start.Z < 20.0 && FMath::Abs(Start.Y - Slot.Y) > 12.0);
	TestFalse(TEXT("cannot be used yet"), Round->IsAvailable());
	double Highest = Start.Z;
	bool bOnlyUp = true;
	for (int32 Step = 0; Step < 10 && Round->IsOnHoist(); ++Step)
	{
		Gun.Test.Tick(0.1f);
		bOnlyUp &= Round->GetRelativeLocation().Z >= Highest - 0.1;
		Highest = Round->GetRelativeLocation().Z;
	}
	TestTrue(TEXT("travels up"), bOnlyUp && Highest > Start.Z + 40.0);
	Gun.Test.Tick(1.0f);
	TestTrue(TEXT("ready in its slot"), Round->IsAtHome() && !Round->IsOnHoist() && Round->GetRelativeLocation().Equals(Slot, 0.1));

	Gun.Grab(Round);
	TestTrue(TEXT("and can be taken"), Round->IsHeld());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankBlastTest, "Tank.Weapons.BlastsMatchTheHitAndCleanUp", TankTestFlags)
bool FTankBlastTest::RunTest(const FString& Parameters)
{
	FGunTest Gun;
	auto Count = [&Gun](ETankBlastKind Kind)
	{
		int32 Found = 0;
		for (TActorIterator<ATankBlast> It(Gun.Test.World); It; ++It)
		{
			Found += It->GetKind() == Kind ? 1 : 0;
		}
		return Found;
	};
	auto Shoot = [&Gun](ETankRoundType Type)
	{
		Gun.Breech->AutoLoadType(Type);
		Gun.Test.Tick(Gun.Breech->AutoLoadTime + Gun.Breech->CloseTime + 0.2f);
		return Gun.Tank->Fire();
	};
	Gun.Test.SpawnStaticBlock(FVector(3000, 0, 200), FVector(2, 20, 10));
	TestTrue(TEXT("AP fired"), Shoot(ETankRoundType::AP));
	TestEqual(TEXT("smoke at the muzzle"), Count(ETankBlastKind::Muzzle), 1);
	Gun.Test.Tick(0.4f);
	TestEqual(TEXT("AP into a wall: dirt and stones"), Count(ETankBlastKind::Dirt), 1);
	Gun.Test.Tick(1.5f);
	TestTrue(TEXT("HE fired"), Shoot(ETankRoundType::HE));
	Gun.Test.Tick(0.5f);
	TestEqual(TEXT("HE: a burst"), Count(ETankBlastKind::HighExplosive), 1);
	for (TActorIterator<ATankBlast> It(Gun.Test.World); It; ++It)
	{
		TestTrue(TEXT("few enough parts for VR"), It->GetPartCount() <= 20);
	}
	Gun.Test.Tick(5.0f);
	int32 Left = 0;
	for (TActorIterator<ATankBlast> It(Gun.Test.World); It; ++It)
	{
		++Left;
	}
	TestEqual(TEXT("nothing left behind"), Left, 0);

	// A burst into a pile-up: the newest always shows, the total stays bounded.
	const ATankBlast* Small = ATankBlast::Spawn(Gun.Test.World, ETankBlastKind::SmallHit, FVector(2000, 0, 200), FVector::UpVector);
	TestTrue(TEXT("autocannon hits are small"), Small && Small->GetPartCount() <= 5);
	ATankBlast* Newest = nullptr;
	for (int32 Index = 0; Index < 20; ++Index)
	{
		Newest = ATankBlast::Spawn(Gun.Test.World, ETankBlastKind::Vehicle, FVector(2000, Index * 100, 200), FVector::UpVector);
	}
	int32 Parts = 0;
	for (TActorIterator<ATankBlast> It(Gun.Test.World); It; ++It)
	{
		Parts += It->GetPartCount();
	}
	TestTrue(FString::Printf(TEXT("bounded when a lot blows up at once (%d parts)"), Parts), Parts > 0 && Parts <= ATankBlast::MaxPartsAtOnce);
	TestTrue(TEXT("the newest is still there"), IsValid(Newest));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankWrongAngleTest, "Tank.Weapons.OnlyAlignedRoundsGoIn", TankTestFlags)
bool FTankWrongAngleTest::RunTest(const FString& Parameters)
{
	FGunTest Gun;
	Gun.Grab(Gun.Round);

	// Sideways: nose at the mouth, but 90 degrees off the bore.
	Gun.Hand->SetWorldRotation(FRotator(0.0, 90.0, 0.0));
	Gun.Test.Tick(0.05f);
	Gun.BringToMouth();
	Gun.Test.Tick(0.1f);
	TestEqual(TEXT("sideways round is not accepted"), Gun.Breech->GetState(), ETankBreechState::Open);

	// Straight again: goes in. Pull it back out: free in the hand again.
	Gun.Hand->SetWorldRotation(FRotator::ZeroRotator);
	Gun.Test.Tick(0.05f);
	Gun.BringToMouth();
	TestEqual(TEXT("lined-up round is accepted"), Gun.Breech->GetState(), ETankBreechState::Ramming);
	Gun.Push(-30.0f, 6);
	TestEqual(TEXT("pulled back out"), Gun.Breech->GetState(), ETankBreechState::Open);
	TestTrue(TEXT("still in the hand, off the rail"), Gun.Round->IsHeld() && !Gun.Round->IsOnRail());

	// Only just at the mouth and let go: it goes back to the rack.
	Gun.BringToMouth();
	Gun.Push(4.0f, 2);
	TestEqual(TEXT("at the mouth"), Gun.Breech->GetState(), ETankBreechState::Ramming);
	Gun.Round->ReleaseHand();
	Gun.Test.Tick(1.5f);
	TestEqual(TEXT("breech open again"), Gun.Breech->GetState(), ETankBreechState::Open);
	TestTrue(TEXT("round back in the rack"), Gun.Round->IsAtHome() && Gun.Round->GetRelativeTransform().Equals(Gun.Round->GetHomeRelativeTransform(), 0.1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankForgivingLoadTest, "Tank.Weapons.LoadingIsForgiving", TankTestFlags)
bool FTankForgivingLoadTest::RunTest(const FString& Parameters)
{
	FGunTest Gun;
	Gun.Grab(Gun.Round);
	const FTransform Mouth = Gun.Breech->GetComponentTransform();
	const FVector Bore = Mouth.GetUnitAxis(EAxis::X);
	const FVector Side = Mouth.GetUnitAxis(EAxis::Y);
	const float Nose = Gun.Round->NoseOffset;
	auto NoseOffAxis = [&]()
	{
		const FVector Local = Mouth.InverseTransformPosition(Gun.Round->GetNoseLocation());
		return FVector2D(Local.Y, Local.Z).Size();
	};

	// Lined up but 18 cm off to the side: caught and pulled onto the bore.
	Gun.HoldRoundAt(Mouth.GetLocation() - Bore * (Nose + 2.0) + Side * 18.0, Mouth.GetRotation());
	TestEqual(TEXT("caught from the side"), Gun.Breech->GetState(), ETankBreechState::Ramming);
	TestTrue(FString::Printf(TEXT("and put on the bore axis (%.1f cm off)"), NoseOffAxis()), NoseOffAxis() < 0.5);
	Gun.Push(-40.0f, 8);
	TestEqual(TEXT("pulled back out"), Gun.Breech->GetState(), ETankBreechState::Open);

	// Tilted 45 degrees: still goes in and is straightened.
	const FQuat Tilted = FQuat(Side, FMath::DegreesToRadians(-45.0f)) * Mouth.GetRotation();
	Gun.HoldRoundAt(Mouth.GetLocation() - Tilted.GetForwardVector() * (Nose + 3.0), Tilted);
	TestEqual(TEXT("tilted round is caught"), Gun.Breech->GetState(), ETankBreechState::Ramming);
	TestTrue(FString::Printf(TEXT("and lined up with the bore (%.1f deg)"), FMath::RadiansToDegrees(Gun.Round->GetComponentQuat().AngularDistance(Mouth.GetRotation()))),
		Gun.Round->GetComponentQuat().AngularDistance(Mouth.GetRotation()) < 0.01);

	// A short push and let go: it slides home by itself.
	Gun.Push(10.0f, 4);
	const float Depth = Mouth.InverseTransformPosition(Gun.Round->GetNoseLocation()).X;
	TestTrue(FString::Printf(TEXT("nose in the chamber, not yet far enough to close (%.1f cm)"), Depth),
		Depth > Gun.Breech->SeatOnReleaseDepth && Gun.Breech->GetState() == ETankBreechState::Ramming);
	Gun.Round->ReleaseHand();
	Gun.Test.Tick(0.6f);
	TestTrue(TEXT("loaded after letting go"), Gun.Breech->IsLoaded());
	TestTrue(FString::Printf(TEXT("round fully home (%.1f cm)"), Mouth.InverseTransformPosition(Gun.Round->GetNoseLocation()).X),
		FMath::IsNearlyEqual(Mouth.InverseTransformPosition(Gun.Round->GetNoseLocation()).X, Gun.Breech->RamDepth, 0.5));
	TestTrue(TEXT("fires"), Gun.Tank->Fire());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankAutoLoadTest, "Tank.Weapons.AutoLoadFallback", TankTestFlags)
bool FTankAutoLoadTest::RunTest(const FString& Parameters)
{
	FGunTest Gun;
	for (UTankShellComponent* Shell : Gun.Tank->GetShells())
	{
		Shell->RefillDelay = 60.0f;
	}
	TestTrue(TEXT("auto load starts"), Gun.Breech->AutoLoad());
	TestFalse(TEXT("no second auto load while busy"), Gun.Breech->AutoLoad());
	Gun.Test.Tick(Gun.Breech->AutoLoadTime + Gun.Breech->CloseTime + 0.2f);
	TestTrue(TEXT("loaded without hands"), Gun.Breech->IsLoaded());

	const int32 Rounds = Gun.Tank->GetShells().Num();
	int32 Fired = 0;
	for (int32 Shot = 0; Shot < Rounds; ++Shot)
	{
		Fired += Gun.Tank->Fire() ? 1 : 0;
		Gun.Test.Tick(0.8f);
		Gun.Breech->AutoLoad();
		Gun.Test.Tick(Gun.Breech->AutoLoadTime + Gun.Breech->CloseTime + 0.2f);
	}
	TestEqual(TEXT("every round in the rack"), Fired, Rounds);
	TestEqual(TEXT("shots counted"), Gun.Tank->GetCannon()->GetShotsFired(), Rounds);
	TestFalse(TEXT("rack is empty until it refills"), Gun.Breech->IsLoaded());
	TestTrue(TEXT("display says refilling"), Gun.Breech->GetStatusText().Contains(TEXT("REFILLING")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankHealthTest, "Tank.Weapons.HealthAndDeath", TankTestFlags)
bool FTankHealthTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	AActor* Enemy = Test.SpawnTarget(FVector(2000, 0, 100), TEXT("Enemy"));
	UTankHealthComponent* Health = NewObject<UTankHealthComponent>(Enemy);
	Health->MaxHealth = 50.0f;
	Health->DestroyDelay = 0.0f;
	Health->RegisterComponent();
	UTargetableComponent* Targetable = Enemy->FindComponentByClass<UTargetableComponent>();

	UGameplayStatics::ApplyDamage(Enemy, 20.0f, nullptr, nullptr, UDamageType::StaticClass());
	TestEqual(TEXT("standard damage lowers HP"), Health->GetHealth(), 30.0f);
	TestTrue(TEXT("still a target"), Targetable->IsValidTarget());
	UGameplayStatics::ApplyDamage(Enemy, 40.0f, nullptr, nullptr, UDamageType::StaticClass());
	TestTrue(TEXT("dead at 0 HP"), Health->IsDead() && Health->GetHealth() == 0.0f);
	TestTrue(TEXT("destroyed"), !IsValid(Enemy) || Enemy->IsActorBeingDestroyed());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankCigaretteTest, "Tank.Cockpit.CigaretteDragAndSmoke", TankTestFlags)
bool FTankCigaretteTest::RunTest(const FString& Parameters)
{
	FGunTest Gun;
	UCockpitCigaretteComponent* Cigarette = Gun.Tank->GetCigarette();

	// Head of a seated rider.
	AActor* HeadActor = Gun.Test.World->SpawnActor<AActor>();
	USceneComponent* Head = NewObject<USceneComponent>(HeadActor, TEXT("Head"));
	HeadActor->SetRootComponent(Head);
	Head->RegisterComponent();
	Head->SetWorldLocation(Gun.Tank->GetActorTransform().TransformPosition(FVector(130, -70, 130)));
	HeadActor->AttachToActor(Gun.Tank, FAttachmentTransformRules::KeepWorldTransform);
	Cigarette->SetHeadOverride(Head);

	const float IdleHeat = Cigarette->GetHeat();
	Gun.Grab(Cigarette);
	TestTrue(TEXT("cigarette in the hand"), Cigarette->IsHeld());
	TestFalse(TEXT("not smoking at the dashboard"), Cigarette->IsDragging());
	TestFalse(TEXT("starts unlit"), Cigarette->IsLit());

	// Unlit it does nothing at the mouth.
	{
		const FVector M = Head->GetComponentTransform().TransformPosition(Cigarette->MouthOffset);
		const FVector F = Cigarette->GetComponentTransform().TransformPosition(FVector(Cigarette->FilterOffset, 0, 0));
		Gun.Hand->AddWorldOffset(M - F);
		Gun.Test.Tick(0.5f);
		TestFalse(TEXT("unlit: no drag"), Cigarette->IsDragging());
		Gun.Hand->AddWorldOffset(F - M);
		Gun.Test.Tick(0.1f);
	}
	Cigarette->Light();
	TestTrue(TEXT("lit"), Cigarette->IsLit());

	const FVector Mouth = Head->GetComponentTransform().TransformPosition(Cigarette->MouthOffset);
	const FVector Filter = Cigarette->GetComponentTransform().TransformPosition(FVector(Cigarette->FilterOffset, 0, 0));
	Gun.Hand->AddWorldOffset(Mouth - Filter);
	Gun.Test.Tick(1.0f);
	TestTrue(TEXT("filter at the mouth -> drag"), Cigarette->IsDragging());
	TestTrue(FString::Printf(TEXT("ember glows (%.2f)"), Cigarette->GetHeat()), Cigarette->GetHeat() > 0.9f);
	TestEqual(TEXT("no smoke while inhaling"), Cigarette->GetVisiblePuffs(), 0);

	Gun.Hand->AddWorldOffset(FVector(10, 0, -30));
	Gun.Test.Tick(0.7f);
	TestFalse(TEXT("away from the mouth"), Cigarette->IsDragging());
	TestEqual(TEXT("one drag"), Cigarette->GetDragCount(), 1);
	TestTrue(TEXT("blowing out smoke"), Cigarette->GetVisiblePuffs() > 0);

	Cigarette->ReleaseHand();
	Gun.Test.Tick(3.0f);
	TestTrue(TEXT("back on the ashtray"), Cigarette->IsAtHome());
	TestTrue(TEXT("ember cools down"), Cigarette->GetHeat() < 0.5f && Cigarette->GetHeat() >= IdleHeat - 0.01f);
	TestEqual(TEXT("smoke gone"), Cigarette->GetVisiblePuffs(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankLighterTest, "Tank.Cockpit.LighterLightsCigarette", TankTestFlags)
bool FTankLighterTest::RunTest(const FString& Parameters)
{
	FGunTest Gun;
	UCockpitCigaretteComponent* Cigarette = Gun.Tank->GetCigarette();
	UCockpitLighterComponent* Lighter = NewObject<UCockpitLighterComponent>(Gun.Tank, TEXT("Lighter"));
	Lighter->SetupAttachment(Cigarette->GetAttachParent());
	Lighter->SetRelativeLocation(Cigarette->GetRelativeLocation() + FVector(-20, 0, 0));
	Lighter->RegisterComponent();
	Gun.Test.Tick(0.1f);
	TestFalse(TEXT("shut on the shelf"), Lighter->IsFlameOn());

	Gun.Grab(Lighter);
	TestTrue(TEXT("flame when picked up"), Lighter->IsFlameOn());

	// Flame near the cigarette but not at the tip: nothing.
	Gun.Hand->AddWorldOffset(Cigarette->GetEmberLocation() + FVector(0, 0, 15) - Lighter->GetFlameLocation());
	Gun.Test.Tick(1.0f);
	TestFalse(TEXT("too far to light"), Cigarette->IsLit());

	Gun.Hand->AddWorldOffset(Cigarette->GetEmberLocation() - Lighter->GetFlameLocation());
	Gun.Test.Tick(0.15f);
	TestFalse(TEXT("needs a moment in the flame"), Cigarette->IsLit());
	Gun.Test.Tick(0.6f);
	TestTrue(TEXT("tip held in the flame -> lit"), Cigarette->IsLit());
	TestEqual(TEXT("lit once"), Lighter->GetLitCount(), 1);

	Lighter->ReleaseHand();
	Gun.Test.Tick(0.1f);
	TestFalse(TEXT("snaps shut when put down"), Lighter->IsFlameOn());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTankTrayLiftTest, "Tank.Cockpit.ShellTrayLift", TankTestFlags)
bool FTankTrayLiftTest::RunTest(const FString& Parameters)
{
	FWorld Test;
	const FTransform Spawn(FVector(0, 0, 90));
	ATankVehicle* Tank = Test.World->SpawnActorDeferred<ATankVehicle>(ATankVehicle::StaticClass(), Spawn);
	UTankBreechComponent* Breech = Tank->GetBreech();
	FTransform Tray = Breech->GetRelativeTransform();
	Tray.AddToTranslation(FVector(-40.0, 120.0, 0.0));
	Breech->bUseTray = true;
	Breech->TrayRelativeTransform = Tray;
	Breech->LiftOffset = FVector(0.0, 0.0, 90.0);
	Breech->LiftTime = 1.0f;
	Breech->ChamberTime = 0.3f;
	Breech->LowerTime = 1.0f;
	Tank->FinishSpawning(Spawn);
	Test.Tick(0.2f);
	TestTrue(TEXT("breech moved to the tray"), Breech->GetRelativeLocation().Equals(Tray.GetLocation(), 1.0));
	TestTrue(TEXT("tray in use"), Breech->HasTray());
	const FVector Low = Breech->GetComponentLocation();

	// Lay a round along the tray, nose a bit past the mouth, and let go.
	UTankShellComponent* Round = Tank->GetShells().Last();
	AActor* HandActor = Test.World->SpawnActor<AActor>();
	USceneComponent* Hand = NewObject<USceneComponent>(HandActor, TEXT("HandRight"));
	HandActor->SetRootComponent(Hand);
	Hand->RegisterComponent();
	Hand->SetWorldLocation(Round->GetComponentLocation());
	HandActor->AttachToActor(Tank, FAttachmentTransformRules::KeepWorldTransform);
	Round->SetHeldByHand(Hand);
	Test.Tick(0.05f);
	Hand->AddWorldOffset(Breech->GetComponentLocation() + Breech->GetForwardVector() * 15.0 - Round->GetNoseLocation());
	Test.Tick(0.05f);
	TestEqual(TEXT("caught by the tray"), Breech->GetState(), ETankBreechState::Ramming);
	Round->ReleaseHand();
	Test.Tick(0.5f);
	TestEqual(TEXT("tray going up"), Breech->GetState(), ETankBreechState::Lifting);
	Test.Tick(1.2f);
	TestTrue(TEXT("loaded at the top"), Breech->IsLoaded());
	TestTrue(FString::Printf(TEXT("tray up at the gun (%.0f cm)"), Breech->GetComponentLocation().Z - Low.Z),
		FMath::IsNearlyEqual(Breech->GetComponentLocation().Z - Low.Z, 90.0, 2.0));
	TestFalse(TEXT("round inside the gun"), Round->IsVisible());

	TestTrue(TEXT("fires"), Breech->Fire());
	Test.Tick(0.6f);
	TestEqual(TEXT("tray coming down"), Breech->GetState(), ETankBreechState::Lowering);
	Test.Tick(1.1f);
	TestEqual(TEXT("open again"), Breech->GetState(), ETankBreechState::Open);
	TestTrue(TEXT("tray back down"), Breech->GetComponentLocation().Equals(Low, 1.0));

	// Keyboard loading goes through the tray too.
	Test.Tick(5.0f);
	TestTrue(TEXT("auto load"), Breech->AutoLoad());
	Test.Tick(3.0f);
	TestTrue(TEXT("auto loaded at the top"), Breech->IsLoaded());
	return true;
}

#endif
