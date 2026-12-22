#include "Weapons/TankBreechComponent.h"
#include "Audio/TankAudio.h"
#include "Weapons/TankShellComponent.h"
#include "Cockpit/CockpitGrabUtils.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "Haptics/HapticFeedbackEffect_Base.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

UTankBreechComponent::UTankBreechComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SetMobility(EComponentMobility::Movable);

	CaptureSound = TankAudio::Sound(TEXT("SW_Shell_Ram"));
	SeatSound = TankAudio::Sound(TEXT("SW_Shell_Seat"));
	CloseSound = TankAudio::Sound(TEXT("SW_Breech_Close"));
	ReadySound = TankAudio::Sound(TEXT("SW_Gun_Ready"));
	OpenSound = TankAudio::Sound(TEXT("SW_Breech_Open"));
	CasingSound = TankAudio::Sound(TEXT("SW_Casing_Drop"));
	TraySound = TankAudio::Sound(TEXT("SW_Breech_Open"));
	ClickHaptic = TSoftObjectPtr<UHapticFeedbackEffect_Base>(FSoftObjectPath(TEXT("/Game/XRFramework/Haptics/GrabHapticEffect.GrabHapticEffect")));
}

void UTankBreechComponent::BeginPlay()
{
	Super::BeginPlay();
	if (bUseTray)
	{
		SetRelativeTransform(TrayRelativeTransform);
		RamDepth = TrayRamDepth;
		CaptureRadius = TrayCaptureRadius;
		bCaptureAlongBore = true;
	}
	RestRelativeTransform = GetRelativeTransform();

	if (AActor* Owner = GetOwner())
	{
		Owner->GetComponents<UTankShellComponent>(Shells);

		TArray<USceneComponent*> Parts;
		Owner->GetComponents<USceneComponent>(Parts);
		for (USceneComponent* Part : Parts)
		{
			if (!bUseTray || Part == this)
			{
				continue;
			}
			if (CarriedComponentNames.Contains(Part->GetFName()))
			{
				// Tray parts ride along with the loader.
				Part->SetMobility(EComponentMobility::Movable);
				Part->AttachToComponent(this, FAttachmentTransformRules::KeepWorldTransform);
			}
			else if (HiddenWithTrayNames.Contains(Part->GetFName()))
			{
				Part->SetVisibility(false);
				if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Part))
				{
					Primitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				}
			}
		}
	}
	// Rounds move first, then the breech looks at them.
	for (UTankShellComponent* Round : Shells)
	{
		AddTickPrerequisiteComponent(Round);
	}

	TArray<USceneComponent*> Children;
	GetChildrenComponents(true, Children);
	for (USceneComponent* Child : Children)
	{
		if (Child->GetFName() == BlockComponentName)
		{
			Block = Child;
		}
		else if (Child->GetFName() == CasingComponentName)
		{
			Casing = Child;
		}
		else if (Child->GetFName() == LampComponentName)
		{
			if (UPrimitiveComponent* Lamp = Cast<UPrimitiveComponent>(Child); Lamp && Lamp->GetNumMaterials() > 0)
			{
				LampMaterial = Lamp->CreateDynamicMaterialInstance(0);
			}
		}
	}
	if (Block)
	{
		BlockClosedLocation = Block->GetRelativeLocation();
	}
	if (Casing)
	{
		// The stub flies in cockpit space, not with the recoiling breech.
		Casing->AttachToComponent(GetAttachParent(), FAttachmentTransformRules::KeepWorldTransform);
		Casing->SetVisibility(false, true);
	}
	UpdateVisuals(0.0f);
}

float UTankBreechComponent::RailMinFor(const UTankShellComponent* Round) const
{
	return -Round->NoseOffset - ExitMargin;
}

float UTankBreechComponent::RailMaxFor(const UTankShellComponent* Round) const
{
	return RamDepth - Round->NoseOffset;
}

