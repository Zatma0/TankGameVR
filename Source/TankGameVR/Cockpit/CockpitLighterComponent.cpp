#include "Cockpit/CockpitLighterComponent.h"
#include "Audio/TankAudio.h"
#include "Cockpit/CockpitCigaretteComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

UCockpitLighterComponent::UCockpitLighterComponent()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	FlameMesh = Cone.Object;
	FlameMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/TankGame/Materials/MI_Fire_Flame.MI_Fire_Flame")));
	FlickSound = TankAudio::Sound(TEXT("SW_Switch_Click"));
}

void UCockpitLighterComponent::BeginPlay()
{
	Super::BeginPlay();

	// Flame and its glow live in cockpit space and are placed every frame, so they always burn upwards.
	USceneComponent* Parent = GetAttachParent();
	if (!Parent)
	{
		return;
	}
	Flame = NewObject<UStaticMeshComponent>(GetOwner());
	Flame->SetStaticMesh(FlameMesh);
	if (UMaterialInterface* Material = FlameMaterial.LoadSynchronous())
	{
		Flame->SetMaterial(0, Material);
	}
	Flame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flame->SetCastShadow(false);
	Flame->SetMobility(EComponentMobility::Movable);
	Flame->SetupAttachment(Parent);
	Flame->RegisterComponent();
	Flame->SetVisibility(false);

	Glow = NewObject<UPointLightComponent>(GetOwner());
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(0.0f);
	Glow->SetLightColor(FLinearColor(1.0f, 0.55f, 0.2f));
	Glow->SetAttenuationRadius(60.0f);
	Glow->SetCastShadows(false);
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetupAttachment(Parent);
	Glow->RegisterComponent();
	Glow->SetVisibility(false);
}

FVector UCockpitLighterComponent::GetFlameLocation() const
{
	// Middle of the flame, straight above the lid whichever way the lighter is held.
	const FVector Top = GetComponentTransform().TransformPositionNoScale(FVector(0.0, 0.0, FlameHeight));
	return Top + FVector::UpVector * FlameSize.Y * 0.5;
}

void UCockpitLighterComponent::SetFlame(bool bOn)
{
	if (bFlame == bOn)
	{
		return;
	}
	bFlame = bOn;
	InFlame = 0.0f;
	UTankAudioSubsystem::PlayInside(this, FlickSound.LoadSynchronous(), bOn ? 0.5f : 0.4f, bOn ? 1.6f : 1.25f);
	if (Flame)
	{
		Flame->SetVisibility(bOn);
	}
	if (Glow)
	{
		Glow->SetVisibility(bOn);
		Glow->SetIntensity(bOn ? GlowIntensity : 0.0f);
	}
}

void UCockpitLighterComponent::HandleGrabbed()
{
	SetFlame(true);
}

void UCockpitLighterComponent::HandleReleased()
{
	SetFlame(false);
}

void UCockpitLighterComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bFlame)
	{
		return;
	}

	const FVector Middle = GetFlameLocation();
	Flicker += DeltaTime;
	const float Wobble = 1.0f + 0.12f * FMath::Sin(Flicker * 31.0f) + 0.07f * FMath::Sin(Flicker * 13.0f);
	if (Flame)
	{
		// The engine cone is 100 cm tall with its pivot in the middle, tip up.
		Flame->SetWorldLocationAndRotation(Middle, FQuat::Identity);
		Flame->SetWorldScale3D(FVector(FlameSize.X / 100.0, FlameSize.X / 100.0, FlameSize.Y * Wobble / 100.0));
	}
	if (Glow)
	{
		Glow->SetWorldLocation(Middle + FVector(0.0, 0.0, 1.0));
		Glow->SetIntensity(GlowIntensity * Wobble);
	}

	// A cigarette tip held in the flame catches after a moment.
	TArray<UCockpitCigaretteComponent*> Cigarettes;
	if (AActor* Owner = GetOwner())
	{
		Owner->GetComponents<UCockpitCigaretteComponent>(Cigarettes);
	}
	bool bAnyInFlame = false;
	for (UCockpitCigaretteComponent* Cigarette : Cigarettes)
	{
		if (Cigarette->IsLit() || FVector::Dist(Cigarette->GetEmberLocation(), Middle) > LightDistance)
		{
			continue;
		}
		bAnyInFlame = true;
		if (InFlame + DeltaTime >= LightTime)
		{
			Cigarette->Light();
			++LitCount;
			UTankAudioSubsystem::PlayInside(this, FlickSound.LoadSynchronous(), 0.3f, 0.7f);
		}
	}
	InFlame = bAnyInFlame ? InFlame + DeltaTime : 0.0f;
}
