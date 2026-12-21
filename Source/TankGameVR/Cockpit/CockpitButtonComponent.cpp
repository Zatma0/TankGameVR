#include "Cockpit/CockpitButtonComponent.h"
#include "Audio/TankAudio.h"
#include "Cockpit/CockpitGrabUtils.h"
#include "Cockpit/TankSeatComponent.h"
#include "Tank/TankVehicle.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Haptics/HapticFeedbackEffect_Base.h"
#include "Kismet/GameplayStatics.h"
#include "MotionControllerComponent.h"
#include "Sound/SoundBase.h"

UCockpitButtonComponent::UCockpitButtonComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SetMobility(EComponentMobility::Movable);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	CastShadow = false;
	ClickHaptic = TSoftObjectPtr<UHapticFeedbackEffect_Base>(FSoftObjectPath(TEXT("/Game/XRFramework/Haptics/GrabHapticEffect.GrabHapticEffect")));
	ClickSound = TankAudio::Sound(TEXT("SW_Switch_Click"));
}

void UCockpitButtonComponent::BeginPlay()
{
	Super::BeginPlay();
	RestLocation = GetRelativeLocation();
}

FVector UCockpitButtonComponent::GetFaceLocation() const
{
	// The rest position, so a button that is in already still counts as touched.
	const FVector Rest = GetAttachParent() ? GetAttachParent()->GetComponentTransform().TransformPosition(RestLocation) : GetComponentLocation();
	return Rest - GetComponentQuat().RotateVector(PressAxis.GetSafeNormal()) * FaceOffset;
}

bool UCockpitButtonComponent::IsFingerOnFace() const
{
	if (Action == ECockpitButtonAction::None)
	{
		return false;
	}
	const FVector Face = GetFaceLocation();
	if (const USceneComponent* Finger = FingerOverride.Get())
	{
		return FVector::Dist(Finger->GetComponentLocation(), Face) <= PressRadius;
	}
	const UTankSeatComponent* Seat = GetOwner()->FindComponentByClass<UTankSeatComponent>();
	const APawn* Rider = Seat ? Seat->GetRider() : nullptr;
	if (!Rider)
	{
		return false;
	}
	// Hands busy with a lever, a round or the handset do not press anything.
	bool bLeftBusy = false;
	bool bRightBusy = false;
	TArray<USceneComponent*> Parts;
	GetOwner()->GetComponents(Parts);
	for (const USceneComponent* Part : Parts)
	{
		if (Part->GetClass()->GetName().Contains(TEXT("GrabComponent")))
		{
			if (const USceneComponent* Hand = CockpitGrab::GetHoldingHand(Part))
			{
				const EControllerHand Side = CockpitGrab::GetHandSide(Hand);
				bLeftBusy |= Side == EControllerHand::Left;
				bRightBusy |= Side == EControllerHand::Right;
			}
		}
	}
	TArray<UMotionControllerComponent*> Controllers;
	Rider->GetComponents(Controllers);
	for (const UMotionControllerComponent* Controller : Controllers)
	{
		if (!Controller->IsTracked() && !Controller->GetName().Contains(TEXT("Grip")))
		{
			continue;
		}
		const EControllerHand Side = CockpitGrab::GetHandSide(Controller);
		if ((Side == EControllerHand::Left && bLeftBusy) || (Side == EControllerHand::Right && bRightBusy))
		{
			continue;
		}
		const FVector Tip = Controller->GetComponentLocation() + Controller->GetForwardVector() * FingerOffset;
		if (FVector::Dist(Tip, Face) <= PressRadius)
		{
			return true;
		}
	}
	return false;
}

bool UCockpitButtonComponent::IsMirrorKeyDown() const
{
	if (MirrorKeys.IsEmpty())
	{
		return false;
	}
	const UTankSeatComponent* Seat = GetOwner()->FindComponentByClass<UTankSeatComponent>();
	const APawn* Rider = Seat ? Seat->GetRider() : nullptr;
	const APlayerController* Player = Rider ? Cast<APlayerController>(Rider->GetController()) : nullptr;
	if (!Player)
	{
		Player = UGameplayStatics::GetPlayerController(this, 0);
	}
	if (!Player)
	{
		return false;
	}
	for (const FKey& Key : MirrorKeys)
	{
		if (Player->IsInputKeyDown(Key))
		{
			return true;
		}
	}
	return false;
}

void UCockpitButtonComponent::Press()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	LastPressTime = World->GetTimeSeconds();
	if (ATankVehicle* Tank = Cast<ATankVehicle>(GetOwner()))
	{
		Tank->UseCockpitButton(Action);
	}
	UTankAudioSubsystem::PlayInside(this, ClickSound.LoadSynchronous(), 0.6f, 1.1f);
	CockpitGrab::PlayHaptic(World, ClickHaptic.LoadSynchronous(), EControllerHand::Right, 0.5f);
	CockpitGrab::PlayHaptic(World, ClickHaptic.LoadSynchronous(), EControllerHand::Left, 0.5f);
	OnPressed.Broadcast(Action);
}

void UCockpitButtonComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const bool bFingerOn = IsFingerOnFace();
	// One press per touch.
	if (bFingerOn && !bFingerWasOn && World->GetTimeSeconds() - LastPressTime >= RepeatDelay)
	{
		Press();
	}
	bFingerWasOn = bFingerOn;
	// A press from code still shows for a moment.
	const bool bRecentPress = World->GetTimeSeconds() - LastPressTime < 0.15f;
	bDown = bFingerOn || bRecentPress || IsMirrorKeyDown();

	PressAmount = FMath::FInterpConstantTo(PressAmount, bDown ? 1.0f : 0.0f, DeltaTime, 14.0f);
	FVector ParentScale = GetAttachParent() ? GetAttachParent()->GetComponentScale() : FVector::OneVector;
	ParentScale = ParentScale.ComponentMax(FVector(KINDA_SMALL_NUMBER));
	const FVector Offset = GetRelativeRotation().RotateVector(PressAxis.GetSafeNormal()) * (Travel * PressAmount) / ParentScale;
	SetRelativeLocation(RestLocation + Offset);
}