void UTankBreechComponent::SetState(ETankBreechState NewState)
{
	if (State == NewState)
	{
		return;
	}
	State = NewState;
	StateTime = 0.0f;
	if (NewState != ETankBreechState::Ramming)
	{
		RamProgress = (NewState == ETankBreechState::Closing || NewState == ETankBreechState::Loaded) ? 1.0f : 0.0f;
	}
	OnStateChanged.Broadcast(NewState);
}

FString UTankBreechComponent::GetStatusText() const
{
	switch (State)
	{
	case ETankBreechState::Ramming:
		return FString::Printf(TEXT("RAMMING %d%%"), FMath::RoundToInt(RamProgress / FMath::Max(RamThreshold, 0.01f) * 100.0f));
	case ETankBreechState::AutoLoading:
	case ETankBreechState::Closing:
	case ETankBreechState::Lifting:
		return TEXT("LOADING...");
	case ETankBreechState::Lowering:
		return TEXT("TRAY COMING DOWN");
	case ETankBreechState::Loaded:
		return LoadedType == ETankRoundType::HE ? TEXT("UP - HE READY") : TEXT("UP - AP READY");
	case ETankBreechState::Recoil:
		return TEXT("SHOT OUT");
	default:
		break;
	}
	for (const UTankShellComponent* Round : Shells)
	{
		if (Round && Round->IsAvailable())
		{
			return TEXT("EMPTY - LOAD A SHELL");
		}
	}
	return TEXT("EMPTY - RACK REFILLING");
}

bool UTankBreechComponent::Fire()
{
	if (State != ETankBreechState::Loaded)
	{
		return false;
	}
	if (UTankShellComponent* Round = Shell.Get())
	{
		Round->Consume();
	}
	Shell = nullptr;
	SetState(ETankBreechState::Recoil);
	return true;
}

int32 UTankBreechComponent::CountAvailable(ETankRoundType Type) const
{
	int32 Count = 0;
	for (const UTankShellComponent* Round : Shells)
	{
		Count += (Round && Round->RoundType == Type && Round->IsAvailable() && Round != Shell.Get()) ? 1 : 0;
	}
	return Count;
}

bool UTankBreechComponent::StartAutoLoad(UTankShellComponent* Round)
{
	Round->SetLocked(true);
	AutoStartInBreech = Round->GetComponentTransform().GetRelativeTransform(GetComponentTransform());
	Round->SetRail(this, RailMinFor(Round), RailMaxFor(Round));
	Shell = Round;
	LoadedType = Round->RoundType;
	SetState(ETankBreechState::AutoLoading);
	PlaySound(CaptureSound, 0.7f, 1.0f);
	return true;
}

bool UTankBreechComponent::AutoLoad()
{
	if (State != ETankBreechState::Open)
	{
		return false;
	}
	for (UTankShellComponent* Round : Shells)
	{
		if (Round && Round->IsAtHome())
		{
			return StartAutoLoad(Round);
		}
	}
	return false;
}

bool UTankBreechComponent::AutoLoadType(ETankRoundType Type)
{
	if (State != ETankBreechState::Open)
	{
		return false;
	}
	for (UTankShellComponent* Round : Shells)
	{
		if (Round && Round->RoundType == Type && Round->IsAtHome())
		{
			return StartAutoLoad(Round);
		}
	}
	return false;
}

