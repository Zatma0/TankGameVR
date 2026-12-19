#include "Weapons/TankShellComponent.h"
#include "Audio/TankAudio.h"
#include "Sound/SoundBase.h"

UTankShellComponent::UTankShellComponent()
{
	SlotSound = TankAudio::Sound(TEXT("SW_Switch_Click"));
}

FVector UTankShellComponent::GetNoseLocation() const
{
	return GetComponentTransform().TransformPositionNoScale(FVector(NoseOffset, 0.0, 0.0));
}

void UTankShellComponent::Consume()
{
	SetAway(true);
	bOnHoist = false;
	RefillRemaining = RefillDelay > 0.0f ? RefillDelay : -1.0f;
}

void UTankShellComponent::MoveOnHoist(float Alpha)
{
	// Up the shaft, then sideways into the slot.
	constexpr float UpShare = 0.75f;
	const FTransform Home = GetHomeRelativeTransform();
	const FVector Top = Home.GetLocation() + HoistOffset;
	const FVector Bottom(Top.X, Top.Y, FMath::Min<double>(HoistBottom, Top.Z));
	const FVector Location = Alpha < UpShare
		? FMath::Lerp(Bottom, Top, FMath::SmoothStep(0.0f, 1.0f, Alpha / UpShare))
		: FMath::Lerp(Top, Home.GetLocation(), FMath::SmoothStep(0.0f, 1.0f, (Alpha - UpShare) / (1.0f - UpShare)));
	SetRelativeLocationAndRotation(Location, Home.GetRotation());
}

void UTankShellComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (RefillRemaining > 0.0f)
	{
		RefillRemaining -= DeltaTime;
		if (RefillRemaining <= 0.0f)
		{
			RefillRemaining = -1.0f;
			SetAway(false);
			if (bOnHoist)
			{
				bOnHoist = false;
				UTankAudioSubsystem::PlayInside(this, SlotSound.LoadSynchronous(), 0.5f, 0.8f);
			}
		}
		else if (HoistTime > 0.0f && RefillRemaining <= HoistTime)
		{
			if (!bOnHoist)
			{
				bOnHoist = true;
				SetVisibility(true, true);
			}
			MoveOnHoist(1.0f - RefillRemaining / HoistTime);
		}
	}
}