void UTankBreechComponent::TryCapture()
{
	const FVector Mouth = GetComponentLocation();
	const FVector Bore = GetForwardVector();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(CaptureAngle));
	for (UTankShellComponent* Round : Shells)
	{
		if (!Round || !Round->IsHeld() || Round->IsOnRail())
		{
			continue;
		}
		// Anywhere on the front half near the mouth will do, the hand doesn't have to hit it with the tip.
		const FVector Middle = Round->GetComponentLocation();
		const FVector Nose = Round->GetNoseLocation();
		bool bInPlace = false;
		if (bCaptureAlongBore)
		{
			// Tray: the round just has to lie along it, nose past the mouth.
			const FVector Near = FMath::ClosestPointOnSegment(Mouth, Middle * 2.0 - Nose, Nose);
			bInPlace = FVector::Dist(Near, Mouth) <= CaptureRadius && FVector::DotProduct(Nose - Mouth, Bore) > 0.0;
		}
		else
		{
			const FVector Near = FMath::ClosestPointOnSegment(Mouth, Middle, Nose);
			bInPlace = FVector::DotProduct(Middle - Mouth, Bore) < 0.0 && FVector::Dist(Near, Mouth) <= CaptureRadius;
		}
		if (!bInPlace || FVector::DotProduct(Round->GetForwardVector(), Bore) < MinDot)
		{
			continue;
		}
		Round->SetRail(this, RailMinFor(Round), RailMaxFor(Round));
		HeldRailPosition = Round->GetRailPosition();
		Shell = Round;
		LoadedType = Round->RoundType;
		SetState(ETankBreechState::Ramming);
		PlaySound(CaptureSound, 0.7f, 1.0f);
		Click(Round->GetHand(), 0.4f);
		return;
	}
}

void UTankBreechComponent::UpdateRamming()
{
	UTankShellComponent* Round = Shell.Get();
	if (Round && !Round->IsHeld() && HeldRailPosition + Round->NoseOffset >= SeatOnReleaseDepth)
	{
		// Let go with the nose in the chamber: it slides home on its own.
		Round->SetRail(this, RailMinFor(Round), RailMaxFor(Round));
		Round->MoveOnRail(HeldRailPosition);
		StartClosing(nullptr);
		return;
	}
	if (!Round || !Round->IsOnRail(this) || !Round->IsHeld())
	{
		// Let go at the mouth: it goes back to the rack by itself.
		Shell = nullptr;
		SetState(ETankBreechState::Open);
		return;
	}
	HeldRailPosition = Round->GetRailPosition();
	const float Depth = HeldRailPosition + Round->NoseOffset;
	RamProgress = FMath::Clamp(Depth / RamDepth, 0.0f, 1.0f);
	if (Depth <= -ExitMargin + 0.01f)
	{
		Round->ClearRail();
		Shell = nullptr;
		SetState(ETankBreechState::Open);
	}
	else if (RamProgress >= RamThreshold)
	{
		StartClosing(Round->GetHand());
	}
}

void UTankBreechComponent::UpdateAutoLoading()
{
	UTankShellComponent* Round = Shell.Get();
	if (!Round)
	{
		SetState(ETankBreechState::Open);
		return;
	}
	const float Alpha = FMath::Clamp(StateTime / AutoLoadTime, 0.0f, 1.0f);
	const float Entry = -Round->NoseOffset;
	if (Alpha < 0.5f)
	{
		// Carry it from the rack to the mouth.
		const float T = FMath::SmoothStep(0.0f, 1.0f, Alpha * 2.0f);
		const FTransform EntryPose(FQuat::Identity, FVector(Entry, 0.0, 0.0));
		FTransform Pose;
		Pose.Blend(AutoStartInBreech, EntryPose, T);
		const FTransform World = Pose * GetComponentTransform();
		Round->SetWorldLocationAndRotation(World.GetLocation(), World.GetRotation());
	}
	else
	{
		const float T = (Alpha - 0.5f) * 2.0f;
		Round->MoveOnRail(FMath::Lerp(Entry, Entry + RamDepth * RamThreshold, T));
		RamProgress = RamThreshold * T;
		if (Alpha >= 1.0f)
		{
			StartClosing(nullptr);
		}
	}
}

void UTankBreechComponent::StartClosing(USceneComponent* FromHand)
{
	UTankShellComponent* Round = Shell.Get();
	if (!Round)
	{
		return;
	}
	Round->SetLocked(true);
	CloseStartPosition = Round->GetRailPosition();
	SetState(ETankBreechState::Closing);
	PlaySound(SeatSound, 0.8f, 1.0f);
	Click(FromHand, 1.0f);
}

void UTankBreechComponent::UpdateRecoil()
{
	float Offset = 0.0f;
	if (StateTime < RecoilKickTime)
	{
		Offset = RecoilDistance * (StateTime / RecoilKickTime);
	}
	else
	{
		const float T = FMath::Clamp((StateTime - RecoilKickTime) / RecoilReturnTime, 0.0f, 1.0f);
		Offset = RecoilDistance * (1.0f - FMath::SmoothStep(0.0f, 1.0f, T));
	}
	const FVector Base = RestRelativeTransform.GetLocation() + LiftOffset * TrayAlpha;
	SetRelativeLocation(Base - RestRelativeTransform.GetRotation().GetForwardVector() * Offset);
	if (StateTime >= RecoilKickTime + RecoilReturnTime)
	{
		SetRelativeLocation(Base);
		PlaySound(OpenSound, 0.8f, 1.0f);
		EjectCasing();
		if (HasTray() && TrayAlpha > 0.0f)
		{
			SetState(ETankBreechState::Lowering);
		}
		else
		{
			SetRelativeTransform(RestRelativeTransform);
			SetState(ETankBreechState::Open);
		}
	}
}

void UTankBreechComponent::SetTray(float Alpha)
{
	TrayAlpha = Alpha;
	SetRelativeLocation(RestRelativeTransform.GetLocation() + LiftOffset * Alpha);
}

void UTankBreechComponent::BecomeLoaded()
{
	SetState(ETankBreechState::Loaded);
	// The wedge is home and the lamp comes on.
	PlaySound(CloseSound, CloseSoundVolume, CloseSoundPitch);
	PlaySound(ReadySound, 0.5f, 1.0f);
}

void UTankBreechComponent::UpdateLifting()
{
	UTankShellComponent* Round = Shell.Get();
	const float Up = FMath::Clamp(StateTime / LiftTime, 0.0f, 1.0f);
	SetTray(FMath::SmoothStep(0.0f, 1.0f, Up));
	if (!Round)
	{
		SetState(ETankBreechState::Lowering);
		return;
	}

	// Up with the tray, then shoved on into the gun.
	const float Push = StateTime > LiftTime ? FMath::Clamp((StateTime - LiftTime) / ChamberTime, 0.0f, 1.0f) : 0.0f;
	if (Push > 0.0f && !bChambered)
	{
		bChambered = true;
		PlaySound(CaptureSound, 0.8f, 0.9f);
	}
	const FTransform Rail = GetComponentTransform();
	const float Along = RailMaxFor(Round) + ChamberDistance * FMath::SmoothStep(0.0f, 1.0f, Push);
	Round->SetWorldLocationAndRotation(Rail.TransformPositionNoScale(FVector(Along, 0.0, 0.0)), Rail.GetRotation());
	if (Push >= 1.0f)
	{
		Round->SetVisibility(false, true);
		BecomeLoaded();
	}
}

void UTankBreechComponent::UpdateLowering()
{
	const float Down = FMath::Clamp(StateTime / LowerTime, 0.0f, 1.0f);
	SetTray(1.0f - FMath::SmoothStep(0.0f, 1.0f, Down));
	if (Down >= 1.0f)
	{
		SetRelativeTransform(RestRelativeTransform);
		TrayAlpha = 0.0f;
		SetState(ETankBreechState::Open);
		PlaySound(CloseSound, 0.4f, 1.3f);
	}
}

void UTankBreechComponent::EjectCasing()
{
	if (!Casing)
	{
		return;
	}
	CasingLocation = GetRelativeLocation();
	CasingSpeed = RestRelativeTransform.GetRotation().RotateVector(CasingVelocity);
	CasingRemaining = CasingLifetime;
	bCasingFlying = true;
	bCasingLanded = false;
	Casing->SetRelativeLocationAndRotation(CasingLocation, RestRelativeTransform.GetRotation());
	Casing->SetVisibility(true, true);
}

void UTankBreechComponent::UpdateCasing(float DeltaTime)
{
	if (!Casing || CasingRemaining <= 0.0f)
	{
		return;
	}
	if (bCasingFlying)
	{
		CasingSpeed.Z -= CasingGravity * DeltaTime;
		CasingLocation += CasingSpeed * DeltaTime;
		if (CasingLocation.Z <= CasingFloorZ)
		{
			CasingLocation.Z = CasingFloorZ;
			// Loud the first time it lands, a rattle for each bounce after that.
			PlaySound(CasingSound, bCasingLanded ? 0.3f : 0.75f, bCasingLanded ? 1.25f : 1.0f);
			bCasingLanded = true;
			// Small bounce, then it lies there.
			CasingSpeed = FVector(CasingSpeed.X * 0.4, CasingSpeed.Y * 0.4, -CasingSpeed.Z * 0.3);
			bCasingFlying = CasingSpeed.Z > 25.0;
		}
		const FQuat Spin(Casing->GetRelativeRotation().Quaternion().GetRightVector(), FMath::DegreesToRadians(540.0f) * DeltaTime);
		Casing->SetRelativeLocationAndRotation(CasingLocation, Spin * Casing->GetRelativeRotation().Quaternion());
	}
	CasingRemaining -= DeltaTime;
	if (CasingRemaining <= 0.0f)
	{
		Casing->SetVisibility(false, true);
	}
}

void UTankBreechComponent::UpdateVisuals(float DeltaTime)
{
	const bool bClosed = State == ETankBreechState::Closing || State == ETankBreechState::Loaded || State == ETankBreechState::Recoil
		|| State == ETankBreechState::Lifting;
	const float Target = bClosed ? 1.0f : 0.0f;
	BlockAlpha = DeltaTime > 0.0f ? FMath::FInterpConstantTo(BlockAlpha, Target, DeltaTime, 1.0f / CloseTime) : Target;
	if (Block)
	{
		Block->SetRelativeLocation(BlockClosedLocation + BlockOpenOffset * (1.0f - BlockAlpha));
	}
	if (LampMaterial)
	{
		LampMaterial->SetScalarParameterValue(LampParameter, State == ETankBreechState::Loaded ? LampOnStrength : LampOffStrength);
	}
}

void UTankBreechComponent::PlaySound(const TSoftObjectPtr<USoundBase>& Sound, float Volume, float Pitch) const
{
	// The breech is next to the crew: heard directly, not from out in the world.
	UTankAudioSubsystem::PlayInside(this, Sound.LoadSynchronous(), Volume, Pitch);
}

void UTankBreechComponent::Click(USceneComponent* Hand, float Scale) const
{
	if (Hand)
	{
		CockpitGrab::PlayHaptic(GetWorld(), ClickHaptic.LoadSynchronous(), CockpitGrab::GetHandSide(Hand), Scale);
	}
}

void UTankBreechComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	StateTime += DeltaTime;

	switch (State)
	{
	case ETankBreechState::Open:
		TryCapture();
		break;
	case ETankBreechState::Ramming:
		UpdateRamming();
		break;
	case ETankBreechState::AutoLoading:
		UpdateAutoLoading();
		break;
	case ETankBreechState::Closing:
		if (UTankShellComponent* Round = Shell.Get())
		{
			const float T = FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp(StateTime / CloseTime, 0.0f, 1.0f));
			Round->MoveOnRail(FMath::Lerp(CloseStartPosition, RailMaxFor(Round), T));
		}
		if (StateTime >= CloseTime)
		{
			if (HasTray())
			{
				bChambered = false;
				SetState(ETankBreechState::Lifting);
				PlaySound(TraySound, 0.7f, 0.8f);
			}
			else
			{
				BecomeLoaded();
			}
		}
		break;
	case ETankBreechState::Lifting:
		UpdateLifting();
		break;
	case ETankBreechState::Lowering:
		UpdateLowering();
		break;
	case ETankBreechState::Recoil:
		UpdateRecoil();
		break;
	default:
		break;
	}

	UpdateVisuals(DeltaTime);
	UpdateCasing(DeltaTime);
}
